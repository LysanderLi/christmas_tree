#ifndef EVENT_MANAGER_H
#define EVENT_MANAGER_H

#include <stdbool.h>
#include <stdint.h>

/*
 * 事件管理器（参考 QuecPython solution-wearable EventMesh）：
 * 模块间以"事件ID + 数据"解耦，生产者 publish，消费者 subscribe。
 * publish 为同步分发：回调在发布者任务上下文执行，回调内应只做
 * 轻量动作（投队列/置标志/调开关接口），不得阻塞或做耗时 IO。
 */

/* 事件 ID */
typedef enum {
    EVT_SENSOR_SAMPLE = 0, /* 温湿度采样，data = event_sensor_sample_t* */
    EVT_LIGHT_LEVEL,       /* 光敏电压，data = event_light_level_t* */
    EVT_PIR_CHANGED,       /* 人体状态变化，data = event_pir_state_t* */
    EVT_MAX
} event_id_e;

/* 事件负载 */
typedef struct {
    int32_t  temperature_tenths; /* 0.1℃ */
    uint32_t humidity_tenths;    /* 0.1%RH */
    bool     valid;              /* false=采集失败 */
} event_sensor_sample_t;

typedef struct {
    int volt_mv; /* 光敏 ADC 电压 */
} event_light_level_t;

typedef struct {
    bool present; /* true=感应到人 */
} event_pir_state_t;

/**
 * @brief 事件回调原型。
 *
 * @param id 事件 ID。
 * @param data 事件负载指针（类型随事件而定），生命周期仅限回调期间。
 */
typedef void (*event_cb_t)(event_id_e id, const void *data);

/**
 * @brief 初始化事件管理器（清空订阅表）。可重复调用。
 *
 * @return true 表示就绪。
 */
bool event_manager_init(void);

/**
 * @brief 订阅事件（每个事件最多 EVENT_MAX_SUBSCRIBERS 个订阅者）。
 *
 * @param id 事件 ID。
 * @param cb 回调，不可为空；重复订阅同一回调会被忽略。
 * @return true 表示订阅成功，false 表示参数非法或订阅表满。
 */
bool event_subscribe(event_id_e id, event_cb_t cb);

/**
 * @brief 同步发布事件：依次调用该事件的所有订阅回调。
 *
 * 无订阅者时静默返回。回调异常不影响其他订阅者。
 *
 * @param id 事件 ID。
 * @param data 事件负载，可为空（无参事件）。
 */
void event_publish(event_id_e id, const void *data);

#endif /* EVENT_MANAGER_H */
