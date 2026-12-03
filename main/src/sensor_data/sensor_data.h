#ifndef SENSOR_DATA_H
#define SENSOR_DATA_H

#include <stdbool.h>
#include <stdint.h>

/* 任务间传递的温湿度消息（0.1 单位；valid=false 表示采集失败） */
typedef struct {
    int32_t  temperature_tenths;
    uint32_t humidity_tenths;
    bool     valid;
} sensor_data_t;

/**
 * @brief 创建温湿度消息队列（容量 4，满时丢弃最旧策略由发布方处理）。
 *
 * 由 main 在启动两个任务前调用一次。
 *
 * @return true 表示队列就绪，false 表示创建失败。
 */
bool sensor_data_init(void);

/**
 * @brief AHT20 任务发布一条采样（队列满时不阻塞，丢弃本条并告警）。
 *
 * @param data 采样消息。
 */
void sensor_data_publish(const sensor_data_t *data);

/**
 * @brief LCD 任务阻塞等待下一条采样（无数据时挂起，不占 CPU）。
 *
 * @param out 输出消息。
 * @return true 表示收到消息，false 表示队列未初始化或等待出错。
 */
bool sensor_data_get(sensor_data_t *out);

/**
 * @brief 带超时等待采样，供 LCD 任务在等待间隙驱动雪花动画。
 *
 * @param out 输出消息。
 * @param timeout_ms 超时毫秒数。
 * @return 1 收到消息；0 超时（正常，继续动画）；-1 队列未初始化/出错。
 */
int sensor_data_get_timeout(sensor_data_t *out, uint32_t timeout_ms);

#endif /* SENSOR_DATA_H */
