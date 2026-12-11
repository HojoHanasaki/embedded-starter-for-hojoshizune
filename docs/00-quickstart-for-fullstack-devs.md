# 00 · 全栈工程师 30 分钟嵌入式极速上手（For `@HojoShizune`）

> 你已经有成熟的前后端与工程化功底（异步模型、接口抽象、协议分帧、存储一致性、Git/CI 全都懂）。这一页不讲“什么是变量和 Git”，只做两件事：
> 1. **用 5 分钟把你熟悉的全栈心智模型直接映射到嵌入式与 STM32H743**；
> 2. **给你一条 30 分钟 PC 跑通 + 1 小时 H743 上板的最短启动路径**。

---

## 一、全栈 / 后端 ⇄ 嵌入式 思维对照表（12 组一秒秒懂）

| 你熟悉的全栈 / 后端概念 | 嵌入式 MCU 里的对应物 | 关键差异（别踩坑） |
| :--- | :--- | :--- |
| **Node.js / JS Event Loop（单线程非阻塞）** | **1ms 硬件 Timer Tick + `while(1)` Super-Loop 状态机** | 在主循环写 `HAL_Delay(500)` ≈ 在 Node 主线程写死循环阻塞全部请求 |
| **Raw TCP Socket 字节流（粘包 / 拆包）** | **UART 串口中断 + RingBuffer + 帧解析状态机** | 串口没有任何消息边界，必须自己做帧头 + 长度 + CRC（见 Lab 02） |
| **TypeScript / Go Interface + 依赖注入（DI）** | **C 函数指针结构体（Port Vtable）** | 业务层只依赖 `demo_port.h`，实现 0 硬件依赖 PC 单测（见 Lab 03） |
| **数据库 WAL / 原子提交（防崩溃丢数据）** | **NOR Flash A/B 双扇区 + 先写数据后写魔数头 + CRC32** | Flash 只能 `1→0`，改写必须先整扇区擦成 `0xFF`，严禁原地覆写（见 Lab 04） |
| **无 GC 内存管理（警惕 OOM）** | **静态数组 + 固定对象池（慎用/禁用 `malloc`）** | 裸机没有虚拟内存和 GC，碎片和 2 KB 栈溢出会直接触发 HardFault |
| **CPU 内存可见性 / 并发锁** | **`volatile` + 中断开关 + 单生产/单消费无锁队列** | 编译器 `-O2` 会把主循环里没改动的变量缓存进寄存器，共享给 ISR 的变量必须加 `volatile` |
| **Redis/CDN 缓存脏读（缓存与 DB 不一致）** | **STM32H743 Cortex-M7 D-Cache 与 DMA 内存不一致** | DMA 直接改物理 SRAM，CPU 却在读 D-Cache 旧副本 → 需配 MPU Non-Cacheable 或手动 Clean/Invalidate |
| **服务隔离 / 不可直连内网段** | **STM32H743 DTCM (`0x20000000`) 不可被 DMA1/2 访问** | H7 默认变量在 DTCM，DMA 缓冲区必须显式放到 AXI SRAM（`.RAM_D1`） |
| **REST / RPC 接口调试** | **I2C / SPI 寄存器读写** | 调任何新传感器/Flash 第一步都是读 `WHO_AM_I` / `JEDEC ID`，相当于调 `/healthz` |
| **Chrome DevTools / Wireshark** | **SWD 单步调试 + 串口日志 + 逻辑分析仪（硬件抓包）** | 通信不通别靠猜，接上 50 元 USB 逻辑分析仪抓 1 秒波形立见分晓 |
| **Jest / Pytest + GitHub Actions CI** | **PC Host 仿真器 + CTest + GitHub Actions** | 90% 状态机与协议逻辑先在 PC 跑毫秒级单测，再烧板子验硬件 |
| **生产环境断路器 / 超时熔断** | **硬件看门狗（IWDG）+ 状态机硬超时 + Fail-Safe** | 外设卡死或超时第一时间切断电机/加热/继电器，防止烧毁硬件 |

---

## 二、全栈转嵌入式最容易被“老习惯反杀”的 6 个坑

1. **顺手在函数里开大局部数组**（如 `uint8_t buf[4096];`）
   - 后端线程栈动辄 8 MB，但单片机默认栈常只有 `1 KB ~ 4 KB` → **大于 128 B 的缓冲区一律加 `static` 放静态区**。
2. **顺手在中断回调（ISR）里打 `printf` 或做耗时解析**
   - 中断里只做极快的事（置标志位或 `rb_push()` 塞 1 字节），重活全丢回主循环。
3. **忘记用 `<stdint.h>` 定宽类型，或直接把 `struct` 强转发串口**
   - 用 `uint8_t`/`int32_t` + 显式按字节打包（`put_be16`/`get_be16`），杜绝结构体对齐空洞和大小端坑。
4. **习惯热插拔 / 焊完直接通电试一下**
   - 软件报错最多崩进程，硬件短路直接冒烟。**任何新板/改线后上电前先拿万用表量电源对地无短路**。
5. **拿到 STM32H743 直接照抄网上 STM32F1/F4 的 DMA 代码**
   - H743 是 Cortex-M7，**必看第 9 章 9.4 节**：DTCM 不能走 DMA1/2、D-Cache 一致性、LDO/SMPS 切勿选错（错选可用 `BOOT0=1` 救回）。
6. **没有看物理层就直接狂改软件代码**
   - 串口乱码先查共地/波特率/TX-RX 交叉；I2C 不回 ACK 先看有没有上拉电阻和 7-bit/8-bit 地址。

---

## 三、极速启动清单（按这个顺序最快见效）

### Step 1：10 分钟零硬件热身（PC 上跑通嵌入式核心套路）
```powershell
git clone https://github.com/HojoHanasaki/embedded-starter-for-hojoshizune.git
cd embedded-starter-for-hojoshizune
cmake -S examples -B build
cmake --build build
ctest --test-dir build --output-on-failure --verbose
```
跑通后快速扫一遍这 4 份代码（加起来不到 600 行，都是你一眼就能看懂的工程模式）：
- [Lab 01：位操作 + 非阻塞消抖 + 超时状态机](../examples/lab01_bits_and_fsm/main.c)
- [Lab 02：无锁 RingBuffer + UART 抗粘包/断包 CRC16 解析](../examples/lab02_ringbuf_uart_frame/main.c)
- [Lab 03：Port 虚函数表解耦 + PC Host 仿真桩](../examples/lab03_port_vtable_host_sim/)
- [Lab 04：A/B 双扇区掉电安全 Flash 存储](../examples/lab04_power_safe_storage/main.c)

### Step 2：下载你的 STM32H743IIT6 开发板资料包
- **资料包**：`【H743IIT6 IOT】【模组星球】STM32H743IIT6 开发板资料`
- **百度网盘**：https://pan.baidu.com/s/1zEAHk2AYqk3hQPZjrAL9JQ?pwd=2x7i （提取码：`2x7i`）

### Step 3：1 小时真机最小闭环（接板子 → 点灯 → 串口通）
1. **工具链推荐（贴合全栈习惯）**：装 **STM32CubeMX**（图形化生成初始化与 CMake 工程）+ **STM32CubeCLT / `arm-none-eabi-gcc`** + **VS Code**（不用忍受老旧 Keil 界面），配合 **STM32CubeProgrammer** 烧录/救砖；
2. 先读一遍 [第 9 章：STM32H743IIT6 专属上手与 Cortex-M7 避坑手册](./09-stm32h743iit6-board-guide.md)（重点扫完 9.4 节四大坑，5 分钟）；
3. 打开资料包原理图 PDF 找到板载 LED 与串口引脚 → 烧录第一个点灯+串口 `Hello` 工程 → 把 Lab 01~04 逐个搬上真机！
