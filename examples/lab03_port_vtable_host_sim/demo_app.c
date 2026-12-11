/**
 * demo_app.c — 100% 平台无关的纯 C 温控状态机（含迟滞防抖）
 *
 * 注意：本文件不依赖任何 STM32/ESP32/8051 头文件，可直接运行在任何 MCU 或 PC 上。
 */

#include "demo_app.h"
#include <stddef.h>

static void apply_outputs(therm_app_t *app, bool fan, bool alarm)
{
    if (fan != app->fan_on) {
        app->fan_on = fan;
        app->ports->set_fan_relay(fan);
    }
    if (alarm != app->alarm_on) {
        app->alarm_on = alarm;
        app->ports->set_alarm_led(alarm);
    }
}

void therm_app_init(therm_app_t *app, const demo_ports_t *ports)
{
    app->ports = ports;
    app->state = THERM_NORMAL;
    app->last_temp_x10 = 250;
    app->last_sample_ms = 0U;
    app->fan_on = false;
    app->alarm_on = false;
    app->ports->set_fan_relay(false);
    app->ports->set_alarm_led(false);
    app->ports->log_msg("therm_app: init ok");
}

void therm_app_poll(therm_app_t *app)
{
    uint32_t now = app->ports->millis();
    if ((uint32_t)(now - app->last_sample_ms) < SAMPLE_INTERVAL_MS) {
        return;
    }
    app->last_sample_ms = now;

    int32_t t = app->ports->read_temp_x10();
    app->last_temp_x10 = t;

    switch (app->state) {
        case THERM_NORMAL:
            if (t >= TEMP_ALARM_ON_X10) {
                app->state = THERM_OVERTEMP_ALARM;
                apply_outputs(app, true, true);
                app->ports->log_msg("therm_app: NORMAL -> OVERTEMP_ALARM");
            } else if (t >= TEMP_FAN_ON_X10) {
                app->state = THERM_COOLING;
                apply_outputs(app, true, false);
                app->ports->log_msg("therm_app: NORMAL -> COOLING");
            }
            break;

        case THERM_COOLING:
            if (t >= TEMP_ALARM_ON_X10) {
                app->state = THERM_OVERTEMP_ALARM;
                apply_outputs(app, true, true);
                app->ports->log_msg("therm_app: COOLING -> OVERTEMP_ALARM");
            } else if (t <= TEMP_FAN_OFF_X10) {
                app->state = THERM_NORMAL;
                apply_outputs(app, false, false);
                app->ports->log_msg("therm_app: COOLING -> NORMAL");
            }
            break;

        case THERM_OVERTEMP_ALARM:
        default:
            if (t <= TEMP_ALARM_OFF_X10) {
                app->state = THERM_COOLING;
                apply_outputs(app, true, false);
                app->ports->log_msg("therm_app: OVERTEMP_ALARM -> COOLING");
            }
            break;
    }
}
