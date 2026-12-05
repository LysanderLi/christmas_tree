#ifndef APP_LOGIC_H
#define APP_LOGIC_H

/**
 * @brief 初始化应用联动逻辑：订阅光敏/人体事件，驱动灯带开关。
 *
 * 规则：光敏电压 > STRIP_LIGHT_ON_MV 或感应到人 → 灯带开；否则关。
 * 由 boot 任务在 event_manager 与各传感器任务启动前调用。
 */
void app_logic_init(void);

#endif /* APP_LOGIC_H */
