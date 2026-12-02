//QOSA core definition header
#include "qosa_def.h"
//Include QOSA system API header
#include "qosa_sys.h"
//Include QOSA log system header file
#include "qosa_log.h"

//Define log information
#define QOS_LOG_TAG   LOG_TAG_DEMO

#include "lcd.h"
#include "aht20.h"
#include "sensor_data.h"
#include "qosa_dev_eigen.h"
#include "unirtos_app_init_registry.h"

/**
 * @brief 应用初始化入口：建消息队列并拉起采集/显示两个任务。
 *
 * 任务解耦：aht20 任务每 3s 采集发布，lcd 任务阻塞收消息刷新界面，
 * 本入口不驻留任务，创建完成即返回。
 * 由 UNIRTOS_APP_EXPORT 注册，系统启动时按优先级 700 自动调用。
 */
void unir_hello_world_init(void)
{
    QLOGI("[tree] main: app init");

    /* AHT20 与 LCD 同为 3.3V 逻辑，切换 GPIO 电源域 */
    if (qosa_gpio_set_voltage(VOL_3_30V) != QOSA_GPIO_SUCCESS) {
        QLOGW("[tree] main: set GPIO voltage 3.3V failed");
    }

    if (!sensor_data_init()) {
        QLOGE("[tree] main: sensor queue init failed, abort");
        return;
    }

    lcd_app_start();
    aht20_app_start();
    QLOGI("[tree] main: tasks started");
}
UNIRTOS_APP_EXPORT(700, "unir_hello_world_demo", unir_hello_world_init);
