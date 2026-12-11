# Git 协作与学习笔记提交规范

本公开教学仓库同样遵循标准三常驻分支模型（适用于 `@hanasaki-rin` 与 `@HojoShizune` 共同维护教程或提交练习题）：

## 一、分支约定
- **`main`**：稳定发布分支（仅通过 PR 合入，CI 必须全绿）。
- **`dev`**：日常教程修订与新增实验主干。
- **`debug`**：实验性调试/草稿验证分支（不直接合入 `main`）。
- 短期分支：`docs/<topic>`、`feat/<lab>`、`fix/<issue>`（PR 合入后自动清理）。

## 二、提交格式（Conventional Commits）
`<type>(<scope>): <简明描述>`

常用类型：`docs` / `feat` / `fix` / `test` / `refactor` / `ci` / `chore` / `debug`

## 三、公开库安全底线（严禁触碰）
本仓库为 **Public（公开）** 仓库，提交前务必确认：
1. 不包含任何真实公司/客户/产线名称、真实项目型号、BOM 内部料号或私有工程代码；
2. 不包含任何真实 Wi-Fi SSID/密码、内网服务器 IP、Token、私钥或个人信息；
3. 所有示例均使用虚构模块名与 RFC 保留示例地址（如 `192.0.2.10`、`example.invalid`）。
