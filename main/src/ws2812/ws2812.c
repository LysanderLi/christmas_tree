/*
 * WS2812 灯带驱动（240 灯，SPI 4bit 编码）——移植自 led_mpu6500_demo。
 *
 * 编码：每源 bit 展开为 SPI nibble（1->0xE=1110，0->0x8=1000），
 * SPI 3.25MHz 下每 nibble 1.23us，符合 WS2812 的 T0H/T1H 时序。
 * 帧布局：[复位 256B] [240 灯 x 12B] [复位 256B]。
 * 失败恢复：传输出错时关端口重开重试一次。
 */
#include "ws2812.h"

#include <string.h>

#include "config.h"
#include "qosa_def.h"
#include "qosa_sys.h"
#include "qosa_spi.h"
#include "qosa_pinctrl.h"
#include "qosa_log.h"

#define QOS_LOG_TAG LOG_TAG_DEMO

/* ---------- 参数（config.h 优先） ---------- */
#ifndef WS2812_LED_COUNT
#define WS2812_LED_COUNT   240U
#endif
#ifndef WS2812_DATA_PIN
#define WS2812_DATA_PIN    67
#endif
#ifndef WS2812_DATA_FUNC
#define WS2812_DATA_FUNC   1  /* SPI0_MOSI */
#endif
#ifndef WS2812_SPI_PORT
#define WS2812_SPI_PORT    QOSA_SPI_PORT0
#endif
#ifndef WS2812_SPI_CLK
#define WS2812_SPI_CLK     QOSA_SPI_CLK_3_25MHZ
#endif

#define WS_BYTES_PER_LED 12U  /* 3 颜色 x 4 SPI 字节 */
#define WS_RESET_BYTES   256U /* 前后复位段（>50us 低电平） */
#define WS_FRAME_SIZE    (WS_RESET_BYTES + WS2812_LED_COUNT * WS_BYTES_PER_LED + WS_RESET_BYTES)

/* 字节 -> 4 SPI 字节查找表 */
static uint8_t s_lut[256][4];
/* 发送帧缓冲，DMA 要求字对齐 */
static uint8_t s_frame[WS_FRAME_SIZE] __attribute__((aligned(4)));

static qosa_mutex_t s_lock = QOSA_NULL;
static bool s_ready = false;
static bool s_port_open = false;
static volatile bool s_strip_on = false;

/**
 * @brief 构建字节到 4 SPI 字节的编码查找表（1->0xE，0->0x8）。
 */
static void ws_build_lut(void)
{
    uint32_t b;

    for (b = 0; b < 256; b++) {
        uint32_t acc = 0;
        uint32_t i;

        for (i = 0; i < 8; i++) {
            acc = (acc << 4) | (((b >> (7 - i)) & 1U) ? 0xEU : 0x8U);
        }
        s_lut[b][0] = (uint8_t)(acc >> 24);
        s_lut[b][1] = (uint8_t)(acc >> 16);
        s_lut[b][2] = (uint8_t)(acc >> 8);
        s_lut[b][3] = (uint8_t)acc;
    }
}

/**
 * @brief 配置 SPI 帧格式：CPOL0/CPHA0、MSB、1 字节宽、软件 NSS。
 */
static void ws_apply_frame_config(void)
{
    qosa_uint32_t mode  = QOSA_SPI_CLK_CPOL0_CPHA0;
    qosa_uint32_t order = QOSA_SPI_MSB_FIRST;
    qosa_uint32_t width = QOSA_SPI_WIDTH_1_BYTES;
    qosa_uint32_t nss   = QOSA_SPI_NSS_MASTER_SOFTWARE;

    (void)qosa_spi_ioctl(WS2812_SPI_PORT, QOSA_SPI_IOCTL_SET_CLK_POLARITY_PHASE, &mode);
    (void)qosa_spi_ioctl(WS2812_SPI_PORT, QOSA_SPI_IOCTL_SET_BIT_ORDER, &order);
    (void)qosa_spi_ioctl(WS2812_SPI_PORT, QOSA_SPI_IOCTL_SET_DATA_WIDTH, &width);
    (void)qosa_spi_ioctl(WS2812_SPI_PORT, QOSA_SPI_IOCTL_SET_NSS_MODE, &nss);
}

/**
 * @brief 数据引脚复用为 SPI MOSI 并拉满驱动能力（长走线边沿更干净）。
 *
 * @return true 表示成功，false 表示复用失败。
 */
static bool ws_mux_pin(void)
{
    pinctrl_option_t opt;

    if (qosa_pin_set_func((qosa_pin_num_e)WS2812_DATA_PIN, WS2812_DATA_FUNC) != QOSA_PINCTRL_SUCCESS) {
        QLOGE("[tree] ws2812: pin %d func %d mux failed", WS2812_DATA_PIN, WS2812_DATA_FUNC);
        return false;
    }
    memset(&opt, 0, sizeof(opt));
    opt.func = WS2812_DATA_FUNC;
    opt.pull = QOSA_PIN_PULL_NONE;
    opt.driver = QOSA_PIN_DRIVE_LEVEL_7;
    opt.smit = 0;
    if (qosa_pinctrl_set_option((qosa_pin_num_e)WS2812_DATA_PIN, opt) != QOSA_PINCTRL_SUCCESS) {
        QLOGW("[tree] ws2812: pin drive config failed");
    }
    return true;
}

/**
 * @brief 发送前校验引脚复用未被平台子系统抢走，被改则恢复。
 */
static void ws_ensure_pinmux(void)
{
    qosa_uint8_t func = 0xFF;

    if (qosa_pin_get_func((qosa_pin_num_e)WS2812_DATA_PIN, &func) == QOSA_PINCTRL_SUCCESS &&
        func != WS2812_DATA_FUNC) {
        QLOGW("[tree] ws2812: pin remuxed %d -> restore %d", (int)func, WS2812_DATA_FUNC);
        (void)qosa_pin_set_func((qosa_pin_num_e)WS2812_DATA_PIN, WS2812_DATA_FUNC);
    }
}

/**
 * @brief 关闭（若已开）并重新初始化 SPI 端口。
 *
 * @return true 表示成功，false 表示引脚复用或端口初始化失败。
 */
static bool ws_spi_reopen(void)
{
    if (s_port_open) {
        (void)qosa_spi_deinit(WS2812_SPI_PORT);
        s_port_open = false;
    }
    if (!ws_mux_pin()) {
        return false;
    }
    if (qosa_spi_init(WS2812_SPI_PORT, QOSA_SPI_TRANSMIT_DMA, WS2812_SPI_CLK) != QOSA_SPI_SUCCESS) {
        return false;
    }
    s_port_open = true;
    ws_apply_frame_config();
    return true;
}

/**
 * @brief 发送帧缓冲，失败时重开端口重试一次。
 *
 * @param phase 错误日志中的调用阶段标签。
 * @return true 表示发送成功（含重试成功）。
 */
static bool ws_spi_send(const char *phase)
{
    ws_ensure_pinmux();
    if (qosa_spi_write(WS2812_SPI_PORT, s_frame, WS_FRAME_SIZE) == QOSA_SPI_SUCCESS) {
        return true;
    }
    QLOGE("[tree] ws2812: spi write failed (%s), reopening", phase);
    if (!ws_spi_reopen()) {
        QLOGE("[tree] ws2812: spi reopen failed (%s)", phase);
        return false;
    }
    if (qosa_spi_write(WS2812_SPI_PORT, s_frame, WS_FRAME_SIZE) != QOSA_SPI_SUCCESS) {
        QLOGE("[tree] ws2812: spi retry failed (%s)", phase);
        return false;
    }
    QLOGI("[tree] ws2812: spi recovered (%s)", phase);
    return true;
}

bool ws2812_init(void)
{
    if (s_ready) {
        return true;
    }
    if (s_lock == QOSA_NULL && qosa_mutex_create(&s_lock) != QOSA_OK) {
        QLOGE("[tree] ws2812: mutex create failed");
        return false;
    }
    ws_build_lut();
    memset(s_frame, 0, sizeof(s_frame));
    if (!ws_spi_reopen()) {
        QLOGE("[tree] ws2812: spi init failed");
        return false;
    }
    s_ready = true;
    if (!ws_spi_send("init-reset")) {
        s_ready = false;
        return false;
    }
    QLOGI("[tree] ws2812: ready pin=%d func=%d leds=%u frame=%uB",
          WS2812_DATA_PIN, WS2812_DATA_FUNC, (unsigned int)WS2812_LED_COUNT,
          (unsigned int)WS_FRAME_SIZE);
    return true;
}

bool ws2812_show(const uint8_t *rgb, uint16_t count)
{
    uint32_t pos;
    uint16_t i;
    bool ok;

    if (!s_ready || rgb == QOSA_NULL) {
        return false;
    }
    if (count > WS2812_LED_COUNT) {
        count = WS2812_LED_COUNT;
    }
    qosa_mutex_lock(s_lock, QOSA_WAIT_FOREVER);

    memset(s_frame, 0, WS_RESET_BYTES);
    pos = WS_RESET_BYTES;
    for (i = 0; i < count; i++) {
        /* 输入 RGB，WS2812 线序 GRB */
        memcpy(&s_frame[pos], s_lut[rgb[i * 3 + 1]], 4); pos += 4;
        memcpy(&s_frame[pos], s_lut[rgb[i * 3 + 0]], 4); pos += 4;
        memcpy(&s_frame[pos], s_lut[rgb[i * 3 + 2]], 4); pos += 4;
    }
    /* 不足全量时剩余灯补黑，避免残留旧色 */
    if (count < WS2812_LED_COUNT) {
        memset(&s_frame[pos], 0, WS_RESET_BYTES + WS2812_LED_COUNT * WS_BYTES_PER_LED - pos);
    }
    ok = ws_spi_send("show");
    qosa_mutex_unlock(s_lock);
    return ok;
}

void ws2812_set_on(bool on)
{
    s_strip_on = on;
    if (LOG_WS2812_ENABLE) {
        QLOGI("[tree] ws2812: %s", on ? "on" : "off");
    }
}

bool ws2812_is_on(void)
{
    return s_strip_on;
}

/* ============================================================
 * 效果任务：炫彩（HSV 色轮彩虹铺满灯带）+ 平移（相位随时间递增，
 * 颜色沿灯带向后流动）。速度/帧率由 config.h 宏控制。
 * ============================================================ */
#ifndef WS2812_FRAME_MS
#define WS2812_FRAME_MS   30U   /* 渲染帧间隔 */
#endif
#ifndef WS2812_HUE_STEP
#define WS2812_HUE_STEP   2U    /* 每帧色相推进量（平移速度） */
#endif
#ifndef WS2812_HUE_SPREAD
#define WS2812_HUE_SPREAD 256U  /* 整条灯带覆盖的色相范围（256=整圈彩虹） */
#endif
#ifndef WS2812_BRIGHTNESS
#define WS2812_BRIGHTNESS 80U   /* 全局亮度 0~255 */
#endif

#define WS_TASK_STACK_SIZE 4096U

static qosa_task_t s_ws_task = QOSA_NULL;
static uint8_t s_rgb[WS2812_LED_COUNT * 3];

/* 相位用 8.8 定点累加：每帧推进 HUE_STEP_X256/256 个色相，
 * 支持小于 1 的步进，高帧率下移动依然细腻无跳变 */
#ifndef WS2812_HUE_STEP_X256
#define WS2812_HUE_STEP_X256 128U /* 0.5 色相/帧 */
#endif

/**
 * @brief HSV 转 RGB（h:0~255 映射整圈色轮，s/v:0~255）。
 *
 * 六扇区线性插值，纯整数运算。
 *
 * @param h 色相。
 * @param s 饱和度。
 * @param v 明度。
 * @param r 输出红分量。
 * @param g 输出绿分量。
 * @param b 输出蓝分量。
 */
static void ws_hsv(uint8_t h, uint8_t s, uint8_t v, uint8_t *r, uint8_t *g, uint8_t *b)
{
    uint8_t region = h / 43;
    uint8_t rem = (h - region * 43) * 6;
    uint8_t p = 0;
    uint8_t q = (uint8_t)((v * (255 - ((s * rem) >> 8))) >> 8);
    uint8_t t = (uint8_t)((v * (255 - ((s * (255 - rem)) >> 8))) >> 8);

    switch (region) {
    case 0:  *r = v; *g = t; *b = p; break;
    case 1:  *r = q; *g = v; *b = p; break;
    case 2:  *r = p; *g = v; *b = t; break;
    case 3:  *r = p; *g = q; *b = v; break;
    case 4:  *r = t; *g = p; *b = v; break;
    default: *r = v; *g = p; *b = q; break;
    }
}

/**
 * @brief 效果任务主体：开灯时每帧渲染彩虹并推进相位（颜色后移），
 *        关灯时清一次灯带后低频轮询开关。
 *
 * @param argv 未使用。
 */
static void ws_task_entry(void *argv)
{
    uint16_t phase = 0; /* 8.8 定点：高 8 位为色相 */
    bool was_on = false;

    (void)argv;

    if (!ws2812_init()) {
        QLOGE("[tree] ws2812: init failed, task exits");
        s_ws_task = QOSA_NULL;
        qosa_task_delete(QOSA_NULL);
        return;
    }

    while (1) {
        if (ws2812_is_on()) {
            uint16_t i;

            for (i = 0; i < WS2812_LED_COUNT; i++) {
                /* 灯 i 的色相 = 相位 + 位置比例；相位递增即颜色向后平移 */
                uint8_t h = (uint8_t)((phase >> 8) +
                                      (uint32_t)i * WS2812_HUE_SPREAD / WS2812_LED_COUNT);

                ws_hsv(h, 255, WS2812_BRIGHTNESS,
                       &s_rgb[i * 3], &s_rgb[i * 3 + 1], &s_rgb[i * 3 + 2]);
            }
            (void)ws2812_show(s_rgb, WS2812_LED_COUNT);
            phase = (uint16_t)(phase + WS2812_HUE_STEP_X256);
            was_on = true;
            qosa_task_sleep_ms(WS2812_FRAME_MS);
        } else {
            if (was_on) {
                memset(s_rgb, 0, sizeof(s_rgb));
                (void)ws2812_show(s_rgb, WS2812_LED_COUNT);
                was_on = false;
            }
            qosa_task_sleep_ms(100);
        }
    }
}

void ws2812_app_start(void)
{
    int ret;

    if (s_ws_task != QOSA_NULL) {
        return;
    }
    ret = qosa_task_create(&s_ws_task, WS_TASK_STACK_SIZE, QOSA_PRIORITY_NORMAL,
                           "ws2812", ws_task_entry, QOSA_NULL);
    if (ret != QOSA_OK) {
        QLOGE("[tree] ws2812: task create failed: %d", ret);
        s_ws_task = QOSA_NULL;
    }
}