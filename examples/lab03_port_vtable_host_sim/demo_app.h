#ifndef DEMO_APP_H
#define DEMO_APP_H

#include <stdbool.h>
#include <stdint.h>
#include "demo_port.h"

typedef enum {
    THERM_NORMAL = 0,
    THERM_COOLING,
    THERM_OVERTEMP_ALARM
} therm_state_t;

typedef struct {
    const demo_ports_t *ports;
    therm_state_t       state;
    int32_t             last_temp_x10;
    uint32_t            last_sample_ms;
    bool                fan_on;
    bool                alarm_on;
} therm_app_t;

/* 温控迟滞阈值（防止在临界温度附近频繁抖动吸合继电器！） */
#define TEMP_FAN_ON_X10    400  /* >= 40.0°C 开风扇 */
#define TEMP_FAN_OFF_X10   360  /* <= 36.0°C 关风扇（4°C 迟滞回差） */
#define TEMP_ALARM_ON_X10  600  /* >= 60.0°C 触发过温报警 */
#define TEMP_ALARM_OFF_X10 550  /* <= 55.0°C 解除报警 */
#define SAMPLE_INTERVAL_MS 100U

void therm_app_init(therm_app_t *app, const demo_ports_t *ports);
void therm_app_poll(therm_app_t *app);

#endif /* DEMO_APP_H */
