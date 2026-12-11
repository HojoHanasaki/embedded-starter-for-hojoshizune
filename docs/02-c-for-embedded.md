# 第 2 章：嵌入式 C 语言必懂铁律

> 大学学的 C 语言偏重语法题，但嵌入式 C 语言关注的是**精确字节宽度、位操作、编译器优化陷阱和有限内存**。把这 6 条铁律吃透，能避开 80% 的低级 Bug。

---

## 2.1 永远使用 `<stdint.h>` 定宽类型

不同芯片上 `int` 可能是 16 位（8051/MSP430）也可能是 32 位（ARM Cortex-M）。写协议、驱动、状态机时**禁止直接用裸 `int` / `long` 表示硬件字段**，统一使用：

```c
#include <stdint.h>
#include <stdbool.h>

uint8_t  status_reg;   /* 精确 1 字节无符号 (0 ~ 255) */
int16_t  temp_x10;     /* 精确 2 字节有符号 (例: 253 表示 25.3°C，避免浮点!) */
uint32_t tick_ms;      /* 精确 4 字节无符号 (1ms 计数可连续跑 49.7 天) */
```

> **工程小技巧（定点数替代浮点）**：没有 FPU 的单片机尽量避免 `float`/`double` 运算（慢且占几 KB Flash），用 `int32_t` 存毫伏（`3300 mV`）或 `0.1°C`（`253`）既精确又快。

---

## 2.2 寄存器位操作四件套（必背）

硬件外设的开关、模式、标志位都挤在一个 8/32 位寄存器的各个 bit 里，修改某一位时**绝不能直接赋值把别人清零**：

```c
#define BIT(n)              (1U << (n))

/* 1. 置 1（打开某一位，其余位不变） */
reg |= BIT(3);

/* 2. 清 0（关闭某一位，其余位不变） */
reg &= ~BIT(3);

/* 3. 翻转（常用于 LED 闪烁） */
reg ^= BIT(3);

/* 4. 判断某一位是否为 1 */
if ((reg & BIT(3)) != 0U) {
    /* bit 3 为高电平 */
}

/* 5. 安全修改多位字段（先清掩码，再或入新值） */
reg = (reg & ~(0x07U << 4)) | ((mode & 0x07U) << 4);
```

> 配套动手练习：直接看 [Lab 01 (`examples/lab01_bits_and_fsm/main.c`)](../examples/lab01_bits_and_fsm/main.c)。

---

## 2.3 `volatile` 关键字：防止编译器“自作聪明”

当一个变量可能被**硬件外设**或**中断服务函数（ISR）**修改，而不是由当前主循环代码修改时，**必须加 `volatile`**！

```c
/* 错误写法：开 -O2 优化后，编译器认为主循环里没人改 g_rx_ready，可能直接优化成死循环！ */
static bool g_rx_ready = false;

/* 正确写法：强制每次都从真实内存读取 */
static volatile bool g_rx_ready = false;
```

**三个必须加 `volatile` 的地方**：
1. 内存映射的硬件外设寄存器指针；
2. 中断服务函数（ISR）与主循环共享的标志变量；
3. RTOS 多任务共享且未加锁轮询的状态标志。

---

## 2.4 无符号减法解决 `tick_ms` 49 天溢出回绕

初学者常写 `if (now >= start + timeout)`，当 `uint32_t` 的毫秒计数在 49.7 天发生 `0xFFFFFFFF -> 0x00000000` 回绕时，这个判断会立刻失效甚至永久卡死！

**永远使用无符号差值写法**（只要 `timeout < 24.8 天`，回绕瞬间数学上依然 100% 精确）：

```c
static inline bool time_elapsed(uint32_t now_ms, uint32_t start_ms, uint32_t timeout_ms)
{
    return (uint32_t)(now_ms - start_ms) >= timeout_ms;
}
```

---

## 2.5 字节序与协议打包：不要直接把 `struct` 强转发串口

初学者容易直接 `uart_send((uint8_t *)&my_struct, sizeof(my_struct))`，但这有两大隐患：
1. **结构体对齐填充（Padding）**：编译器可能在 `uint8_t` 和 `uint32_t` 之间偷偷插 3 字节空洞；
2. **大小端差异（Endianness）**：ARM/x86 是小端（低字节在前），Modbus 等工业协议是大端（高字节在前）。

**工程标准做法——显式按字节打包/解包**（零对齐风险、跨平台 100% 一致）：

```c
static inline void put_be16(uint8_t *dst, uint16_t val)
{
    dst[0] = (uint8_t)(val >> 8);
    dst[1] = (uint8_t)(val & 0xFFU);
}

static inline uint16_t get_be16(const uint8_t *src)
{
    return (uint16_t)(((uint16_t)src[0] << 8) | src[1]);
}
```

---

## 2.6 栈空间珍贵：大数组别放函数内部

在单片机上，默认栈（Stack）通常只有 `1 KB ~ 4 KB`。函数内写 `uint8_t buf[4096];` 会瞬间**栈溢出**，把相邻全局变量踩花导致莫名其妙 HardFault 死机。

- 大于 128 字节的缓冲区一律声明为 `static`（放到静态区，编译期就能从 `.map` 文件看到精确 RAM 占用）；
- 嵌入式产品固件中**慎用甚至禁用 `malloc` / `free`**（长期运行容易产生内存碎片，宁可用固定大小的静态对象池）。
