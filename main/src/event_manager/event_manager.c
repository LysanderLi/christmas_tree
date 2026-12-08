/*
 * 事件管理器实现：静态订阅表 + 同步分发。
 * 参考 QuecPython solution-wearable 的 EventMesh（subscribe/publish）。
 * 订阅仅发生在启动阶段（boot 任务串行拉起各模块），运行期只读表，
 * 故无需加锁；如将来支持运行期动态订阅，需补互斥。
 */
#include "event_manager.h"

#include "qosa_def.h"
#include "qosa_log.h"

#define QOS_LOG_TAG LOG_TAG_DEMO

#define EVENT_MAX_SUBSCRIBERS 4U

static event_cb_t s_subscribers[EVT_MAX][EVENT_MAX_SUBSCRIBERS];

/**
 * @brief 初始化事件管理器：清空订阅表。可重复调用。
 *
 * @return true 表示就绪。
 */
bool event_manager_init(void)
{
    uint32_t i;
    uint32_t j;

    for (i = 0; i < EVT_MAX; i++) {
        for (j = 0; j < EVENT_MAX_SUBSCRIBERS; j++) {
            s_subscribers[i][j] = QOSA_NULL;
        }
    }
    QLOGI("[tree] event: manager ready");
    return true;
}

/**
 * @brief 订阅事件（每事件最多 EVENT_MAX_SUBSCRIBERS 个订阅者，重复订阅忽略）。
 *
 * @param id 事件 ID。
 * @param cb 回调，不可为空。
 * @return true 表示订阅成功（或已订阅），false 表示参数非法或订阅表满。
 */
bool event_subscribe(event_id_e id, event_cb_t cb)
{
    uint32_t j;

    if (id >= EVT_MAX || cb == QOSA_NULL) {
        return false;
    }
    for (j = 0; j < EVENT_MAX_SUBSCRIBERS; j++) {
        if (s_subscribers[id][j] == cb) {
            return true; /* 已订阅 */
        }
    }
    for (j = 0; j < EVENT_MAX_SUBSCRIBERS; j++) {
        if (s_subscribers[id][j] == QOSA_NULL) {
            s_subscribers[id][j] = cb;
            return true;
        }
    }
    QLOGE("[tree] event: subscribe table full (id=%d)", (int)id);
    return false;
}

/**
 * @brief 同步发布事件：在发布者任务上下文依次调用所有订阅回调。
 *
 * 无订阅者时静默返回。
 *
 * @param id 事件 ID。
 * @param data 事件负载，可为空。
 */
void event_publish(event_id_e id, const void *data)
{
    uint32_t j;

    if (id >= EVT_MAX) {
        return;
    }
    for (j = 0; j < EVENT_MAX_SUBSCRIBERS; j++) {
        if (s_subscribers[id][j] != QOSA_NULL) {
            s_subscribers[id][j](id, data);
        }
    }
}
