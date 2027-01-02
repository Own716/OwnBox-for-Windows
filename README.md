<div align="center">
  <p><img src="docs/assets/readme/hero.svg" alt="OwnBox — Windows Network Tools" width="100%" /></p>
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/readme/mark-dark.svg" />
    <img src="docs/assets/readme/mark-light.svg" width="54" height="54" alt="OwnBox" />
  </picture>
  <h1>OwnBox for Windows</h1>
  <p><strong>基于官方最新 <code>sing-box</code> 内核打造的纯正 Windows 桌面代理客户端</strong><br />
    <sub>100% 纯官方 <strong>SagerNet/sing-box v1.15.0-beta.8</strong> · 彻底移除 Xray-core 与第三方魔改内核 · 更轻量、更纯净、更原生</sub>
  </p>
  <p>
    <img alt="Core" src="https://img.shields.io/badge/sing--box-v1.15.0--beta.8-2563EB?style=flat&amp;labelColor=233652&amp;color=2365C7">
    <img alt="Pure Core" src="https://img.shields.io/badge/Xray--core-removed-16A34A?style=flat&amp;labelColor=233652&amp;color=087D83">
    <img alt="Platform" src="https://img.shields.io/badge/Windows-x64%20%7C%20ARM64%20%7C%20x86%20%7C%20Legacy-0F172A?style=flat&amp;labelColor=233652&amp;color=3A588B">
    <img alt="License" src="https://img.shields.io/badge/License-GPL--3.0-64748B?style=flat&amp;labelColor=233652&amp;color=54677E">
  </p>
  <p>
    <a href="https://github.com/Own716/OwnBox-for-Windows/releases/tag/v1.0.6"><strong><img src="docs/assets/readme/download.svg" alt="" width="17" height="17" align="absmiddle" /> 下载 v1.0.6 预览版</strong></a> ·
    <a href="https://github.com/Own716/OwnBox-for-Windows/releases">全部版本</a> ·
    <a href="docs/ui/dark.png">深色模式</a> ·
    <a href="docs/ui/subscriptions.png">订阅管理</a> ·
    <a href="docs/verification.md">构建与测试</a> ·
    <a href="CHANGELOG.md">更新记录</a>
  </p>
</div>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/ui/dark.png">
  <img alt="OwnBox 连接概览，按分组查看节点、出口 IP、速度与延迟" src="docs/ui/home.png" width="100%">
</picture>

## <img src="docs/assets/readme/highlights.svg" width="36" height="28" align="absmiddle" alt="" />核心亮点

- **100% 纯正官方 `sing-box` 最新内核**<br />
  紧跟官方 [SagerNet/sing-box](https://github.com/SagerNet/sing-box)（当前 **`v1.15.0-beta.8`**），彻底移除 `Xray-core`、Xray 侧车及不兼容的第三方魔改协议。核心体积大幅瘦身，配置与官方 Schema 完全对齐，支持 `VLESS (REALITY / TLS / Vision)`、`VMess`、`Trojan`、`Shadowsocks`、`Hysteria2`、`TUIC`、`WireGuard`、`AnyTLS`、`SSH`、`SOCKS/HTTP` 等官方原生协议以及 `.srs` 二进制规则集。
- **纯净无冗余的 Windows 桌面交互**<br />
  全面清理所有 Xray 与无效开关，保留直观的「连接概览」「订阅管理」「路由策略」「运行监控」。提供统一「快速导入」弹窗（自动识别订阅链接、分享链接、Base64、Clash YAML 与 sing-box JSON），概览页内置实时搜索与一键测延迟。
- **通用安装程序 + 全架构便携包**<br />
  提供双击即装、自动识别系统架构并创建桌面与开始菜单快捷方式的 **通用安装程序（`.exe`）**，同时提供 **x64 / ARM64 / x86 / x64-legacy（Windows 7/8）** 便携包，覆盖主流与老旧设备。
- **应用内原地自动更新**<br />
  内置 `updater.exe`，在左下角 **「更多选项 → 检查更新」** 即可自动匹配当前系统架构并在原目录原地覆盖重启，完整保留所有节点与配置，不会再出现多余重复文件夹。

## <img src="docs/assets/readme/install.svg" width="36" height="28" align="absmiddle" alt="" />下载与安装

前往 **[v1.0.6 预览版发布页](https://github.com/Own716/OwnBox-for-Windows/releases/tag/v1.0.6)** 选择对应安装包（附 `SHA256SUMS.txt` 校验文件）：

| 安装包 | 适用设备 | 说明 |
| --- | --- | --- |
| **`OwnBox-1.0.6-Windows-universal-installer-preview.exe`** | **所有 Windows（推荐）** | 通用安装向导，自动识别架构，创建桌面与开始菜单快捷方式 |
| `OwnBox-1.0.6-Windows-x64-preview.zip` | Windows 10/11（64 位） | 便携版，完整解压至独立目录后运行 `OwnBox.exe` |
| `OwnBox-1.0.6-Windows-arm64-preview.zip` | Windows 11 ARM64 | 原生 ARM64 便携版（Surface / ARM 笔记本等） |
| `OwnBox-1.0.6-Windows-x86-preview.zip` | Windows（32 位） | 32 位便携版 |
| `OwnBox-1.0.6-Windows-x64-legacy-preview.zip` | Windows 7 / 8（64 位） | 旧版系统兼容便携版 |

> 程序尚未进行代码签名，如遇系统提示，请核对 `SHA256SUMS.txt` 后运行。

## <img src="docs/assets/readme/start.svg" width="36" height="28" align="absmiddle" alt="" />快速上手

1. **添加订阅 / 导入配置**：打开 **OwnBox**，在[首次使用页面](docs/ui/empty.png)点击「添加订阅」，或点右上角「快速导入」粘贴订阅链接、分享链接、Base64、Clash YAML 或 `sing-box` JSON。
2. **选择节点与代理模式**：在「连接概览」选择分组和节点，可点击「一键测延迟」或「单节点测试」。按需开启 **系统代理** 或 **TUN 模式**，点击「连接」（已连接时点选其他节点即可直接切换）。
3. **监控与排查**：在「运行监控」实时查看日志、活动连接、最近关闭连接以及内存 / CPU / 流量曲线。

## <img src="docs/assets/readme/actions.svg" width="36" height="28" align="absmiddle" alt="" />常用操作

| 需要做什么 | 从哪里开始 |
| --- | --- |
| 按名称、协议或测试结果找节点 | [连接概览](docs/ui/home.png) → 搜索框 / [筛选](docs/ui/filter.png) |
| 调整列宽、查看地址和流量 | 连接概览 → [节点管理](docs/ui/profiles.png) → 拖动表头分隔线 |
| 查看流量余量、到期时间，单独更新订阅 | [订阅管理](docs/ui/subscriptions.png) → 更新订阅 |
| 选择分流方案、管理路由规则 | 侧栏 → [路由策略](docs/ui/routing.png) |
| 迁移手机备份 | 导入配置 → [从 OwnBox 手机端导入](docs/ui/import.png) |
| 排查连接情况、查看内存与 CPU 占用 | [运行监控](docs/ui/monitor.png) → 运行时统计 |
| 切换日间和夜间主题 | 右上角的月亮或太阳 · [浅色](docs/ui/home.png) / [深色](docs/ui/dark.png) |

<p align="center">
  <a href="docs/ui/subscriptions.png"><img src="docs/ui/subscriptions.png" alt="订阅管理" width="49%"></a>
  <a href="docs/ui/monitor.png"><img src="docs/ui/monitor.png" alt="运行监控" width="49%"></a>
</p>

## <img src="docs/assets/readme/upgrade.svg" width="36" height="28" align="absmiddle" alt="" />旧版本升级说明

- **从 `v1.0.4` / `v1.0.5` 升级**：直接在应用内点击左下角 **「更多选项 → 检查更新」** 即可原地覆盖更新，无需手动下载或重新解压。
- **旧节点自动迁移**：首次启动时会自动将 `v1.0.4` 数据库中已有的 `VLESS (Xray)`（`xrayvless`）节点无损迁移为纯正官方 `sing-box` `vless` 节点（完整保留地址、端口、UUID、Flow、TLS/REALITY、uTLS 指纹及 WS `Host` / gRPC / HTTPUpgrade 传输参数），无需重新导入订阅。
- **协议说明**：纯官方 `sing-box` 原生支持常见的 `VLESS + REALITY / TLS + TCP / WS / gRPC / HTTPUpgrade`；Xray 专有的 `XHTTP (splithttp)`、自定义 Xray 出站/配置、AmneziaWG 等非官方协议已彻底移除。升级前建议先备份现有配置。

## <img src="docs/assets/readme/transfer.svg" width="36" height="28" align="absmiddle" alt="" />从手机迁移

在手机端「工具 → 备份」勾选需要的内容，导出版本 1 的 JSON 文件或只含一个备份 JSON 的 ZIP。将文件传到电脑后，打开 **「导入配置 → 从 OwnBox 手机端导入」**。确认前可预览导入数量、跳过项目与原因；确认后仅追加兼容数据，不会覆盖已有节点、分组与活动路由。备份可能包含订阅链接或凭据，请勿公开。

## <img src="docs/assets/readme/license.svg" width="36" height="28" align="absmiddle" alt="" />预览版与许可

- 本项目当前为预览版，系统代理、TUN 与联网转发效果请结合实际网络环境反馈。详见[构建与测试](docs/verification.md)。界面截图采自 Qt 桌面运行环境，节点、延迟与流量均为示例数据。
- [桌面界面](src/ui/mainWindow/DesktopShell.cpp) · [内核源码](core) · [界面测试](tests/desktop/ui_test.cpp) · [问题反馈指南](docs/feedback.md)
- OwnBox 基于 [Throne 1.5.0](https://github.com/throneproj/Throne/tree/1.5.0) 开发，内核采用官方 [SagerNet/sing-box](https://github.com/SagerNet/sing-box)，以 [GNU GPL v3](LICENSE) 许可发布。上游贡献与依赖说明见[项目致谢](docs/credits.md)。
