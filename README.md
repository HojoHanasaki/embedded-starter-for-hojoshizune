# 嵌入式开发实战入门教程（For @HojoShizune）

> **献给 [`@HojoShizune`](https://github.com/HojoShizune) 的一份不绕弯路、面向真实工程的嵌入式入门指南。**
>
> 市面上很多嵌入式入门资料停留在“点个 LED + `delay_ms(500)`”，一到真实项目就被串口粘包、按键卡死、断电数据损坏、硬件焊反和调试无从下手劝退。本教程把工程一线最核心的 **8 块底层能力** 拆解为循序渐进的文档与 **4 个无需开发板就能在 PC 上直接编译运行的 C11 实战实验（Lab）**，帮你从第一天就建立起扎实的嵌入式工程思维。

> **开源与脱敏声明**：本仓库为 **公开（Public）** 教学仓库，全部文档与示例代码均为面向教学**完全原创重写并严格脱敏**（所有项目名、硬件板名、IP 地址、Wi-Fi 配置、设备型号均为虚构/RFC 保留教学示例，不含任何真实企业、客户、产线或私有工程信息），且已接入 GitHub Actions 自动化编译测试与敏感信息防泄露守门。

---

## 一、专属硬件资料包（STM32H743IIT6 开发板）

已为 `@HojoShizune` 准备好一块高性能 **STM32H743IIT6**（ARM Cortex-M7 · 480 MHz · 2 MB Flash · 1 MB RAM）开发板作为实战真机，配套官方资料与板级教程见下方网盘，**强烈建议搭配 [第 9 章：STM32H743IIT6 上手与 Cortex-M7 避坑手册](./docs/09-stm32h743iit6-board-guide.md) 一起使用**：

- **资料包**：`【H743IIT6 IOT】【模组星球】STM32H743IIT6 开发板资料`
- **百度网盘链接**：https://pan.baidu.com/s/1zEAHk2AYqk3hQPZjrAL9JQ?pwd=2x7i
- **提取码**：`2x7i`

---

## 二、学习路线图（建议按顺序推进与打卡）

| 阶段 | 教程章节 | 核心掌握目标 | 配套实战实验 |
| :---: | :--- | :--- | :--- |
| **Stage 1** | [第 1 章：嵌入式全景图与环境搭建](./docs/01-roadmap-and-environment.md) | 分清 8051 / STM32 / ESP32 定位；配好 GCC / CMake / VS Code / Git | 环境跑通 `cmake` |
| **Stage 2** | [第 2 章：嵌入式 C 语言必懂铁律](./docs/02-c-for-embedded.md) | `stdint.h`、位操作、字节序、`volatile`、结构体内存与栈溢出防坑 | [Lab 01](./examples/lab01_bits_and_fsm/main.c) |
| **Stage 3** | [第 3 章：告别 delay()！节拍与非阻塞状态机](./docs/03-gpio-timer-nonblocking-fsm.md) | 定时器 1ms Tick、按键硬件/软件消抖、分层有限状态机（FSM）+ 超时兜底 | [Lab 01](./examples/lab01_bits_and_fsm/main.c) |
| **Stage 4** | [第 4 章：串口通信、环形缓冲与帧协议](./docs/04-uart-ringbuf-protocol.md) | 中断+主循环解耦、RingBuffer、抗粘包/断包协议状态机与 CRC 校验 | [Lab 02](./examples/lab02_ringbuf_uart_frame/main.c) |
| **Stage 5** | [第 5 章：I2C / SPI / ADC+DMA / PWM 速通](./docs/05-buses-i2c-spi-adc-pwm.md) | 四大外设工作机制、上拉电阻/CPOL-CPHA 模式与常见调不通根因 | 原理图对照练习 |
| **Stage 6** | [第 6 章：工程架构 — Port 解耦、PC 仿真与掉电安全](./docs/06-architecture-hal-and-host-sim.md) | 硬件抽象虚函数表（Port Vtable）、PC 无硬件单测、Flash 先数据后魔数头 | [Lab 03](./examples/lab03_port_vtable_host_sim/) · [Lab 04](./examples/lab04_power_safe_storage/main.c) |
| **Stage 7** | [第 7 章：嵌入式工程师必懂的硬件与 PCB 防坑](./docs/07-hardware-pcb-dfm-basics.md) | 看懂原理图、去耦电容与极性铁律、上电前测阻、避免炸板与连锡 | 焊接/上电核查表 |
| **Stage 8** | [第 8 章：系统化排障心法与 Git 协作规范](./docs/08-debugging-and-git-workflow.md) | 先测物理层再查协议栈、二分定位法、`main` / `dev` / `debug` 标准分支流 | [CONTRIBUTING.md](./CONTRIBUTING.md) |
| **Stage 9** | [第 9 章：STM32H743IIT6 专属开发板上手与避坑](./docs/09-stm32h743iit6-board-guide.md) | 7 天上板打卡路线、H7 DTCM/DMA 域与 D-Cache 一致性、BOOT0 救砖法 | 真机实战 + 网盘资料包 |

---

## 三、零硬件快速上手：在 PC 上跑通全部 4 个 C11 实验

不需要先买开发板！只要电脑装有 `gcc`（MinGW / MSYS2 / Linux / macOS）和 `cmake`，克隆后 30 秒就能把全部嵌入式核心模式跑一遍：

```powershell
# 1. 克隆本教程仓库
git clone https://github.com/hanasaki-rin/embedded-starter-for-hojoshizune.git
cd embedded-starter-for-hojoshizune

# 2. 编译全部 4 个 C11 嵌入式实战 Lab（开启 -Wall -Wextra -Werror 严格编译）
cmake -S examples -B build
cmake --build build

# 3. 一键运行全部单元测试与仿真验证
ctest --test-dir build --output-on-failure
```

也可以单独运行某个实验看详细输出，例如：
- `lab01_bits_and_fsm`：模拟寄存器位操作、抖动毛刺过滤与非阻塞电机/LED 状态机超时保护
- `lab02_ringbuf_uart_frame`：模拟串口中断逐字节注入、随机粘包/断包/噪声干扰下的帧解析与 CRC16 校验
- `lab03_port_vtable_host_sim`：展示**硬件与业务零耦合**架构——同一套 `demo_app.c` 业务状态机无需改一行即可在 PC 上完成完整回归测试
- `lab04_power_safe_storage`：模拟 SPI Flash 擦除/写入，并**故意在写入一半时模拟断电**，验证“先写数据校验、最后写魔数头”如何防止设备变砖

---

## 四、给 `@HojoShizune` 的学习建议

1. **先跑代码，再改代码**：每个 Lab 跑通后，试着故意改坏一个条件（比如把 CRC 改错 1 位、把按键毛刺拉长、把断电点挪动），亲眼看保护机制怎么触发。
2. **用 `debug` 分支随便折腾**：本项目同样配置了 `main` / `dev` / `debug` 标准分支，学习笔记和魔改实验大胆建分支提交，练熟标准 Git 习惯。
3. **坚持“证据先于猜测”**：板子不亮或通信不通时，先拿万用表量电压、逻辑分析仪看波形，别靠盲改 `delay` 碰运气。

---

## 五、仓库结构

```text
embedded-starter-for-hojoshizune/
├── README.md                              # 硬件资料入口、学习路线图与快速启动指南
├── CONTRIBUTING.md                        # 标准 Git 分支与提交规范
├── LICENSE                                # MIT 开源协议
├── docs/                                  # 第 1~9 章系统化实战教程（含 STM32H743IIT6 专属指南）
├── examples/                              # 4 套原创脱敏、PC 可直接编译运行的 C11 Lab
└── .github/workflows/ci.yml               # 自动 C11 编译测试 + 公开库脱敏防泄露守门
```
