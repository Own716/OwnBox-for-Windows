<div align="center">
  <img src="res/public/OwnBox.png" width="86" alt="OwnBox">
  <h1>OwnBox for Windows</h1>
  <p>在一个窗口里选择节点、更新订阅、调整分流规则和查看连接状态。</p>
  <p><strong>1.0.3 预览版 · Windows x64</strong></p>
  <p>
    <a href="https://github.com/Own716/OwnBox-for-Windows/releases/tag/v1.0.3">下载预览版</a> ·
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

## 从添加订阅到连接

1. 打开 **OwnBox**，在[首次使用页面](docs/ui/empty.png)选择「添加订阅」，也可以从右上角导入已有配置。
2. 在「连接概览」选择分组和节点，点击「单节点测试」查看结果。按住 Ctrl 多选后可以「测试所选」。要查看地址、流量等信息，点「节点管理」切换到详细列表。
3. 按需选择系统代理或 TUN 模式，点击「连接」。也可以双击节点或选中后按回车。已连接时，选中其他节点可直接切换。在「运行监控」查看日志、连接和流量图。

## 1.0.3 预览版

测速可检测传输停滞。路由编辑器支持多选、撤销和重做，首次获取内置方案失败时可使用包内预设。运行监控增加最近关闭的连接。升级前请先备份现有配置。

## 常用操作

| 需要做什么 | 从哪里开始 |
| --- | --- |
| 按名称、协议或测试结果找节点 | [连接概览](docs/ui/home.png) → [筛选](docs/ui/filter.png) |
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

## 从手机迁移

在手机的「工具 → 备份」勾选需要的内容，导出版本 1 的 JSON 文件或只含一个备份 JSON 的 ZIP。将文件安全传到电脑，再打开「导入配置 → 从 OwnBox 手机端导入」。确认前可以查看数量、跳过的项目和原因。确认后仅追加兼容数据。已有节点、分组和活动路由不会被替换。请检查新方案中的规则和 DNS 后再启用，可信订阅可手动刷新。

这是一次性迁移。应用分流、系统权限、专属运行参数和部分节点类型无法直接转换，实际范围以导入预览为准。备份可能含订阅链接或凭据，请勿公开。

## 预览版说明

[1.0.3 预览版](https://github.com/Own716/OwnBox-for-Windows/releases/tag/v1.0.3) 提供 Windows x64 便携包和对应源码，适合试用和反馈。程序尚未签名，系统代理、TUN 和联网转发仍需在实际环境验证。详见[构建与测试](docs/verification.md)。截图采自 Linux 上运行的 Qt 桌面窗口，节点、延迟与流量均为示例数据。

使用预览包时，请完整解压至独立目录后运行 `OwnBox.exe`，保留同目录的 `OwnBoxCore.exe`、动态库和规则文件。已有同名应用时，请先备份配置。可通过「更多选项 → 检查更新」查询新版本。要接收预览版，请在「偏好设置 → 常规」勾选「允许更新到预览版」。订阅和规则集仍从各自的入口更新。

## 开发与许可

- [桌面界面](src/ui/mainWindow/DesktopShell.cpp) · [内核源码](core) · [界面测试](tests/desktop/ui_test.cpp) · [问题反馈指南](docs/feedback.md)
- OwnBox 基于 [Throne 1.5.0](https://github.com/throneproj/Throne/tree/1.5.0) 开发，采用 [GNU GPL v3](LICENSE) 许可。上游贡献、依赖和兼容性说明见[项目致谢](docs/credits.md)。
