/*
 * 温湿度消息队列：AHT20 采集任务 -> LCD 显示任务的唯一数据通道。
 * LCD 侧 qosa_msgq_wait 阻塞挂起，无轮询开销。
 */
#include "sensor_data.h"

#include "qosa_def.h"
#include "qosa_sys.h"
#include "qosa_log.h"

#define QOS_LOG_TAG LOG_TAG_DEMO

#define SENSOR_QUEUE_DEPTH 4U

static qosa_msgq_t s_sensor_q = QOSA_NULL;

bool sensor_data_init(void)
{
    if (s_sensor_q != QOSA_NULL) {
        return true;
    }
    if (qosa_msgq_create(&s_sensor_q, sizeof(sensor_data_t), SENSOR_QUEUE_DEPTH) != QOSA_OK) {
        QLOGE("[tree] sensor: msgq create failed");
        s_sensor_q = QOSA_NULL;
        return false;
    }
    QLOGI("[tree] sensor: msgq ready (depth=%u)", (unsigned int)SENSOR_QUEUE_DEPTH);
    return true;
}

void sensor_data_publish(const sensor_data_t *data)
{
    if (s_sensor_q == QOSA_NULL || data == QOSA_NULL) {
        return;
    }
    /* 队列满说明 LCD 侧严重滞后：不阻塞采集，丢弃本条 */
    if (qosa_msgq_release(s_sensor_q, sizeof(sensor_data_t), (qosa_uint8_t *)data, QOSA_NO_WAIT) != QOSA_OK) {
        QLOGW("[tree] sensor: msgq full, sample dropped");
    }
}

bool sensor_data_get(sensor_data_t *out)
{
    if (s_sensor_q == QOSA_NULL || out == QOSA_NULL) {
        return false;
    }
    return qosa_msgq_wait(s_sensor_q, (qosa_uint8_t *)out, sizeof(sensor_data_t), QOSA_WAIT_FOREVER) == QOSA_OK;
}

int sensor_data_get_timeout(sensor_data_t *out, uint32_t timeout_ms)
{
    int ret;

    if (s_sensor_q == QOSA_NULL || out == QOSA_NULL) {
        return -1;
    }
    ret = qosa_msgq_wait(s_sensor_q, (qosa_uint8_t *)out, sizeof(sensor_data_t), timeout_ms);
    if (ret == QOSA_OK) {
        return 1;
    }
    if (ret == QOSA_ERROR_MSGQ_TIMEOUT_ERR) {
        return 0;
    }
    return -1;
}