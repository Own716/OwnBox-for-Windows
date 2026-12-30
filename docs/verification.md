# OwnBox for Windows · 构建与验证

## 1.0.3 预览版

2026 年 12 月 30 日。以本仓库的 `v1.0.2` 为起点，对照[桌面参考版本](credits.md)。Windows x64 交叉编译与 Qt 离屏交互测试分开进行。测试程序使用相同的 C++ 界面和业务代码，附加测试入口、临时数据库与合成数据。发布构建关闭该入口。

| 范围 | 验证方法 |
| --- | --- |
| 功能对照 | 逐项检查 63 个界面、865 个静态控件和操作、77 个按名称连接的槽、243 个设置项、33 种节点和 40 个内核接口。另核对设置默认值、范围、保存行为标记、协议注册和内核接口文件。产品名称和本仓库附加的表格样式单独处理。 |
| 分组和节点 | 24 个分组下检查滚动、搜索、键盘跳转与右键，核对首页和节点管理的选择同步。核对启动、切换、排序后的目标编号以及选中节点测试菜单。 |
| 路由 | 连续打开 20 次。检查新增、保存、撤销、重做、切换与删除。以本机 HTTP 响应验证取消、只读预览、立即获取、规则列表刷新及下载中修改的保护。检查网络保护开启时不提供直连。 |
| 数据 | 从 1.0.2 的 SQL 创建带分组、流量计数、订阅和路由的临时旧库，验证打开和再次保存。用合成的手机 JSON、ZIP 验证预览、追加、同名处理、失败回滚和更新订阅。另测 1,000 个节点的顺序。 |
| 内核和更新 | 两种导入格式分别经本机 SOCKS 服务发送 10 个 HTTP 请求。单独测试停滞判断、自动选择器、请求超时、升级包校验和回滚。 |
| 分发 | 主程序、内核和更新助手均为 Windows x64。使用包内依赖检查和新旧压缩包在临时目录执行覆盖更新。 |

操作画面来自 Linux 上的 Qt 6.8.2 离屏窗口。界面定义对照不代表逐按钮实机操作。未验证 Windows 系统托盘和服务、系统代理、虚拟网卡、权限提升、真实开机与升级重启、外网节点握手或用户的真实手机备份。手机专用字段会提示跳过。预览包未签名。

[主页](ui/home.png) · [分组与节点](ui/profiles.png) · [测试设置](ui/testing.png) · [远程规则](ui/remote-rules.png) · [手机导入预览](ui/import.png)

## 1.0.2 预览版

2026 年 12 月 29 日，基于本仓库的 `v1.0.1`。Windows x64 便携程序经过交叉编译。界面截图与交互测试来自 Linux 下的 Qt 6.8.2 离屏窗口，使用临时数据库、合成备份和本机服务。系统集成项目使用隔离测试，未在原生 Windows 桌面实测。

| 项目 | 验证结果 |
| --- | --- |
| 节点 | 在连接概览和详细列表核对选择、双击、回车、切换与右键启动的目标编号。对单选、多选、分组、排序、清除和失败重试进行回环测试。 |
| 界面 | 在 1093 × 614 逻辑像素下检查 33 种节点编辑表单，确认和取消始终可见。另测深色模式、125% 缩放和地区字体回退。 |
| 路由 | 连续打开 20 次，检查新增、克隆、保存、切换和删除。使用本地服务确认远程预览和获取、取消、一次性直连及保护模式。 |
| 手机备份 | 检查 JSON、ZIP、旧节点字段、冲突列表、预览、追加与写入失败回滚。1,000 个节点保存后回读顺序与名称一致。两种格式各完成 10 次回环请求。 |
| 更新和关联 | 本机慢响应服务验证取消检查后断开。隔离存储测试注册、注销、修复缺失项以及保留其他安装的关联。 |
| 分发 | 主程序文件和产品版本均为 1.0.2。22 个 x64 程序和库的包内导入检查通过。主程序未签名。 |

仍需在实际电脑上验证托盘、权限、注册表、开机自启、系统代理、虚拟网卡、重启升级和外部线路。未使用用户手机上的真实备份。服务选项选择与本机连通测试无法证明外部服务可用。

## 1.0.1 验证环境

2026 年 12 月 28 日，1.0.1 预览版。源码基于本仓库的 `v1.0.0`。界面从桌面程序的 Qt 窗口采集，使用临时数据库、示例节点和独立回环服务。Windows x64 程序经过交叉编译和文件检查，尚未在原生 Windows 桌面运行。

## 1.0.1 历史验证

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
cmake -S . -B build-ui -G Ninja -DCMAKE_BUILD_TYPE=Release -DINPUT_VERSION=1.0.3 -DOWNBOX_UI_TEST=ON
cmake --build build-ui --parallel 4
export QT_QPA_PLATFORM=offscreen
QT_SCALE_FACTOR=1.25 CAPTURE_DIR=shots/zh build-ui/OwnBox
GROUP_TEST=1 CAPTURE_DIR=shots/groups build-ui/OwnBox
PARITY_TEST=1 CAPTURE_DIR=shots/editors build-ui/OwnBox
python3 tests/desktop/legacy_fixture.py shots/old.db
LEGACY_DB="$PWD/shots/old.db" CAPTURE_DIR=shots/upgrade build-ui/OwnBox
EMPTY_CASE=1 CAPTURE_DIR=shots/empty build-ui/OwnBox
EN_CASE=1 CAPTURE_DIR=shots/en build-ui/OwnBox
ROUTE_TEST=1 ROUTE_REPEAT=20 CRUD_TEST=1 CAPTURE_DIR=shots/routes build-ui/OwnBox
MOVE_TEST=1 CAPTURE_DIR=shots/move build-ui/OwnBox
SELECTED_TEST_MENU=1 CAPTURE_DIR=shots/test-menu build-ui/OwnBox
COLUMN_TEST=1 CAPTURE_DIR=shots/columns build-ui/OwnBox
for mode in click enter double sorted switch details; do
  NODE_ACTION_TEST="$mode" CAPTURE_DIR="shots/$mode" build-ui/OwnBox
done
VIDEO=1 CAPTURE_DIR=shots/video build-ui/OwnBox
python3 -I script/check_translations.py
```

测试默认以 1200×800 逻辑像素启动，录制时每 50 毫秒请求一次窗口抓取。需要测试“关于”窗口读取核心版本时，将同平台编译的 OwnBoxCore 及对应动态库放在测试程序旁。没有内核时版本行显示未知。

### 迁移与更新的隔离测试

先准备 JDK 和 Kryo 5.2.1。用测试程序生成示例数据，无需手机账户或网盘授权。生产构建不包含测试入口。

```bash
java -cp kryo-5.2.1.jar tests/desktop/MobileFixture.java shots/fixture 19287 large
export QT_QPA_PLATFORM=offscreen
export MOBILE_FIXTURES="$PWD/shots/fixture"
MOBILE_TEST=1 CAPTURE_DIR=shots/backup build-ui/OwnBox
JSON_CASE=1 MOBILE_TEST=1 CAPTURE_DIR=shots/json build-ui/OwnBox
SCALE_TEST=1 MOBILE_TEST=1 CAPTURE_DIR=shots/scale build-ui/OwnBox
export LOCAL_CORE="$PWD/build-ui/loopcore"
(
  cd core
  source ../script/go_core.sh
  go build -trimpath -tags "$CORE_DESKTOP_TAGS" -ldflags "$CORE_LDFLAGS" -o "$LOCAL_CORE" ../tests/desktop/probe.go
  go test -trimpath -tags "$CORE_DESKTOP_TAGS" -ldflags "$CORE_LDFLAGS" -count=1 ./internal/probe ./internal/autoselect ./internal/fetch
)
for case in loopzip loopjson; do
  export CAPTURE_DIR="$PWD/shots/$case"
  mkdir -p "$CAPTURE_DIR"
  if [ "$case" = loopjson ]; then export JSON_CASE=1; else unset JSON_CASE; fi
  MOBILE_TEST=1 python3 tests/desktop/loopback.py "$CAPTURE_DIR" "$PWD/build-ui/OwnBox"
done
unset JSON_CASE
(cd tools/updater && go test -count=1 ./...)
```

设置 `OWNBOX_TEST_PACKAGE` 为本地压缩包的绝对路径，可让更新测试在临时目录里解包并替换实际发布文件。同时提供 `OWNBOX_OLD_PACKAGE` 时会先安装旧版。测试不会启动包内程序。

核对桌面定义时，在仓库根目录运行 `python3 tests/desktop/compare_desktop.py /path/to/reference`，参数为只读的参考桌面源码目录，版本见[来源记录](credits.md)。

## Windows 源码构建

仓库的手动构建工作流位于 [.github/workflows/build.yml](../.github/workflows/build.yml)。本次在本地重新交叉编译桌面程序，内核从对应的 Windows 源码构建，Qt 6.8.2 运行库沿用 1.0.2 便携包。更新助手单独使用 Go 构建。正常 Windows 构建保持 `OWNBOX_UI_TEST=OFF`，在能找到 Qt 6 的 CMake 开发环境运行下列指令。

```powershell
New-Item -ItemType Directory -Force build
Invoke-WebRequest https://raw.githubusercontent.com/throneproj/routeprofiles/rule-set/srslist.h -OutFile build/srslist.h
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DINPUT_VERSION=1.0.3 -DOWNBOX_UI_TEST=OFF
cmake --build build --parallel 4
windeployqt --release build/OwnBox.exe
```

在 Git Bash 中准备同架构的 Go、protoc 和插件。将 Go 的 bin 目录加入 PATH，保持应用程序和核心的名字不变。

```bash
export PATH="$(go env GOPATH)/bin:$PATH"
(cd core && go install google.golang.org/protobuf/cmd/protoc-gen-go && go install google.golang.org/grpc/cmd/protoc-gen-go-grpc@v1.6.2)
DEST="$PWD/build-core" GOOS=windows GOARCH=amd64 bash script/build_go.sh
cp build-core/OwnBoxCore.exe build-core/libcronet.dll build-core/wintun.dll build/
(cd tools/updater && CGO_ENABLED=0 GOOS=windows GOARCH=amd64 go build -trimpath -buildvcs=false -ldflags='-s -w -H=windowsgui' -o ../../build/updater.exe .)
bash script/fetch_rulesets.sh build/rule-sets build/srslist.h
```

构建脚本会清空指定的内核输出目录，所以这里使用专门的 build-core 目录。交叉编译时，额外传入 `HOST_SPB` 指向本机构建的 spb-protoc 和 Qt 的主机工具路径。使用 Python 安装 pefile 后，可运行 `python tests/desktop/check_windows.py build` 检查包内 x64 程序与 DLL。此脚本从更新记录读取版本号，核对文件和产品版本的文本与数值。

本次配置 CMake 前已将控制台资源（gh-pages 提交 `b914f8933c8ed311c4fb6a0618921ebc43bc1155`）置于 `res/dashboard`。资源准备方式见现有手动构建流程。

本次 srslist.h 的 SHA-256 为 `7d2846653b32447d3e1269b301a685fe745e3a3816f17e62d8739edfe91ef4d1`。压缩包内的 14 个规则文件来自上游 1.5.0 随附规则。在线规则内容可能变化。
