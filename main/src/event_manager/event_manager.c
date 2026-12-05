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
