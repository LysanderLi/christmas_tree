#ifndef PIR_SENSOR_H
#define PIR_SENSOR_H

#include <stdbool.h>

/* 当前人体感应状态（true=感应到人）。由采集任务周期更新，
 * 其他模块只读；bool 单字节读写在本平台原子，无需加锁。 */
extern volatile bool g_pir_person_present;

/**
 * @brief 初始化 PIR 引脚（复用为 GPIO 输入）并开始采集。
 *
 * @return true 表示引脚配置成功，false 表示失败。
 */
bool pir_sensor_init(void);

/**
 * @brief 创建人体感应采集任务（周期由 config.h 的 PIR_PERIOD_MS 配置，仅创建一次）。
 */
void pir_sensor_app_start(void);

#endif /* PIR_SENSOR_H */
