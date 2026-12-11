# 第 1 章：嵌入式全景图、MCU 选型与开发环境搭建

> **给 `@HojoShizune` 的开篇建议**：嵌入式开发本质上是**“在资源受限（几 KB 到几百 KB 内存）的微控制器上，用 C 语言直接和物理世界的电压、时序打交道”**。别一上来就被“寄存器手册 1000 页”吓住——90% 的日常工作只用到那 20% 的核心套路。

---

## 1.1 一张图看懂嵌入式系统组成

```mermaid
flowchart LR
    PWR["电源管理 (5V / 3.3V LDO/DC-DC)"] --> MCU["核心 MCU (CPU + Flash + RAM)"]
    CLK["晶振与复位电路"] --> MCU
    MCU <-->|"GPIO / ADC / PWM"| IO["按键 / LED / 传感器 / 电机驱动"]
    MCU <-->|"UART / I2C / SPI"| BUS["串口屏 / Flash / 传感器 / Wi-Fi 模组"]
    DBG["调试器 (SWD / JTAG / UART)"] -.->|"烧录与单步调试"| MCU
```

新手必须建立的 3 个基本概念：
1. **Flash（ROM）**：掉电不丢失，存放**编译后的机器码**与常量表（`const`）。
2. **RAM（SRAM）**：掉电丢失，存放**全局变量、局部变量（栈 Stack）与缓冲区**；很多 8 位机只有 1–8 KB RAM，STM32 常见 20–256 KB RAM。
3. **外设（Peripheral）**：MCU 芯片内部自带的硬件小模块（定时器、UART、I2C、SPI、ADC 等），CPU 通过读写**固定内存地址的寄存器**控制它们。

---

## 1.2 三大主流入门芯片怎么选？

| 芯片家族 | 代表型号 | 典型资源 | 适用场景 | 推荐定位 |
| :--- | :--- | :--- | :--- | :--- |
| **增强型 8051** | STC8H 系列 | 8-bit · 24–35 MHz · 8 KB RAM | 成本极敏感的按键/数码管/电机/传感器控制板 | 理解底层寄存器与中断的极佳教材 |
| **ARM Cortex-M** | STM32F103 / F4xx / **H743IIT6** | 32-bit · 72–480 MHz · 20 KB–1 MB RAM | 工业控制、屏显、复杂协议、RTOS，**生态最全** | **主力入门与工程核心首选（手头板卡：STM32H743IIT6）** |
| **Wi-Fi / BLE SoC** | ESP32-C3 / C6 / S3 | RISC-V/Xtensa · 160–240 MHz · 内置无线 | 物联网、HTTP/MQTT、无线 OTA、AP 热点桥接 | 做联网功能或无线调试桥接首选 |

> **学习顺序推荐（结合你的 STM32H743IIT6 开发板）**：
> 1. 先在 **PC 上用纯 C11** 跑通本教程的 `Lab 01 ~ Lab 04`（先把位操作、非阻塞状态机、串口协议、硬件解耦和掉电安全这 5 个核心思维练熟）；
> 2. 下载配套 **STM32H743IIT6 开发板资料包**（详见 [第 9 章：STM32H743IIT6 专属上手与避坑手册](./09-stm32h743iit6-board-guide.md)），用 ST-Link / DAP-Link 点灯、调串口、把 4 个 Lab 移植上真机；
> 3. 再结合兴趣深入 FreeRTOS、彩屏 GUI 或 ESP32 无线联网。

---

## 1.3 推荐软件工具链清单

| 类别 | 推荐工具 | 作用 |
| :--- | :--- | :--- |
| **编辑器 / IDE** | VS Code（配 C/C++ 或 clangd 插件） | 统一编写 C/C++/Python，比传统老旧 IDE 体验好得多 |
| **PC 编译器** | MinGW-w64 (`gcc`) + `CMake` + `Ninja` | 在电脑上直接编译运行本教程 4 个 Lab 与 PC 仿真单元测试 |
| **STM32 工具链** | `arm-none-eabi-gcc` + STM32CubeMX + OpenOCD / ST-Link | 现代化跨平台编译与 SWD 硬件在线调试 |
| **串口助手** | SSCOM / MobaXterm / Python `pyserial` | 查看 MCU 打印日志、收发十六进制帧 |
| **版本管理** | Git + GitHub CLI (`gh`) | 代码回溯、分支隔离与团队协作（详见第 8 章） |
| **硬件必备两件套** | 万用表 + 24 MHz 8 通道 USB 逻辑分析仪（几十元） | 调硬件与协议时的“眼睛”，比盲猜代码省 10 倍时间 |

---

## 1.4 本章打卡任务

- [ ] 本机安装好 `git`、`cmake` 与 `gcc`，终端输入 `gcc --version` 与 `cmake --version` 均有正常输出；
- [ ] 运行 README 中的 `cmake -S examples -B build && cmake --build build && ctest --test-dir build --output-on-failure`，看到 **4/4 tests passed**。
