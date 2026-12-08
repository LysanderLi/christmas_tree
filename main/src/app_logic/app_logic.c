/*
 * 应用联动逻辑：通过 event_manager 订阅光敏/人体事件，
 * 与传感器模块完全解耦——传感器只发事件，本模块决定灯带开关。
 *
 * 规则：光敏电压 > STRIP_LIGHT_ON_MV（亮环境）或感应到人 → 开灯带；
 *       两者都不满足 → 关灯带。
 * 回调在传感器任务上下文执行，仅置状态+调 ws2812_set_on（轻量）。
 */
#include "app_logic.h"

#include "config.h"
#include "event_manager.h"
#include "ws2812.h"
#include "qosa_def.h"
#include "qosa_log.h"

#define QOS_LOG_TAG LOG_TAG_DEMO

#ifndef STRIP_LIGHT_ON_MV
#define STRIP_LIGHT_ON_MV 1700 /* 光敏电压阈值：高于此值视为亮环境 */
#endif
#ifndef STRIP_DIM_MV
#define STRIP_DIM_MV 1500 /* 亮度映射下限电压 */
#endif
#ifndef STRIP_FULL_MV
#define STRIP_FULL_MV 2000 /* 亮度映射上限电压 */
#endif
#ifndef STRIP_DIM_BRIGHTNESS
#define STRIP_DIM_BRIGHTNESS 80 /* 下限电压对应亮度 */
#endif
#ifndef STRIP_FULL_BRIGHTNESS
#define STRIP_FULL_BRIGHTNESS 255 /* 上限电压对应亮度（WS2812 上限 255） */
#endif

static bool s_bright = false;   /* 最近一次光敏判定：亮 */
static bool s_person = false;   /* 最近一次人体状态 */
static bool s_have_light = false; /* 是否已收到过光敏事件 */

/**
 * @brief 按最新光敏/人体状态刷新灯带开关（状态变化才动作）。
 */
static void app_logic_refresh(void)
{
    bool want = (s_have_light && s_bright) || s_person;

    if (want != ws2812_is_on()) {
        ws2812_set_on(want);
        QLOGI("[tree] logic: strip %s (bright=%d person=%d)",
              want ? "on" : "off", (int)s_bright, (int)s_person);
    }
}

/**
 * @brief 光敏事件回调：更新亮暗判定并刷新灯带。
 *
 * @param id 事件 ID。
 * @param data event_light_level_t 指针。
 */
static void on_light(event_id_e id, const void *data)
{
    const event_light_level_t *evt = (const event_light_level_t *)data;

    (void)id;
    if (evt != QOSA_NULL) {
        int mv = evt->volt_mv;
        uint8_t brightness;

        s_have_light = true;
        s_bright = (mv > STRIP_LIGHT_ON_MV);
        /* 电压 [DIM_MV, FULL_MV] 线性映射亮度 [DIM, FULL]，两端截断 */
        if (mv <= STRIP_DIM_MV) {
            brightness = STRIP_DIM_BRIGHTNESS;
        } else if (mv >= STRIP_FULL_MV) {
            brightness = STRIP_FULL_BRIGHTNESS;
        } else {
            brightness = (uint8_t)(STRIP_DIM_BRIGHTNESS +
                (mv - STRIP_DIM_MV) * (STRIP_FULL_BRIGHTNESS - STRIP_DIM_BRIGHTNESS) /
                (STRIP_FULL_MV - STRIP_DIM_MV));
        }
        if (brightness != ws2812_get_brightness()) {
            ws2812_set_brightness(brightness);
            if (LOG_WS2812_ENABLE) {
                QLOGI("[tree] logic: brightness %u (mv=%d)", (unsigned int)brightness, mv);
            }
        }
        app_logic_refresh();
    }
}

/**
 * @brief 人体事件回调：更新人体状态并刷新灯带。
 *
 * @param id 事件 ID。
 * @param data event_pir_state_t 指针。
 */
static void on_pir(event_id_e id, const void *data)
{
    const event_pir_state_t *evt = (const event_pir_state_t *)data;

    (void)id;
    if (evt != QOSA_NULL) {
        s_person = evt->present;
        app_logic_refresh();
    }
}

/**
 * @brief 初始化联动逻辑：订阅光敏/人体事件（回调驱动灯带开关）。
 *
 * 由 boot 任务在传感器任务启动前调用。
 */
void app_logic_init(void)
{
    (void)event_subscribe(EVT_LIGHT_LEVEL, on_light);
    (void)event_subscribe(EVT_PIR_CHANGED, on_pir);
    QLOGI("[tree] logic: subscribed light/pir (threshold=%d mV)", STRIP_LIGHT_ON_MV);
}
