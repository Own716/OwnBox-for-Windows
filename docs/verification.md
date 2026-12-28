# OwnBox for Windows · 构建与验证

2026-12-28，OwnBox 1.0.0 预览版。此版本从上游标签 [1.4.7](https://github.com/throneproj/Throne/releases/tag/1.4.7) 分支开发，仓库保留该标签及其祖先提交。新窗口、图标、应用身份和构建入口均在源码中。

## 验证范围

| 检查项目 | 结果和证据 |
| --- | --- |
| 主窗口与数据 | Qt 6.8.2 在 Linux 上通过 offscreen 平台运行真实主窗口。临时 SQLite 数据库含 3 个模拟订阅和 1 个本地分组，合计 26 个示例节点。[中文测试日志](test-results/zh.log) |
| 选择与筛选 | 概览和节点页共享模型与选中状态。点击第二张订阅卡片显示 12 行，切回首组有 7 行，按名称筛选“日本”剩 2 行，清空后恢复 7 行。 |
| 导航与外观 | 检查主题设置的写入和恢复，重复切换监控和节点页，检查缩小至 800×600 后的侧栏和还原后的标签。[英文记录](test-results/en-final.log) |
| 首次使用 | 没有可用节点时连接按钮禁用。从空白页打开订阅对话框，取消后未多出分组。[空库记录](test-results/first.log) |
| 身份与版本 | 主窗口侧栏和[关于窗口](ui/about.png)均显示 1.0.0。界面测试目录没有 Linux 内核，所以截图中独立内核的版本显示“未知”。另附[早期 Linux 内核自检输出](test-results/nativectrl.log)。 |
| 翻译检查 | 中文及俄文目录无缺项或旧项。波斯语、阿拉伯语仍有未译文案。新增的导航提供中文与英文，其余语言采用英文回退。[工具输出](test-results/i18n.log) |
| Windows 构建 | MinGW-w64 GCC 14.2、Qt 6.8.2、Go 1.27.5、protoc 36.2，目标 Windows x64。核对文件属性和图标，检查随包 DLL 的静态导入与导出。[检查结果](test-results/pe-check.log) |
| 原版对照 | [原版](ui/upstream.png)和[新版](ui/home.png)采用相同示例数据。早期界面录屏来自 Qt 窗口逐帧采集，版本号沿用当时的上游基线。[采集记录](test-results/video.log) |

中文、英文和空配置三次测试分别通过 72、72 和 12 项断言，其中包括重复操作。测试进程使用独立入口，运行 OwnBox 窗口、模型和本地数据层。受测试环境的本地套接字限制，未启动常驻代理服务。视频中的延迟、速度、出口 IP、流量与订阅日期由测试程序填入。正式入口不引用这些样例。源代码中的 1.4.7 标识上游基线。

本地界面测试不覆盖 Windows 的托盘、管理员权限、服务、系统代理、TUN、真实订阅更新与联网转发。静态依赖检查不涵盖运行时动态加载的系统功能。这个压缩包是未签名的开发预览版。测试环境的 Qt 字体、标题栏和 Windows 上的实际显示会有差异。

## 重现界面测试

在仓库根目录运行。需要 CMake、Ninja、C++20 编译器、Qt 6 开发包及 LinguistTools、Qt Test 和中文字体。测试目录与应用发布目录必须分开。测试开关默认关闭。

```bash
mkdir -p build-ui
curl -fLsS https://raw.githubusercontent.com/throneproj/routeprofiles/rule-set/srslist.h -o build-ui/srslist.h
cmake -S . -B build-ui -G Ninja -DCMAKE_BUILD_TYPE=Release -DINPUT_VERSION=1.0.0 -DOWNBOX_UI_TEST=ON
cmake --build build-ui --parallel 4
export QT_QPA_PLATFORM=offscreen
QT_SCALE_FACTOR=2 CAPTURE_DIR=shots/zh build-ui/OwnBox
EMPTY_CASE=1 CAPTURE_DIR=shots/empty build-ui/OwnBox
EN_CASE=1 CAPTURE_DIR=shots/en build-ui/OwnBox
VIDEO=1 CAPTURE_DIR=shots/video build-ui/OwnBox
python3 -I script/check_translations.py
```

测试默认以 1200×800 逻辑像素启动，录制时每 50 毫秒请求一次窗口抓取。需要测试“关于”窗口读取核心版本时，将同平台编译的 OwnBoxCore 及对应动态库放在测试程序旁。没有内核时版本行显示未知。

## Windows 源码构建

仓库的手动构建工作流位于 [.github/workflows/build.yml](../.github/workflows/build.yml)。本次在本地重新交叉编译桌面程序，沿用已构建的同一版本内核、规则和 Qt 运行库。正常 Windows 构建保持 `OWNBOX_UI_TEST=OFF`，在能找到 Qt 6 的 CMake 开发环境运行下列指令。

```powershell
New-Item -ItemType Directory -Force build
Invoke-WebRequest https://raw.githubusercontent.com/throneproj/routeprofiles/rule-set/srslist.h -OutFile build/srslist.h
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DINPUT_VERSION=1.0.0 -DOWNBOX_UI_TEST=OFF
cmake --build build --parallel 4
windeployqt --release build/OwnBox.exe
```

在 Git Bash 中准备同架构的 Go、protoc 和插件。将 Go 的 bin 目录加入 PATH，保持应用程序和核心的名字不变。

```bash
export PATH="$(go env GOPATH)/bin:$PATH"
(cd core && go install google.golang.org/protobuf/cmd/protoc-gen-go && go install google.golang.org/grpc/cmd/protoc-gen-go-grpc@v1.6.2)
DEST="$PWD/build-core" GOOS=windows GOARCH=amd64 bash script/build_go.sh
cp build-core/OwnBoxCore.exe build-core/libcronet.dll build/
bash script/fetch_rulesets.sh build/rule-sets build/srslist.h
```

构建脚本会清空指定的内核输出目录，所以这里使用专门的 build-core 目录。交叉编译时，额外传入 `HOST_SPB` 指向本机构建的 spb-protoc 和 Qt 的主机工具路径。使用 Python 安装 pefile 后，可运行 `python tests/desktop/check_windows.py build` 检查包内 x64 程序与 DLL。此脚本从更新记录读取版本号，核对文件和产品版本的文本与数值。

本次 srslist.h 的 SHA-256 为 `0ca5172f3bfdceea2fb217b70ebc8a61c06b0aba8a10a761ecac57229fdb5380`。压缩包内的 14 个规则文件来自上游 1.4.7 随附规则。在线规则内容可能变化。
