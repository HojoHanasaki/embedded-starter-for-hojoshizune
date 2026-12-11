# 嵌入式开发极速上手指南（For `@HojoShizune`）

> **献给全栈工程师 [`@HojoShizune`](https://github.com/HojoShizune) 的嵌入式快速启动手册。**
>
> 既然你已经有扎实的前后端开发、异步模型、接口抽象与 Git/CI 工程经验，本教程**直接跳过基础编程与 Git 常识**，用你熟悉的 Web/后端思维快速映射到嵌入式 MCU 与 **STM32H743IIT6（Cortex-M7）** 真机开发，并配齐 **4 套零硬件可在 PC 上直接编译运行的 C11 实战 Lab**。

> **开源与脱敏声明**：本仓库为 **Public（公开）** 教学仓库，全部文档与示例代码均为面向教学原创重写并严格脱敏（所有示例项目名、设备名、IP 均为虚构/RFC 保留地址），已接入 GitHub Actions 自动编译测试与防泄露守门。

---

## 一、最快启动（TL;DR：15 分钟直接上手）

1. **先读这一篇（5 分钟打通任督二脉）**：👉 [**00 · 全栈工程师 30 分钟嵌入式极速上手**](./docs/00-quickstart-for-fullstack-devs.md)（含 **12 组 Web/后端 ⇄ 嵌入式思维对照表** + **6 个最容易反杀全栈老习惯的坑**）
2. **PC 上 30 秒跑通 4 个核心嵌入式 Lab（无需先接板子）**：
   ```powershell
   git clone https://github.com/HojoHanasaki/embedded-starter-for-hojoshizune.git
   cd embedded-starter-for-hojoshizune
   cmake -S examples -B build
   cmake --build build
   ctest --test-dir build --output-on-failure --verbose
   ```
3. **拿到手头的 STM32H743IIT6 开发板直接开干**：
   - **开发板官方资料包（百度网盘）**：`【H743IIT6 IOT】【模组星球】STM32H743IIT6 开发板资料`
   - **下载链接**：https://pan.baidu.com/s/1zEAHk2AYqk3hQPZjrAL9JQ?pwd=2x7i （提取码：**`2x7i`**）
   - **上板前必扫 5 分钟**：👉 [**第 9 章：STM32H743IIT6 专属上手与 Cortex-M7 避坑手册**](./docs/09-stm32h743iit6-board-guide.md)（DTCM/DMA、D-Cache 一致性、LDO/SMPS 错选 `BOOT0` 救砖法）

---

## 二、全栈视角按需阅读地图（不必从头逐字啃）

| 优先级 | 章节 | 全栈背景阅读建议 | 核心增量知识点 | 配套代码 |
| :---: | :--- | :--- | :--- | :--- |
| **★ 必读** | [00 · 全栈 30 分钟嵌入式速通](./docs/00-quickstart-for-fullstack-devs.md) | **第一站（5 分钟）** | 12 组全栈⇄嵌入式映射 + 6 个习惯反杀坑 + 最短启动路径 | Lab 01~04 |
| **★ 必读** | [第 9 章：STM32H743IIT6 开发板与 M7 避坑](./docs/09-stm32h743iit6-board-guide.md) | **上板前必读** | 7 天真机打卡路线、H7 DTCM/DMA 域、D-Cache、BOOT0 救砖 | 网盘资料包 |
| **★ 精读** | [第 2 章：嵌入式 C 语言必懂铁律](./docs/02-c-for-embedded.md) | **重点补 C 底层差异** | `stdint.h`、位操作、`volatile`、无符号防回绕、字节序、栈溢出 | [Lab 01](./examples/lab01_bits_and_fsm/main.c) |
| **★ 精读** | [第 3 章：告别 delay()！非阻塞状态机](./docs/03-gpio-timer-nonblocking-fsm.md) | **类比 JS Event Loop** | 1ms Tick、按键消抖、FSM + 硬超时 + Fail-Safe | [Lab 01](./examples/lab01_bits_and_fsm/main.c) |
| **★ 精读** | [第 4 章：串口、环形缓冲与帧协议](./docs/04-uart-ringbuf-protocol.md) | **类比 Raw TCP 拆包** | ISR/主循环解耦、无锁 RingBuffer、粘包/断包自同步 + CRC16 | [Lab 02](./examples/lab02_ringbuf_uart_frame/main.c) |
| **★ 精读** | [第 5 章：I2C / SPI / ADC+DMA / PWM](./docs/05-buses-i2c-spi-adc-pwm.md) | **调外设前速查** | 上拉电阻、I2C 9 脉冲解锁、SPI Mode/ID、DMA 滤波、PWM 算式 | 原理图对照 |
| **● 速览** | [第 6 章：Port 解耦、PC 仿真与掉电安全](./docs/06-architecture-hal-and-host-sim.md) | **类比 DI 与 WAL（很快看懂）** | C 函数指针表（Vtable）解耦硬件、Flash A/B 槽位原子提交 | [Lab 03](./examples/lab03_port_vtable_host_sim/) · [Lab 04](./examples/lab04_power_safe_storage/main.c) |
| **★ 速查** | [第 7 章：硬件原理图、极性与 PCB 防坑](./docs/07-hardware-pcb-dfm-basics.md) | **动烙铁/通电前必看** | 电源树、钽/电解/二极管极性口诀、上电保命五步、PCB 防连锡 | 实操核查表 |
| **● 速览** | [第 8 章：物理层排障心法与 Git 协作](./docs/08-debugging-and-git-workflow.md) | **重点看 8.1 硬件排障** | 先测物理层再查代码、二分隔离法、`debug` 真机分支约定 | [CONTRIBUTING.md](./CONTRIBUTING.md) |
| **○ 选读** | [第 1 章：嵌入式全景图与工具链清单](./docs/01-roadmap-and-environment.md) | **配环境时翻一下** | 8051 / STM32H743 / ESP32 定位与软件工具清单 | — |

---

## 三、4 套 PC 端 C11 实战 Lab 速览

每个 Lab 均开启 `-Wall -Wextra -Werror -Wpedantic` 严格编译，零外部依赖：

| Lab | 对应工程痛点 | 你可以怎么玩 |
| :--- | :--- | :--- |
| **`lab01_bits_and_fsm`** | 寄存器位操作、机械按键毛刺、电机卡滞超时 | 试着把毛刺拉长到 25ms 或缩短超时阈值看保护触发 |
| **`lab02_ringbuf_uart_frame`** | UART 丢字节、粘包/断包、伪帧头 `AA AA 55`、1 bit 噪声 | 试着改坏任意载荷字节，观察 CRC16 拦截后下一帧自动重同步 |
| **`lab03_port_vtable_host_sim`** | 业务与芯片强耦合无法单测、继电器临界抖动 | 观察 `demo_app.c` 如何零 HAL 依赖跑完 65°C 过温与迟滞回归 |
| **`lab04_power_safe_storage`** | 写 Flash 中途断电变砖 | 试着把 `s_power_cut_after_writes` 改成不同字节位置，验证 A/B 槽无损回退 |

---

## 四、仓库结构

```text
embedded-starter-for-hojoshizune/
├── README.md                              # 全栈极速启动面板、网盘资料入口与阅读地图
├── CONTRIBUTING.md                        # 标准 Git 分支（main/dev/debug）与脱敏规范
├── LICENSE                                # MIT 开源协议
├── docs/                                  # 00 全栈速通 + 第 1~9 章教程（含 STM32H743IIT6 指南）
├── examples/                              # 4 套原创脱敏、PC 可直接编译运行的 C11 Lab
└── .github/workflows/ci.yml               # 自动 C11 编译测试 + 公开库脱敏防泄露守门
```
