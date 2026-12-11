/**
 * Lab 01: 嵌入式 C 位操作、非阻塞按键消抖与有限状态机（FSM + 硬超时兜底）
 *
 * 教学目标（对应第 2 章 & 第 3 章）：
 *   1. 掌握安全寄存器位操作（置位/清零/翻转/位域掩码修改）
 *   2. 理解无符号时间差如何免疫 uint32_t 49.7 天回绕溢出
 *   3. 用 20ms 非阻塞状态过滤机械按键毛刺，绝不使用 delay_ms()
 *   4. 用有限状态机控制虚拟执行机构，演示正常到位与超时卡滞安全停机
 */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#define BIT(n)              (1U << (n))
#define DEBOUNCE_MS         20U
#define ACTUATOR_TIMEOUT_MS 3000U

static int s_failures = 0;

static void check(bool cond, const char *desc)
{
    if (cond) {
        printf("  [ OK ] %s\n", desc);
    } else {
        printf("  [FAIL] %s\n", desc);
        s_failures++;
    }
}

/* 无符号时间差判断：即使 now_ms 刚跨过 0xFFFFFFFF 回到 0 依然 100% 精确 */
static bool time_elapsed(uint32_t now_ms, uint32_t start_ms, uint32_t timeout_ms)
{
    return (uint32_t)(now_ms - start_ms) >= timeout_ms;
}

/* -------------------------------------------------------------------------- */
/* 1. 非阻塞按键消抖模块                                                      */
/* -------------------------------------------------------------------------- */

typedef struct {
    bool     stable_pressed;
    bool     raw_last;
    uint32_t change_tick;
} debounce_key_t;

static void key_init(debounce_key_t *k, uint32_t now_ms)
{
    k->stable_pressed = false;
    k->raw_last = false;
    k->change_tick = now_ms;
}

/* 返回 true 仅表示检测到一次消抖后的“有效按下边沿” */
static bool key_poll(debounce_key_t *k, bool raw_pressed, uint32_t now_ms)
{
    if (raw_pressed != k->raw_last) {
        k->raw_last = raw_pressed;
        k->change_tick = now_ms;
        return false;
    }
    if ((raw_pressed != k->stable_pressed) &&
        time_elapsed(now_ms, k->change_tick, DEBOUNCE_MS)) {
        k->stable_pressed = raw_pressed;
        return k->stable_pressed;
    }
    return false;
}

/* -------------------------------------------------------------------------- */
/* 2. 带硬超时兜底的执行机构状态机                                            */
/* -------------------------------------------------------------------------- */

typedef enum {
    FSM_IDLE = 0,
    FSM_RUNNING,
    FSM_DONE,
    FSM_FAULT
} actuator_state_t;

typedef struct {
    actuator_state_t state;
    bool             motor_on;
    uint32_t         start_ms;
} actuator_fsm_t;

static void fsm_init(actuator_fsm_t *f)
{
    f->state = FSM_IDLE;
    f->motor_on = false;
    f->start_ms = 0U;
}

static void fsm_poll(actuator_fsm_t *f,
                     bool start_edge,
                     bool reset_edge,
                     bool limit_reached,
                     uint32_t now_ms)
{
    switch (f->state) {
        case FSM_IDLE:
            f->motor_on = false;
            if (start_edge) {
                f->state = FSM_RUNNING;
                f->motor_on = true;
                f->start_ms = now_ms;
            }
            break;

        case FSM_RUNNING:
            if (limit_reached) {
                f->motor_on = false;
                f->state = FSM_DONE;
            } else if (time_elapsed(now_ms, f->start_ms, ACTUATOR_TIMEOUT_MS)) {
                /* 故障安全原则（Fail-Safe）：超时第一时间切断电机驱动 */
                f->motor_on = false;
                f->state = FSM_FAULT;
            }
            break;

        case FSM_DONE:
            f->motor_on = false;
            if (reset_edge) {
                f->state = FSM_IDLE;
            }
            break;

        case FSM_FAULT:
        default:
            f->motor_on = false;
            if (reset_edge) {
                f->state = FSM_IDLE;
            }
            break;
    }
}

int main(void)
{
    printf("=== Lab 01: Bit Ops, Debounce & Non-blocking FSM ===\n");

    /* Part 1: 寄存器位操作测试 */
    {
        uint32_t reg = 0x000000A0U; /* 1010_0000 */
        reg |= BIT(0);
        check(reg == 0xA1U, "BIT(0) 置 1 且不破坏高位");
        reg &= ~BIT(7);
        check(reg == 0x21U, "BIT(7) 清 0 且保留其他位");
        reg ^= BIT(5);
        check(reg == 0x01U, "BIT(5) 翻转成功");
        /* 安全修改 bit[6:4] 位域为 0b101 (5) */
        reg = (reg & ~(0x07U << 4)) | (5U << 4);
        check(reg == 0x51U, "多位位域掩码写入精确");
    }

    /* Part 2: uint32_t 49.7 天回绕免疫验证 */
    {
        uint32_t start = 0xFFFFFFF0U;
        uint32_t after_15ms = 0xFFFFFFFFU;
        uint32_t after_20ms = 0x00000004U; /* 已回绕溢出 */
        check(!time_elapsed(after_15ms, start, 20U), "回绕前 15ms 未超时");
        check(time_elapsed(after_20ms, start, 20U), "跨 0xFFFFFFFF 回绕后 20ms 准确触发");
    }

    /* Part 3: 按键毛刺过滤 + 正常到位流程 */
    {
        debounce_key_t key_start;
        actuator_fsm_t fsm;
        uint32_t now = 0U;
        bool triggered = false;

        key_init(&key_start, now);
        fsm_init(&fsm);

        /* 模拟 10ms 电磁干扰毛刺（不足 20ms，必须被滤掉） */
        for (now = 0U; now < 10U; now++) {
            if (key_poll(&key_start, true, now)) {
                triggered = true;
            }
        }
        for (; now < 25U; now++) {
            if (key_poll(&key_start, false, now)) {
                triggered = true;
            }
        }
        check(!triggered, "10ms 毛刺被消抖逻辑完全过滤");

        /* 模拟真实按下 30ms：应只在稳定满 20ms 那一刻触发 1 次 */
        int press_events = 0;
        for (; now < 60U; now++) {
            bool edge = key_poll(&key_start, true, now);
            if (edge) {
                press_events++;
            }
            fsm_poll(&fsm, edge, false, false, now);
        }
        check(press_events == 1, "持续按下 35ms 仅触发 1 次边沿事件");
        check((fsm.state == FSM_RUNNING) && fsm.motor_on, "FSM 进入 RUNNING 且开启电机");

        /* 500ms 后限位开关到位 */
        now += 500U;
        fsm_poll(&fsm, false, false, true, now);
        check((fsm.state == FSM_DONE) && !fsm.motor_on, "到位传感器触发 -> DONE 并关闭电机");

        /* 复位回 IDLE */
        fsm_poll(&fsm, false, true, false, now + 10U);
        check(fsm.state == FSM_IDLE, "复位键返回 IDLE");
    }

    /* Part 4: 机构卡滞硬超时保护验证 */
    {
        actuator_fsm_t fsm;
        fsm_init(&fsm);

        fsm_poll(&fsm, true, false, false, 1000U);
        check((fsm.state == FSM_RUNNING) && fsm.motor_on, "再次启动进入 RUNNING");

        /* 经过 2999ms 尚未超时 */
        fsm_poll(&fsm, false, false, false, 3999U);
        check((fsm.state == FSM_RUNNING) && fsm.motor_on, "2999ms 时仍在运行");

        /* 到达 3000ms 硬超时：自动停机并进入 FAULT */
        fsm_poll(&fsm, false, false, false, 4000U);
        check((fsm.state == FSM_FAULT) && !fsm.motor_on, "3000ms 卡滞超时 -> FAULT 且紧急切断电机");
    }

    printf("\nResult: %s (%d failure(s))\n", s_failures == 0 ? "ALL PASS" : "FAILED", s_failures);
    return s_failures == 0 ? 0 : 1;
}
