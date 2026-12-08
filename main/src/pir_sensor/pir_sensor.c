/*
 * HC-SR501 人体红外感应模块：OUT 高电平=感应到人，低电平=无人。
 * 周期采集电平并更新全局状态 g_pir_person_present，供电灯联动等后续模块查询。
 * 引脚/功能号/采集周期在 config.h 配置。
 */
#include "pir_sensor.h"

#include "config.h"
#include "event_manager.h"
#include "qosa_def.h"
#include "qosa_sys.h"
#include "qosa_gpio.h"
#include "qosa_pinctrl.h"
#include "qosa_log.h"

#define QOS_LOG_TAG LOG_TAG_DEMO

/* ---------- 可调参数 ---------- */
#define PIR_TASK_STACK_SIZE 2048U

/* 采集周期兜底默认值：config.h 中的 PIR_PERIOD_MS 优先 */
#ifndef PIR_PERIOD_MS
#define PIR_PERIOD_MS 200U
#endif

volatile bool g_pir_person_present = false;

static qosa_task_t s_pir_task = QOSA_NULL;
static qosa_gpio_num_e s_pir_gpio = QOSA_GPIO_MAX;
static bool s_pin_ready = false;

/**
 * @brief 初始化 PIR 引脚：查默认配置、复用为 GPIO、输入无上下拉。
 *
 * 幂等；HC-SR501 OUT 为推挽输出，无需拉阻。
 *
 * @return true 表示引脚就绪，false 表示任一步失败（已打印错误日志）。
 */
bool pir_sensor_init(void)
{
    qosa_pin_cfg_t pin_cfg;

    if (s_pin_ready) {
        return true;
    }
    if (qosa_get_pin_default_cfg((qosa_uint8_t)PIR_OUT_PIN, &pin_cfg) != QOSA_GPIO_SUCCESS) {
        QLOGE("[tree] pir: pin %d lookup failed", (int)PIR_OUT_PIN);
        return false;
    }
    s_pir_gpio = (qosa_gpio_num_e)pin_cfg.gpio_num;
    if (qosa_pin_set_func(PIR_OUT_PIN, PIR_OUT_PIN_FUNC) != QOSA_PINCTRL_SUCCESS) {
        QLOGE("[tree] pir: pin %d func %d set failed", (int)PIR_OUT_PIN, (int)PIR_OUT_PIN_FUNC);
        return false;
    }
    /* HC-SR501 OUT 为推挽输出，输入无需上下拉 */
    if (qosa_gpio_init(s_pir_gpio, QOSA_GPIO_DIRECTION_INPUT, QOSA_GPIO_PULL_NONE,
                       QOSA_GPIO_LEVEL_LOW) != QOSA_GPIO_SUCCESS) {
        QLOGE("[tree] pir: gpio %d init failed", (int)s_pir_gpio);
        return false;
    }
    s_pin_ready = true;
    QLOGI("[tree] pir: ready pin=%d gpio=%d", (int)PIR_OUT_PIN, (int)s_pir_gpio);
    return true;
}

/**
 * @brief 采集任务主体：每 PIR_PERIOD_MS 读一次 OUT 电平更新全局状态。
 *
 * 状态翻转时打印一条日志（高=有人，低=无人），避免周期刷屏。
 *
 * @param argv 未使用。
 */
static void pir_task_entry(void *argv)
{
    (void)argv;

    if (!pir_sensor_init()) {
        QLOGE("[tree] pir: init failed, task exits");
        s_pir_task = QOSA_NULL;
        qosa_task_delete(QOSA_NULL);
        return;
    }

    while (1) {
        qosa_gpio_level_e level = QOSA_GPIO_LEVEL_LOW;

        if (qosa_gpio_get_level(s_pir_gpio, &level) == QOSA_GPIO_SUCCESS) {
            bool present = (level == QOSA_GPIO_LEVEL_HIGH);

            if (present != g_pir_person_present) {
                event_pir_state_t evt;

                g_pir_person_present = present;
                evt.present = present;
                event_publish(EVT_PIR_CHANGED, &evt);
                if (LOG_PIR_ENABLE) QLOGI("[tree] pir: %s", present ? "person detected" : "person left");
            }
        } else {
            if (LOG_PIR_ENABLE) QLOGW("[tree] pir: level read failed");
        }
        qosa_task_sleep_ms(PIR_PERIOD_MS);
    }
}

/**
 * @brief 创建人体感应采集任务（周期 PIR_PERIOD_MS，仅创建一次）。
 *
 * 任务创建失败会打印错误日志并保持可重试状态。
 */
void pir_sensor_app_start(void)
{
    int ret;

    if (s_pir_task != QOSA_NULL) {
        return;
    }
    ret = qosa_task_create(&s_pir_task, PIR_TASK_STACK_SIZE, QOSA_PRIORITY_NORMAL,
                           "pir", pir_task_entry, QOSA_NULL);
    if (ret != QOSA_OK) {
        QLOGE("[tree] pir: task create failed: %d", ret);
        s_pir_task = QOSA_NULL;
    }
}
