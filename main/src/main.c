
//QOSA core definition header
#include "qosa_def.h"
//Include QOSA system API header
#include "qosa_sys.h"
//Include QOSA log system header file
#include "qosa_log.h"

//Define log information
#define QOS_LOG_TAG   LOG_TAG_DEMO

#include "lcd.h"
#include "font.h"
#include "aht20.h"
#include "qosa_dev_eigen.h"
#include "unirtos_app_init_registry.h"

//Task stack: LCD text rendering + sensor reads need >1KB (1024 overflowed -> boot crash)
#define UNIR_HELLO_WORLD_DEMO_TASK_STACK_SIZE 4096
//Define hello world task priority as normal
#define UNIR_HELLO_WORLD_DEMO_TASK_PRIO QOSA_PRIORITY_NORMAL

//Declare global task handle and initialize as NULL
static qosa_task_t g_unir_hello_world_demo_task = QOSA_NULL;

/**
 * @brief 主任务：LCD 显示温湿度界面，每 2 秒读 AHT20 刷新数值。
 *
 * 流程：LCD 初始化 -> 背光 80% -> 黑底白字居中显示两行温湿度；
 * 之后每 2 秒读 AHT20 刷新数值（只重绘变化字符，不全屏清屏）。
 * LCD 初始化失败时跳过显示，仅打印传感器日志。
 *
 * @param ctx 任务创建时传入的参数，本任务未使用。
 */
static void unir_hello_world_demo_process(void *ctx)
{
    /* 两行 24px 文本，行距 8：整体高 56，垂直居中 */
    /* 行1 "温度：XX ℃" 7字符=168宽；行2 "湿度：XX%" 6字符=144宽，各自水平居中 */
    const uint16_t x1 = (LCD_WIDTH - 7 * FONT_WIDTH) / 2;
    const uint16_t x2 = (LCD_WIDTH - 6 * FONT_WIDTH) / 2;
    const uint16_t y1 = (LCD_HEIGHT - (2 * FONT_HEIGHT + 8)) / 2;
    const uint16_t y2 = y1 + FONT_HEIGHT + 8;
    bool lcd_ok;
    /* 初值 "--" 与首屏占位一致，避免首轮重复绘制 */
    char prev1[3] = "--";
    char prev2[3] = "--";

    /* AHT20 与 LCD 同为 3.3V 逻辑，切换 GPIO 电源域 */
    if (qosa_gpio_set_voltage(VOL_3_30V) != QOSA_GPIO_SUCCESS) {
        QLOGW("[tree] demo: set GPIO voltage 3.3V failed");
    }
    QLOGI("[tree] demo: lcd init start");
    lcd_ok = lcd_init();
    if (lcd_ok)
    {
        QLOGI("[tree] demo: lcd init ok, text display begin");
        lcd_set_backlight(80);
        lcd_clear(0x0000);
        lcd_draw_string(x1, y1, "温度：-- ℃", 0xFFFF, 0x0000);
        lcd_draw_string(x2, y2, "湿度：--%", 0xFFFF, 0x0000);
        QLOGI("[tree] demo: text display done");
    }
    else
    {
        QLOGE("[tree] demo: lcd init failed, sensor log only");
    }

    //Main loop: read AHT20 every 2s, redraw only changed characters
    while (1)
    {
        aht20_sample_t sample;
        char line1[3];
        char line2[3];
        int t;
        unsigned int h;

        if (aht20_read(&sample))
        {
            t = (int)(sample.temperature_tenths / 10);
            h = (unsigned int)(sample.humidity_tenths / 10U);
            QLOGI("[tree] demo: T=%d C RH=%u %%", t, h);
        }
        else
        {
            t = -99; /* 哨兵值：显示 -- */
            h = 999;
            QLOGW("[tree] demo: aht20 read failed, show --");
        }

        if (t >= 0 && t <= 99)
        {
            line1[0] = (char)('0' + t / 10);
            line1[1] = (char)('0' + t % 10);
        }
        else
        {
            line1[0] = '-';
            line1[1] = '-';
        }
        if (h <= 99)
        {
            line2[0] = (char)('0' + h / 10U);
            line2[1] = (char)('0' + h % 10U);
        }
        else
        {
            line2[0] = '-';
            line2[1] = '-';
        }
        line1[2] = '\0';
        line2[2] = '\0';

        if (lcd_ok)
        {
            /* 数值位于每行第 4、5 个字符（温度：XX / 湿度：XX） */
            uint16_t v1 = x1 + 3 * FONT_WIDTH;
            uint16_t v2 = x2 + 3 * FONT_WIDTH;

            if (line1[0] != prev1[0]) { lcd_draw_char(v1, y1, (uint8_t)line1[0], 0xFFFF, 0x0000); }
            if (line1[1] != prev1[1]) { lcd_draw_char(v1 + FONT_WIDTH, y1, (uint8_t)line1[1], 0xFFFF, 0x0000); }
            if (line2[0] != prev2[0]) { lcd_draw_char(v2, y2, (uint8_t)line2[0], 0xFFFF, 0x0000); }
            if (line2[1] != prev2[1]) { lcd_draw_char(v2 + FONT_WIDTH, y2, (uint8_t)line2[1], 0xFFFF, 0x0000); }
            prev1[0] = line1[0]; prev1[1] = line1[1];
            prev2[0] = line2[0]; prev2[1] = line2[1];
        }

        qosa_task_sleep_ms(2000);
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