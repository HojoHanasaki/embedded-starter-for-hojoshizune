/**
 * main_host.c — PC 端无硬件仿真测试桩（Host Simulator）
 *
 * 教学目标（对应第 6 章）：
 *   通过注入假时钟、假温度传感器与假继电器，在 PC 上毫秒级验证全部温控状态与迟滞边界，
 *   不需要吹风机加热板子也能稳定复现 65°C 过温报警！
 */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "demo_app.h"

static uint32_t s_sim_ms = 0U;
static int32_t  s_sim_temp_x10 = 250;
static bool     s_hw_fan = false;
static bool     s_hw_alarm = false;
static int      s_fan_toggle_count = 0;
static int      s_failures = 0;

static void check(bool cond, const char *desc)
{
    if (cond) {
        printf("  [ OK ] %s\n", desc);
    } else {
        printf("  [FAIL] %s\n", desc);
        s_failures++;
    }
}

static uint32_t mock_millis(void)
{
    return s_sim_ms;
}

static int32_t mock_read_temp_x10(void)
{
    return s_sim_temp_x10;
}

static void mock_set_fan(bool on)
{
    s_hw_fan = on;
    s_fan_toggle_count++;
}

static void mock_set_alarm(bool on)
{
    s_hw_alarm = on;
}

static void mock_log(const char *msg)
{
    printf("    [LOG %4u ms] %s\n", (unsigned)s_sim_ms, msg);
}

static void step_sample(therm_app_t *app, int32_t temp_x10)
{
    s_sim_temp_x10 = temp_x10;
    s_sim_ms += SAMPLE_INTERVAL_MS;
    therm_app_poll(app);
}

int main(void)
{
    printf("=== Lab 03: Port Vtable Decoupling & PC Host Simulator ===\n");

    const demo_ports_t host_ports = {
        .millis        = mock_millis,
        .read_temp_x10 = mock_read_temp_x10,
        .set_fan_relay = mock_set_fan,
        .set_alarm_led = mock_set_alarm,
        .log_msg       = mock_log,
    };

    therm_app_t app;
    therm_app_init(&app, &host_ports);
    s_fan_toggle_count = 0;

    /* 1. 常温 28.0°C：保持 NORMAL */
    step_sample(&app, 280);
    check((app.state == THERM_NORMAL) && !s_hw_fan && !s_hw_alarm, "28.0°C 保持 NORMAL");

    /* 2. 升温至 40.5°C：进入 COOLING 开风扇 */
    step_sample(&app, 405);
    check((app.state == THERM_COOLING) && s_hw_fan && !s_hw_alarm, "40.5°C 开启散热风扇");

    /* 3. 迟滞区测试（38.0°C / 39.5°C 反复波动）：风扇应保持开启，绝不抖动继电器！ */
    step_sample(&app, 380);
    step_sample(&app, 395);
    step_sample(&app, 370);
    check((app.state == THERM_COOLING) && s_hw_fan && (s_fan_toggle_count == 1),
          "37~39.5°C 迟滞区内风扇稳定不抖动（避免烧继电器触点）");

    /* 4. 模拟异常过温 62.0°C：进入 OVERTEMP_ALARM */
    step_sample(&app, 620);
    check((app.state == THERM_OVERTEMP_ALARM) && s_hw_fan && s_hw_alarm,
          "62.0°C 触发过温报警且保持强制散热");

    /* 5. 回落至 57.0°C（仍在报警迟滞内）：维持报警 */
    step_sample(&app, 570);
    check((app.state == THERM_OVERTEMP_ALARM) && s_hw_alarm, "57.0°C 报警迟滞保持");

    /* 6. 降至 54.0°C：解除报警回到 COOLING；再降至 35.0°C：关闭风扇回到 NORMAL */
    step_sample(&app, 540);
    check((app.state == THERM_COOLING) && s_hw_fan && !s_hw_alarm, "54.0°C 解除报警继续降温");

    step_sample(&app, 350);
    check((app.state == THERM_NORMAL) && !s_hw_fan && !s_hw_alarm, "35.0°C 关闭风扇回归 NORMAL");

    printf("\nResult: %s (%d failure(s))\n", s_failures == 0 ? "ALL PASS" : "FAILED", s_failures);
    return s_failures == 0 ? 0 : 1;
}
