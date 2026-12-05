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
#include "light_sensor.h"
#include "pir_sensor.h"
#include "ws2812.h"
#include "event_manager.h"
#include "app_logic.h"
#include "qosa_dev_eigen.h"
#include "unirtos_app_init_registry.h"

/* 启动任务栈：只做电压域/队列/拉起子任务，1KB 足够 */
#define CHRISTMAS_TREE_BOOT_TASK_STACK_SIZE 1024

static qosa_task_t g_boot_task = QOSA_NULL;

/**
 * @brief 启动任务：切电压域、建消息队列、拉起采集/显示两个任务后自删。
 *
 * 硬件操作不放系统按序初始化回调里，避免阻塞启动流程。
 *
 * @param argv 未使用。
 */
static void christmas_tree_boot_task(void *argv)
{
    (void)argv;

    QLOGI("[tree] main: boot task start");

    /* AHT20 与 LCD 同为 3.3V 逻辑，切换 GPIO 电源域 */
    if (qosa_gpio_set_voltage(VOL_3_30V) != QOSA_GPIO_SUCCESS) {
        QLOGW("[tree] main: set GPIO voltage 3.3V failed");
    }

    if (event_manager_init()) {
        app_logic_init(); /* 先订阅联动逻辑，再启动各任务 */
        lcd_app_start();
        aht20_app_start();
        light_sensor_app_start();
        pir_sensor_app_start();
        ws2812_app_start(); /* 灯带开关由 app_logic 按光敏/人体事件驱动 */
        QLOGI("[tree] main: tasks started");
    } else {
        QLOGE("[tree] main: event manager init failed, abort");
    }

    g_boot_task = QOSA_NULL;
}

/**
 * @brief 应用初始化入口：仅创建启动任务，立即返回。
 *
 * UNIRTOS_APP_EXPORT 是系统按序初始化回调，不宜直接做硬件初始化；
 * 实际初始化在启动任务中异步完成。
 */
void unir_christmas_tree_init(void)
{
    if (g_boot_task == QOSA_NULL) {
        int ret = qosa_task_create(&g_boot_task, CHRISTMAS_TREE_BOOT_TASK_STACK_SIZE,
                                   QOSA_PRIORITY_NORMAL, "tree_boot",
                                   christmas_tree_boot_task, QOSA_NULL);
        if (ret != QOSA_OK) {
            QLOGE("[tree] main: boot task create failed: %d", ret);
            g_boot_task = QOSA_NULL;
        }
    }
}
UNIRTOS_APP_EXPORT(700, "unir_christmas_tree_demo", unir_christmas_tree_init);
