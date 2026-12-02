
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
    /* 两行等长同构布局，各 132px 宽，水平居中：
     * | 标签 72px（温度：/湿度：）| 数字容器 36px（3x12）| 单位 24px（℃/%）|
     * 单位位置固定；1~3 位数字在容器内整体居中；行距 = 字模高 24。 */
    const uint16_t row_w = 3 * FONT_MAX_WIDTH + 3 * FONT_DIGIT_WIDTH + FONT_MAX_WIDTH;
    const uint16_t x0 = (LCD_WIDTH - row_w) / 2;
    const uint16_t vx = x0 + 3 * FONT_MAX_WIDTH;           /* 数字容器起点 */
    const uint16_t ux = vx + 3 * FONT_DIGIT_WIDTH;         /* 单位起点（固定） */
    const uint16_t y1 = (LCD_HEIGHT - 3 * FONT_HEIGHT) / 2;
    const uint16_t y2 = y1 + 2 * FONT_HEIGHT;
    bool lcd_ok;
    /* 初值 "--" 与首屏占位一致，避免首轮重复绘制 */
    char prev1[4] = "--";
    char prev2[4] = "--";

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
        lcd_draw_string(x0, y1, "温度：", 0xFFFF, 0x0000);
        lcd_draw_string(x0, y2, "湿度：", 0xFFFF, 0x0000);
        lcd_draw_char(ux, y1, 0x2103, 0xFFFF, 0x0000); /* ℃ */
        lcd_draw_char(ux, y2, '%', 0xFFFF, 0x0000);
        /* 占位 --（2 位）在容器内居中：偏移 (3-2)*6=6 */
        lcd_draw_char(vx + FONT_DIGIT_WIDTH / 2, y1, '-', 0xFFFF, 0x0000);
        lcd_draw_char(vx + FONT_DIGIT_WIDTH / 2 + FONT_DIGIT_WIDTH, y1, '-', 0xFFFF, 0x0000);
        lcd_draw_char(vx + FONT_DIGIT_WIDTH / 2, y2, '-', 0xFFFF, 0x0000);
        lcd_draw_char(vx + FONT_DIGIT_WIDTH / 2 + FONT_DIGIT_WIDTH, y2, '-', 0xFFFF, 0x0000);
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
        char line1[4];
        char line2[4];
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

        /* 温度 -40~85（哨兵 -99 显示 --），湿度 0~100，均支持 1~3 位 */
        if (t >= 0 && t <= 99)
        {
            if (t < 10) { line1[0] = (char)('0' + t); line1[1] = '\0'; }
            else { line1[0] = (char)('0' + t / 10); line1[1] = (char)('0' + t % 10); line1[2] = '\0'; }
        }
        else
        {
            line1[0] = '-'; line1[1] = '-'; line1[2] = '\0';
        }
        if (h <= 100)
        {
            if (h < 10) { line2[0] = (char)('0' + h); line2[1] = '\0'; }
            else if (h < 100) { line2[0] = (char)('0' + h / 10U); line2[1] = (char)('0' + h % 10U); line2[2] = '\0'; }
            else { line2[0] = '1'; line2[1] = '0'; line2[2] = '0'; line2[3] = '\0'; }
        }
        else
        {
            line2[0] = '-'; line2[1] = '-'; line2[2] = '\0';
        }

        if (lcd_ok)
        {
            /* 数值变化时清整个容器再重画，n 位数字居中偏移 (3-n)*6 */
            if (line1[0] != prev1[0] || line1[1] != prev1[1] || line1[2] != prev1[2])
            {
                uint16_t n = (line1[1] == '\0') ? 1U : ((line1[2] == '\0') ? 2U : 3U);
                uint16_t dx = vx + (3U - n) * (FONT_DIGIT_WIDTH / 2);
                uint16_t i;

                lcd_fill(vx, y1, 3 * FONT_DIGIT_WIDTH, FONT_HEIGHT, 0x0000);
                for (i = 0; i < n; i++)
                {
                    lcd_draw_char(dx + i * FONT_DIGIT_WIDTH, y1, (uint8_t)line1[i], 0xFFFF, 0x0000);
                }
                prev1[0] = line1[0]; prev1[1] = line1[1]; prev1[2] = line1[2];
            }
            if (line2[0] != prev2[0] || line2[1] != prev2[1] || line2[2] != prev2[2])
            {
                uint16_t n = (line2[1] == '\0') ? 1U : ((line2[2] == '\0') ? 2U : 3U);
                uint16_t dx = vx + (3U - n) * (FONT_DIGIT_WIDTH / 2);
                uint16_t i;

                lcd_fill(vx, y2, 3 * FONT_DIGIT_WIDTH, FONT_HEIGHT, 0x0000);
                for (i = 0; i < n; i++)
                {
                    lcd_draw_char(dx + i * FONT_DIGIT_WIDTH, y2, (uint8_t)line2[i], 0xFFFF, 0x0000);
                }
                prev2[0] = line2[0]; prev2[1] = line2[1]; prev2[2] = line2[2];
            }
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