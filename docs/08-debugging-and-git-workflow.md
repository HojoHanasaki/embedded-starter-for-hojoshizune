# 第 8 章：系统化排障心法与标准 Git 协作流

> 写代码只占嵌入式开发的 40%，另外 60% 都在**排查 Bug、定位软硬件边界与管理版本**。
>
> **给全栈出身的 `@HojoShizune` 提示**：8.2 节的常规 Git 操作你早已滚瓜烂熟，**重点看 8.1 节的硬件物理层优先排障思路**，以及团队里 **`debug` 真机分支与 `main`/`dev` 隔离**的约定即可。

---

## 8.1 四阶段系统化排障（拒绝盲猜补丁）

遇到任何“屏幕不亮、串口乱码、程序跑飞、偶尔死机”，**禁止一上来就凭感觉乱加 `delay_ms()` 或改代码碰运气**，严格按 4 步走：

1. **Phase 1：先查物理层与现场证据（根因取证）**
   - 电源电压稳不稳？用万用表/示波器看上电瞬间有没有跌落？
   - 晶振起振了吗？复位脚 `NRST` 电平对不对？
   - 通信线接逻辑分析仪抓真实波形：数据到底发出去了没有？波特率准不准？从机有没有回 ACK？
2. **Phase 2：最小复现与二分隔离**
   - 串口不通？先短接自己的 `TX` 和 `RX` 做**自发自收环回测试**，立刻区分是自己配置错还是对面模块坏；
   - 屏幕花屏？先打控制器内置的纯色/彩条测试图（Color Bar），立刻区分是面板时序错还是显存/数据错；
   - 复杂功能偶发死机？逐个注释子模块做二分法，3 步锁定最小故障域。
3. **Phase 3：单变量假设验证**
   - **每次只改一个变量**并记录现象；同时改三处即使碰巧好了，也不知道真正根因，下次还会炸。
4. **Phase 4：三败即停 + 固化防呆**
   - 同一思路连续尝试 **3 次仍未解决**，立刻停手重新审视底层假设（比如是不是时钟树算错、内存越界、或者根本烧错了固件文件）；
   - 修好后把关键复现条件写成 PC 仿真单元测试或记入踩坑笔记，确保同类 Bug 永不复发。

---

## 8.2 程序员标准 Git 协作流（`main` / `dev` / `debug`）

嵌入式项目一旦进入联调期，最怕出现 `代码_最终版_改2_真最终版.zip`。用好标准 Git 分支模型，随时可回滚、可对比、可多人协作：

```mermaid
gitGraph
    commit id: "v1.0.0 基线"
    branch dev
    checkout dev
    branch feat/uart-crc
    checkout feat/uart-crc
    commit id: "feat(uart): add CRC16 parser"
    checkout dev
    merge feat/uart-crc id: "PR #1 合入 dev"
    branch debug
    checkout debug
    commit id: "debug(uart): dump raw hex"
    checkout dev
    commit id: "fix(uart): fix timeout reset"
    checkout main
    merge dev id: "PR #2 封板" tag: "v1.1.0"
```

### 日常 4 条黄金守则
1. **`main` 分支永远可编译、可交付**：绝不直接在 `main` 上边改边推；
2. **`dev` 是日常集成主干**：新功能从 `dev` 切 `feat/<名字>`，修 Bug 切 `fix/<名字>`，测通后提 Pull Request 合回 `dev`；
3. **真机调试用 `debug` 分支**：需要到处插 `printf`、屏蔽外设、临时改参数排查硬件时，切到 `debug` 分支随便折腾，**绝不把脏日志混回 `main`**；
4. **写清晰的 Commit 信息（Conventional Commits）**：
   - `feat(adc): add 4-channel DMA moving average filter`
   - `fix(flash): write magic header after payload CRC check`
   - `debug(spi): print JEDEC ID raw bytes on boot`
   - `docs(readme): add wiring diagram for USB-TTL`

---

## 8.3 写在最后：给 `@HojoShizune` 的下一步成长路径

当你把本教程的 **8 章文档 + 4 个 C11 实验** 都亲手跑通并改写过一遍后，你就已经具备了独立接手真实嵌入式项目的底层功底。下一步推荐按兴趣任选一条深入：
- **进阶路线 A（工业控制 / 屏显方向）**：深入 STM32 HAL/LL + DMA + FreeRTOS 多任务 + TFT 屏幕/触摸驱动；
- **进阶路线 B（物联网 / 全栈方向）**：深入 ESP32（ESP-IDF）+ Wi-Fi/BLE/HTTP/MQTT + 无线 OTA + Python 上位机测试工具；
- **进阶路线 C（软硬兼修全能方向）**：学画 2 层/4 层 PCB（嘉立创EDA / Altium Designer），自己打样、焊板、调通自己写的固件——那种第一次让自制板子跑起来的成就感无与伦比！

祝学习顺利，有问题随时提 Issue 或开分支一起讨论！
