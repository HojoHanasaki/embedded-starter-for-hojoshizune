/**
 * demo_port.h — 硬件抽象接口层（Port Vtable）
 *
 * 核心原则：
 *   业务层（demo_app.c）只依赖这个纯 C 头文件，绝不 #include 任何芯片 HAL 头文件。
 *   真机编译时链接 port_mcu.c；PC 单元测试时链接 main_host.c 里的模拟桩。
 */

#ifndef DEMO_PORT_H
#define DEMO_PORT_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint32_t (*millis)(void);
    int32_t  (*read_temp_x10)(void);      /* 读取温度（0.1°C 为单位，例：352 = 35.2°C） */
    void     (*set_fan_relay)(bool on);   /* 控制散热风扇继电器 */
    void     (*set_alarm_led)(bool on);   /* 控制过温报警指示灯 */
    void     (*log_msg)(const char *msg); /* 输出调试日志 */
} demo_ports_t;

#endif /* DEMO_PORT_H */
