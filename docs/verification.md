# OwnBox for Windows · 构建与验证

2026 年 12 月 28 日，1.0.1 预览版。源码基于本仓库的 `v1.0.0`。界面从桌面程序的 Qt 窗口采集，使用临时数据库、示例节点和独立回环服务。Windows x64 程序经过交叉编译和文件检查，尚未在原生 Windows 桌面运行。

## 本次验证

| 项目 | 结果 |
| --- | --- |
| 桌面布局 | [中文](test-results/zh.log)、[英文](test-results/en-final.log)各 76 项断言，[空库](test-results/first.log) 16 项。检查浅色、深色、窄侧栏、切换分组、筛选和监控。 |
| 小屏窗口 | 在 1093 × 614 逻辑像素的模拟桌面打开 33 种节点编辑器并取消，全部返回主窗口。长表单可滚动。 |
| 路由设置 | [路由页面](ui/routing.png)连续打开 50 次，绘制时的控件指针与状态均匹配。验证新增、克隆、编辑、保存、切换、删除、导入和重新打开。 |
| 分组与订阅 | 检查节点跨组移动、批量移动、无效目标和顺序保持。用本地 HTTP 服务分别检查单个更新、全部更新和取消。 |
| 手机备份 | [预览](ui/import.png)后可取消或追加。测试合成 JSON 和 ZIP，核对新分组、节点、路由及 DNS。注入写入错误后验证回滚。另测 1,000 个节点的导入与回读。 |
| 连接与规则 | 从导入数据生成的本机代理测试完成 10 次请求。另用两套源码对应的内核依赖各验证 16 种回环场景，每套均有 75 次成功、5 次按预期拒绝。 |
| 程序更新 | 检查版本号排序、预览通道、包来源与摘要校验。临时目录测试覆盖有效包、损坏包、无效文件名和写入失败回退。 |
| 便携包 | [程序文件](test-results/pe-check.log)均为 x64，主程序产品和文件版本为 1.0.1。检查 22 个程序及动态库，包内 10,866 个导入引用未发现缺失。 |
| 本地化 | [翻译目录](test-results/i18n.log)检查结果含源代码扫描提示。中文和俄文目录无缺项或旧项，其他语言仍可能回退至英文。 |

这些断言包含重复操作。点击记录用于确认界面响应，不能替代业务验证。尚未完成所有按钮的端到端测试，尤其是原生托盘、系统代理、虚拟网卡、服务、管理员权限、文件关联、系统热键、真实手机备份、网盘、外部线路和带重启的完整升级。预览包未签名。

## 重现界面测试

在仓库根目录运行。需要 CMake、Ninja、C++20 编译器、Qt 6 开发包及 LinguistTools、Qt Test 和中文字体。测试目录与应用发布目录必须分开。测试开关默认关闭。

```bash
mkdir -p build-ui
curl -fLsS https://raw.githubusercontent.com/throneproj/routeprofiles/rule-set/srslist.h -o build-ui/srslist.h
cmake -S . -B build-ui -G Ninja -DCMAKE_BUILD_TYPE=Release -DINPUT_VERSION=1.0.1 -DOWNBOX_UI_TEST=ON
cmake --build build-ui --parallel 4
export QT_QPA_PLATFORM=offscreen
QT_SCALE_FACTOR=2 CAPTURE_DIR=shots/zh build-ui/OwnBox
EMPTY_CASE=1 CAPTURE_DIR=shots/empty build-ui/OwnBox
EN_CASE=1 CAPTURE_DIR=shots/en build-ui/OwnBox
ROUTE_TEST=1 ROUTE_REPEAT=50 CRUD_TEST=1 CAPTURE_DIR=shots/routes build-ui/OwnBox
MOVE_TEST=1 CAPTURE_DIR=shots/move build-ui/OwnBox
VIDEO=1 CAPTURE_DIR=shots/video build-ui/OwnBox
python3 -I script/check_translations.py
```

测试默认以 1200×800 逻辑像素启动，录制时每 50 毫秒请求一次窗口抓取。需要测试“关于”窗口读取核心版本时，将同平台编译的 OwnBoxCore 及对应动态库放在测试程序旁。没有内核时版本行显示未知。

### 迁移与更新的隔离测试

先准备 JDK 和 Kryo 5.2.1。用测试程序生成示例数据，无需手机账户或网盘授权。生产构建不包含测试入口。

```bash
java -cp kryo-5.2.1.jar tests/desktop/MobileFixture.java shots/fixture 19287
export QT_QPA_PLATFORM=offscreen
export MOBILE_FIXTURES="$PWD/shots/fixture"
MOBILE_TEST=1 CAPTURE_DIR=shots/backup build-ui/OwnBox
JSON_CASE=1 MOBILE_TEST=1 CAPTURE_DIR=shots/json build-ui/OwnBox
SCALE_TEST=1 MOBILE_TEST=1 CAPTURE_DIR=shots/scale build-ui/OwnBox
(cd tools/updater && go test -count=1 ./...)
```

设置 `OWNBOX_TEST_PACKAGE` 为本地压缩包的绝对路径，可让更新测试在临时目录里解包并替换实际发布文件。测试不会启动包内程序。

## Windows 源码构建

仓库的手动构建工作流位于 [.github/workflows/build.yml](../.github/workflows/build.yml)。本次在本地重新交叉编译桌面程序，沿用 1.0.0 预览包的内核、规则和 Qt 运行库。更新助手单独使用 Go 构建。正常 Windows 构建保持 `OWNBOX_UI_TEST=OFF`，在能找到 Qt 6 的 CMake 开发环境运行下列指令。

```powershell
New-Item -ItemType Directory -Force build
Invoke-WebRequest https://raw.githubusercontent.com/throneproj/routeprofiles/rule-set/srslist.h -OutFile build/srslist.h
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DINPUT_VERSION=1.0.1 -DOWNBOX_UI_TEST=OFF
cmake --build build --parallel 4
windeployqt --release build/OwnBox.exe
```

在 Git Bash 中准备同架构的 Go、protoc 和插件。将 Go 的 bin 目录加入 PATH，保持应用程序和核心的名字不变。

```bash
export PATH="$(go env GOPATH)/bin:$PATH"
(cd core && go install google.golang.org/protobuf/cmd/protoc-gen-go && go install google.golang.org/grpc/cmd/protoc-gen-go-grpc@v1.6.2)
DEST="$PWD/build-core" GOOS=windows GOARCH=amd64 bash script/build_go.sh
cp build-core/OwnBoxCore.exe build-core/libcronet.dll build/
(cd tools/updater && CGO_ENABLED=0 GOOS=windows GOARCH=amd64 go build -trimpath -buildvcs=false -ldflags='-s -w -H=windowsgui' -o ../../build/updater.exe .)
bash script/fetch_rulesets.sh build/rule-sets build/srslist.h
```

构建脚本会清空指定的内核输出目录，所以这里使用专门的 build-core 目录。交叉编译时，额外传入 `HOST_SPB` 指向本机构建的 spb-protoc 和 Qt 的主机工具路径。使用 Python 安装 pefile 后，可运行 `python tests/desktop/check_windows.py build` 检查包内 x64 程序与 DLL。此脚本从更新记录读取版本号，核对文件和产品版本的文本与数值。

本次 srslist.h 的 SHA-256 为 `0ca5172f3bfdceea2fb217b70ebc8a61c06b0aba8a10a761ecac57229fdb5380`。压缩包内的 14 个规则文件来自上游 1.4.7 随附规则。在线规则内容可能变化。
