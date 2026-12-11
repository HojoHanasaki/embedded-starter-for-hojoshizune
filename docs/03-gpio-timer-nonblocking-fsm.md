# 第 3 章：告别 `delay()`！硬件节拍与非阻塞状态机

> 新手写单片机最容易掉进的坑，就是到处写 `delay_ms(500)`。一旦加了第 2 个任务（比如“一边闪灯、一边扫按键、一边收串口”），阻塞延时就会让整块板子变得迟钝甚至丢数据。**学会“1ms Tick + 非阻塞状态机（FSM）”，你就跨过了新手和工程师的第一道分水岭。**

---

## 3.1 为什么主循环里禁止死等？

假设按键处理里写了 `delay_ms(20)` 消抖，电机启动写了 `delay_ms(1000)`，串口等待回包写了 `while (!rx_done);`：
- 电机跑的那 1 秒里，急停按键按烂都没反应；
- 串口线松了，主循环永久卡死在 `while (!rx_done)`，看门狗直接把系统复掉。

**正确架构：前后台（Super-Loop）非阻塞调度**
1. 硬件定时器每 **1 ms** 产生一次中断，只做一件事：`g_tick_ms++`（耗时不到 1 微秒）；
2. `main()` 的 `while (1)` 主循环高速轮询各个模块的 `*_poll(now_ms)` 函数；
3. **每个模块内部用 `switch (state)` 记住当前进度，每次调用只检查条件/推进一步，立刻返回，绝不死等！**

---

## 3.2 按键消抖的正确姿势

机械按键按下/松开的瞬间会产生 **5–15 ms 的物理弹跳毛刺**。非阻塞消抖不需要 `delay_ms(20)`，只需记录“电平持续稳定了多少毫秒”：

```c
typedef struct {
    bool     stable_pressed;   /* 消抖后的稳定状态 */
    bool     raw_last;         /* 上一次原始电平 */
    uint32_t change_tick;      /* 原始电平发生变化的时刻 */
} debounce_key_t;

/* 每次主循环调用；返回 true 表示捕获到一次干净的“按下边沿” */
bool key_poll(debounce_key_t *k, bool raw_pressed, uint32_t now_ms)
{
    if (raw_pressed != k->raw_last) {
        k->raw_last = raw_pressed;
        k->change_tick = now_ms;
        return false;
    }
    if ((raw_pressed != k->stable_pressed) &&
        ((uint32_t)(now_ms - k->change_tick) >= 20U)) {
        k->stable_pressed = raw_pressed;
        return k->stable_pressed; /* 仅在稳定按下那一刻触发一次事件 */
    }
    return false;
}
```

---

## 3.3 有限状态机（FSM）+ 硬超时兜底

以一个通用的“自动执行机构（例如推杆/阀门/传送带）”为例：按下启动键后打开电机，等到位传感器触发后停止；但如果机构卡死超过 3 秒还没到位，**必须自动停机报错**，绝不能烧电机！

```mermaid
stateDiagram-v2
    [*] --> IDLE
    IDLE --> RUNNING : 按下启动键 (开启输出 + 记录 start_ms)
    RUNNING --> DONE : 到位传感器触发 (关闭输出)
    RUNNING --> FAULT : 超过 3000ms 未到位 (紧急关输出 + 报错)
    DONE --> IDLE : 自动/手动复位
    FAULT --> IDLE : 按下复位键清故障
```

**写好状态机的 3 条工程铁律**：
1. **每个等待态必须配硬超时（Timeout）**：任何依赖外部传感器或远端应答的状态，都要有超时保护；
2. **故障安全默认态（Fail-Safe）**：进入 `FAULT` 或异常分支时，**第一时间关闭所有大功率执行器（电机/加热/继电器）**；
3. **把状态转换画出来再写代码**：先把上面的状态转换图画清楚，代码自然就是清晰的 `switch (st)`，不会写成满屏嵌套 `if/else` 意大利面条。

---

## 3.4 动手实验：运行 Lab 01

查看并运行 [Lab 01 (`examples/lab01_bits_and_fsm/main.c`)](../examples/lab01_bits_and_fsm/main.c)，它完整演示了：
- 寄存器位操作掩码验证；
- 在 5 ms / 10 ms 抖动毛刺下如何不误触发，而在持续 25 ms 按下时精确触发一次；
- 正常到位流程（`IDLE -> RUNNING -> DONE`）与卡滞超时保护流程（`IDLE -> RUNNING -> FAULT`，并自动切断驱动输出）。
