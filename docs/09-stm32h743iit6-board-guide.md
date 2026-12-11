# 第 9 章：STM32H743IIT6 专属开发板上手与 Cortex-M7 避坑手册

> **给 `@HojoShizune` 的专属硬件伴学章**：你手头这块 **STM32H743IIT6** 属于 ST 高性能旗舰系列（ARM Cortex-M7 内核，480 MHz 主频，2 MB Flash，1 MB SRAM，LQFP176 大封装），不仅能轻松吃透前面第 1~8 章全部基础实验，后续进阶 **FreeRTOS、彩屏 GUI（LVGL/TouchGFX）、高速 ADC/DSP、SD 卡、以太网与物联网** 全都可以一块板子搞定。

---

## 9.1 配套开发板官方资料包（百度网盘）

- **资料名称**：`【H743IIT6 IOT】【模组星球】STM32H743IIT6 开发板配套教程与资料`
- **百度网盘链接**：https://pan.baidu.com/s/1zEAHk2AYqk3hQPZjrAL9JQ?pwd=2x7i
- **提取码**：`2x7i`

> **下载建议**：资料包里通常包含原理图 PDF、引脚定义表、板载外设例程（LED / 按键 / 串口 / 屏幕 / 无线模组等）和上位机工具。**先下原理图 PDF 和基础例程**，对照着前 8 章一步步实战，不要一口气把几十个进阶例程全打开看花眼。

---

## 9.2 一分钟看懂 STM32H743IIT6 核心硬件家底

| 核心参数 | STM32H743IIT6 规格 | 对新手意味着什么 |
| :--- | :--- | :--- |
| **CPU 内核与主频** | ARM Cortex-M7 · **480 MHz**（带双精度 FPU） | 算力极强，跑滤波/FFT/彩屏刷新游刃有余 |
| **L1 缓存** | 16 KB I-Cache + 16 KB D-Cache | 速度起飞，但**配 DMA 时必须注意 Cache 一致性（见 9.4）** |
| **片上 Flash** | **2 MB**（双 Bank） | 放得下大型固件、字库与双分区 OTA |
| **片上 SRAM** | **1 MB（分域分布！）** | DTCM 128 KB + AXI SRAM 512 KB + SRAM1~4 + 备份 SRAM |
| **外设接口** | FMC / LTDC / QSPI / SDMMC / 以太网 / 双 USB / 3×16-bit ADC / 8×UART | 几乎涵盖工业与物联网全部主流接口 |

---

## 9.3 拿到板子的 7 天实战打卡路线

建议按“**先跑通最小闭环 → 再做外设 → 最后迁移本仓库 4 个 Lab 上真机**”的顺序推进：

| 天数 | 实战目标 | 关键动作 |
| :---: | :--- | :--- |
| **Day 1** | 开箱上电与 SWD 联机 | 用万用表先看供电无短路；装好 ST-Link / DAP-Link 驱动与 STM32CubeMX；跑通资料包第 1 个点灯例程 |
| **Day 2** | 串口打印与非阻塞闪烁 | 接通板载 USB 转串口（`115200-8-N-1`），把第 3 章的 **1ms Tick + 按键消抖状态机** 移植到真机（不用 `HAL_Delay`！） |
| **Day 3** | 串口中断 + RingBuffer 协议 | 把 **Lab 02** 的环形缓冲 + `0xAA 0x55` 帧解析跑在 H743 串口上，用电脑串口助手发 Hex 帧控灯/查状态 |
| **Day 4** | I2C / SPI 外设敲门砖 | 用 I2C 扫描总线读板载传感器/EEPROM，或用 SPI 读板载 QSPI/SPI Flash 的 JEDEC ID（`0x9F`） |
| **Day 5** | ADC + PWM 闭环实验 | 采集电位器或内部温度传感器电压，经滑动平均滤波后控制 LED PWM 亮度 |
| **Day 6** | Port 解耦上真机 | 参考 **Lab 03** 的 `demo_port.h`，写一份 `port_h743.c` 接入真机定时器和 LED，感受“业务代码零改动上板” |
| **Day 7** | 掉电安全参数保存 | 结合板载 Flash 或片内 Flash，把 **Lab 04** 的 A/B 双槽位 + CRC-32 配置读写跑通，拔电重启验证参数不丢 |

---

## 9.4 STM32H743 独有的 4 个“新手必踩巨坑”（提前避雷！）

STM32H7 比传统的 STM32F1/F4 架构更先进，但下面这 4 个坑几乎每个第一次玩 H7 的人都会踩——**提前背下来直接省掉 3 天通宵排障**：

### 坑 1：DTCM 内存（`0x20000000`）不能被普通 DMA1 / DMA2 访问！
- **现象**：在 STM32F1/F4 上随便定义个 `uint8_t dma_buf[256];` 都能走 DMA，但到了 **STM32H743** 上，如果链接脚本默认把全局变量放在 **DTCM（`0x20000000`）**，**DMA1 和 DMA2 根本访问不到 DTCM**，串口/ADC/SPI 的 DMA 搬运会直接返回全 `0` 或传输错误！
- **正确解法**：把需要走 DMA1/DMA2 的缓冲区显式放到 **AXI SRAM（`0x24000000`，D1 域）** 或 **SRAM1~3（`0x30000000`，D2 域）**，例如在 GCC 下配合链接脚本段属性：
  ```c
  /* 放到 D1/D2 域可被 DMA 访问的 SRAM，并 32 字节对齐方便后续 Cache 维护 */
  __attribute__((section(".RAM_D1"), aligned(32)))
  static uint8_t g_uart_dma_rx_buf[256];
  ```

### 坑 2：开启 D-Cache 后，DMA 收到的数据 CPU 却“看不见”！
- **现象**：逻辑分析仪明明看到串口/SPI 收到新数据了，但代码里读数组依然是旧值；或者 DMA 发出去的都是旧数据。
- **根因**：Cortex-M7 开启 **D-Cache** 后，CPU 读写的是 Cache 缓存，而 DMA 直接读写物理 SRAM，两者不会自动同步。
- **两种标准解法**：
  1. **最省心（推荐新手）**：用 Cortex-M7 的 **MPU（内存保护单元）** 把专门放 DMA 缓冲区的 SRAM 区域配置为 **Non-Cacheable**（CubeMX 里图形化几下就能配好）；
  2. **手动维护 Cache**（缓冲区必须 32 字节对齐）：
     - DMA 发送前：`SCB_CleanDCache_by_Addr((uint32_t *)tx_buf, size);`（把 Cache 刷进 SRAM）；
     - DMA 接收后：`SCB_InvalidateDCache_by_Addr((uint32_t *)rx_buf, size);`（作废旧 Cache，强制从 SRAM 读新数据）。

### 坑 3：CubeMX 错选电源模式（LDO vs SMPS）导致芯片“变砖连不上 SWD”！
- **现象**：烧完自己用 CubeMX 生成的第一个工程后，ST-Link 突然报 `No target connected`，再也烧不进程序了！
- **根因**：STM32H743 内部是 **LDO** 供电（部分 H745/H755 才带 SMPS）；如果 CubeMX 电源配置选错，或时钟配错导致内核掉电/跑飞，SWD 就会被锁死。
- **一键救砖法（牢记！芯片绝对没烧坏！）**：
  1. 把板子上的 **`BOOT0` 跳线帽/按键拉高到 `3.3V`**（进入系统 Bootloader，不运行你写错的用户代码）；
  2. 按一下 `RESET` 复位键；
  3. 用 **STM32CubeProgrammer** 连上 SWD 执行 **Full Chip Erase（全片擦除）**；
  4. 把 `BOOT0` 还原回 `GND`，板子满血复活！

### 坑 4：IO 口电压耐受与高速翻转摆率
- STM32H743 核心供电为 **3.3V**，连接外部 5V 模块（尤其是带 5V 上拉的串口/传感器）前，务必先查数据手册引脚定义中该脚是否标注 **`FT`（5V Tolerant）**；非 FT 引脚（尤其是模拟 ADC 引脚）接 5V 会直接烧毁 IO 保护二极管！
- 调 SPI / QSPI / SDMMC 高速总线时，若波形上升沿发圆、通信偶发错码，记得在 CubeMX 里把对应引脚的 **GPIO Output Speed** 调为 `High` 或 `Very High`。
