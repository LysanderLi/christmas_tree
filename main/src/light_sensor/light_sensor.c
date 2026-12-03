/*
 * 光敏模块采集（ADC0）：200ms 周期读电压并打印，供判断亮暗环境数值。
 * 后续拓展（如自动背光/灯光控制）基于 light_sensor_read 或本任务扩展。
 */
#include "light_sensor.h"

#include "config.h"
#include "qosa_def.h"
#include "qosa_sys.h"
#include "qosa_adc.h"
#include "qosa_log.h"

#define QOS_LOG_TAG LOG_TAG_DEMO

/* ---------- 可调参数 ---------- */
#define LIGHT_TASK_STACK_SIZE 2048U
#define LIGHT_PERIOD_MS       200U  /* 采集周期 */

static qosa_task_t s_light_task = QOSA_NULL;
static bool s_adc_ready = false;

/**
 * @brief 初始化 ADC0 量程（只执行一次）。
 *
 * @return true 表示量程设置成功。
 */
static bool light_adc_init(void)
{
    qosa_adc_aux_scale_e scale = LIGHT_ADC_SCALE;

    if (s_adc_ready) {
        return true;
    }
    if (qosa_adc_ioctl(LIGHT_ADC_CHANNEL, QOSA_ADC_IOCTL_SET_SCALE, &scale) != QOSA_ADC_SUCCESS) {
        QLOGE("[tree] light: ADC scale set failed");
        return false;
    }
    s_adc_ready = true;
    QLOGI("[tree] light: ADC%d ready (scale=%d)", (int)LIGHT_ADC_CHANNEL, (int)scale);
    return true;
}

bool light_sensor_read(int *volt_mv)
{
    if (volt_mv == QOSA_NULL || !light_adc_init()) {
        return false;
    }
    if (qosa_adc_get_volt(LIGHT_ADC_CHANNEL, volt_mv) != QOSA_ADC_SUCCESS) {
        QLOGW("[tree] light: ADC read failed");
        return false;
    }
    return true;
}

/**
 * @brief 采集任务主体：200ms 读一次 ADC0 电压并打印。
 *
 * @param argv 未使用。
 */
static void light_task_entry(void *argv)
{
    int volt;

    (void)argv;

    while (1) {
        if (light_sensor_read(&volt)) {
            QLOGI("[tree] light: %d mV", volt);
        }
        qosa_task_sleep_ms(LIGHT_PERIOD_MS);
    }
}

void light_sensor_app_start(void)
{
    int ret;

    if (s_light_task != QOSA_NULL) {
        return;
    }
    ret = qosa_task_create(&s_light_task, LIGHT_TASK_STACK_SIZE, QOSA_PRIORITY_NORMAL,
                           "light", light_task_entry, QOSA_NULL);
    if (ret != QOSA_OK) {
        QLOGE("[tree] light: task create failed: %d", ret);
        s_light_task = QOSA_NULL;
    }
}
