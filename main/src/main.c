
//QOSA core definition header
#include "qosa_def.h"
//Include QOSA system API header
#include "qosa_sys.h"
//Include QOSA log system header file
#include "qosa_log.h"

//Define log information
#define QOS_LOG_TAG   LOG_TAG_DEMO

#include "lcd.h"
#include "unirtos_app_init_registry.h"

//Define stack size of hello world task as 1024 bytes
#define UNIR_HELLO_WORLD_DEMO_TASK_STACK_SIZE 1024
//Define hello world task priority as normal
#define UNIR_HELLO_WORLD_DEMO_TASK_PRIO QOSA_PRIORITY_NORMAL

//Declare global task handle and initialize as NULL
static qosa_task_t g_unir_hello_world_demo_task = QOSA_NULL;

/**
 * @brief hello world 任务主体：先执行 LCD 三色演示，再循环打印计数日志。
 *
 * LCD 演示流程：初始化 -> 背光 80% -> 红/绿/蓝全屏各停留 500ms，最终停在蓝色。
 * LCD 初始化失败时跳过演示，不影响计数日志循环。
 *
 * @param ctx 任务创建时传入的参数，本任务未使用。
 */
static void unir_hello_world_demo_process(void *ctx)
{
    //Initialize counter
    int hello_world_cnt = 0;

    //ST7789 LCD demo: init, then show red/green/blue full-screen fills
    QLOGI("[tree] demo: lcd init start");
    if (lcd_init())
    {
        QLOGI("[tree] demo: lcd init ok, color test begin");
        lcd_set_backlight(80);
        lcd_clear(0xF800); /* red */
        qosa_task_sleep_ms(500);
        lcd_clear(0x07E0); /* green */
        qosa_task_sleep_ms(500);
        lcd_clear(0x001F); /* blue */
        QLOGI("[tree] demo: color test done (stay blue)");
    }
    else
    {
        QLOGE("[tree] demo: lcd init failed, skip color test");
    }

    //Infinite loop
    while (1)
    {
        //Print verbose log showing the current count value
        QLOGV("hello world count=%d", hello_world_cnt++);
        //Task sleeps for 1000 ms (1 second)
        qosa_task_sleep_ms(1000);
    }
}

/**
 * @brief hello world 演示初始化入口：创建演示任务（仅创建一次）。
 *
 * 由 UNIRTOS_APP_EXPORT 注册，系统启动时按优先级 700 自动调用。
 */
void unir_hello_world_init(void)
{
    //Print verbose log indicating entry into hello world demo
    QLOGI("[tree] demo: enter hello world init");
    //Check if the task has not been created yet
    if (g_unir_hello_world_demo_task == QOSA_NULL)
    {
        //Create hello world task
        qosa_task_create(
            &g_unir_hello_world_demo_task,                //Task handle pointer
            UNIR_HELLO_WORLD_DEMO_TASK_STACK_SIZE,        //Task stack size
            UNIR_HELLO_WORLD_DEMO_TASK_PRIO,              //Task priority
            "unir_hello_world_demo",                      //Task name
            unir_hello_world_demo_process,                //Task handler
            QOSA_NULL);                                   //Task parameter
    }
}
UNIRTOS_APP_EXPORT(700, "unir_hello_world_demo", unir_hello_world_init);