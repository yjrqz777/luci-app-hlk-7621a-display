# HLK-7621A 显示插件架构

本插件在 HLK-7621A EVB 上通过 GPIO 模拟 SPI，驱动 ST7789V 显示中央或全屏彩条。**核心包可以独立运行，LuCI 管理包只负责配置和查看状态。** 即使不安装 Web 界面，也可以通过命令行控制屏幕。

本文中的路径以插件仓库根目录为起点。接线、Feed 注册、编译和安装步骤见 [README](../README.md)。

## 缩写说明

| 缩写或名称 | 英文全称或含义 | 在本插件中的作用 |
|---|---|---|
| LuCI | Lua Configuration Interface | OpenWrt 的网页管理界面。本插件的配置页面使用 JavaScript 实现。 |
| UCI | Unified Configuration Interface | 统一配置接口。网页和命令行通过它读写 `hlk_display` 配置。 |
| procd | OpenWrt service and process manager | 服务管理程序，按启动脚本提供的参数管理 `panel` 进程实例。 |
| RPC / rpcd | Remote Procedure Call / RPC daemon | 远程过程调用及相关守护进程，为管理页面提供受权限限制的系统访问。 |
| ACL | Access Control List | 访问控制列表，规定页面能读写的配置和可查询的服务信息。 |
| JSON | JavaScript Object Notation | 菜单路由和访问权限文件使用的数据格式。 |
| Feed | Package feed | 软件包来源。本仓库提供核心包和 LuCI 管理包的构建规则。 |
| IPK | `.ipk` package file | 本项目在 OpenWrt 24.10 下生成的安装包文件，由 `opkg` 安装。 |
| i18n | Internationalization | 国际化，软件包名中的 `i18n` 标识翻译资源。 |
| PO | Portable Object | 保存原文与简体中文译文的 `.po` 文件。 |
| MIT | Massachusetts Institute of Technology | 本仓库采用的 MIT 许可证的名称来源。 |
| CPU | Central Processing Unit | 中央处理器。核心程序按目标架构编译，网页资源不区分架构。 |
| CC | C compiler | `Makefile` 中用于指定 C 编译器的变量。 |
| App / BSP / Drv | Application / Board Support Package / Driver | 对应 `UserApp` 应用层、`UserBsp` 板级支持层和 `UserDrv` 驱动层。 |
| EVB | Evaluation Board | 评估板，本项目针对 HLK-7621A EVB。 |
| SDHCI | SD Host Controller Interface | 安全数字卡主控制器接口。设备树中的 `sdhci` 引脚组改作 GPIO 使用。 |
| GPIO | General Purpose Input/Output | 通用输入输出引脚，用于控制显示屏和模拟 SPI 时序。 |
| SPI | Serial Peripheral Interface | 串行外设接口，本插件通过软件产生时钟和数据。 |
| CS | Chip Select | 片选信号，使用独立片选时由 JP3-12 上的 GPIO48 控制。 |
| BLK | Backlight | 屏幕模块的背光使能引脚，不能用作屏幕电源。 |
| RGB565 | Red 5, Green 6, Blue 5 | 红、绿、蓝各占 5、6、5 位，每个像素共 16 位。 |

## 一、仓库与软件包

外层 `luci-app-hlk-7621a-display/` 是 Git 仓库，也可以作为 OpenWrt 的本地 Feed。它里面有两个并列的软件包目录，其中一个与仓库同名。**外层是仓库，内层是 Web 管理包。**

```text
luci-app-hlk-7621a-display/            插件仓库根目录
├── doc/                               架构说明
├── hlk-7621a-display/                 核心包
│   ├── Makefile
│   ├── files/                         随核心包安装的运行时文件
│   │   ├── hlk-display.conf           UCI 默认配置：启用、片选和全屏开关
│   │   └── hlk-display.init           服务脚本：读取配置并交给 procd 启动程序
│   └── src/
│       ├── Makefile
│       ├── UserApp/                   应用入口
│       ├── UserBsp/                   面板控制
│       └── UserDrv/                   GPIO 与软件 SPI
└── luci-app-hlk-7621a-display/         LuCI 管理包
    ├── Makefile
    ├── htdocs/luci-static/resources/view/  页面源码
    ├── po/zh_Hans/                    简体中文翻译
    └── root/usr/share/
        ├── luci/menu.d/               菜单与页面路由
        └── rpcd/acl.d/                访问权限
```

| 安装包 | 依赖与用途 |
| --- | --- |
| `hlk-7621a-display` | 安装显示程序、服务脚本和默认配置，无须安装 LuCI。 |
| `luci-app-hlk-7621a-display` | 依赖 `luci-base` 和核心包，在“服务”菜单中提供管理页面。 |
| `luci-i18n-hlk-7621a-display-zh-cn` | 可选的简体中文语言包，由 LuCI 构建规则根据翻译文件生成，不需要第三个软件包目录。 |

## 二、仓库级文件

| 文件 | 作用 |
| --- | --- |
| [README.md](../README.md) | 面向使用者，说明板型、接线、Feed 注册、构建和运行验证。 |
| [AGENTS.md](../AGENTS.md) | 面向开发协作者，规定改动范围、分层、接线限制与交付检查。 |
| [LICENSE](../LICENSE) | 声明 MIT 许可证及分发时需要保留的版权和许可信息。 |
| [.gitignore](../.gitignore) | 忽略独立构建生成的 `hlk-7621a-display/src/hlk-display`，避免误提交本机二进制文件。 |
| `doc/architecture.md` | 本文，说明各目录、软件包、配置文件及运行流程之间的关系。 |

## 三、核心包与应用程序

以下路径相对于 [hlk-7621a-display/](../hlk-7621a-display/)。

| 文件或源码目录 | 职责 | 构建结果或安装位置 |
| --- | --- | --- |
| [Makefile](../hlk-7621a-display/Makefile) | 向 OpenWrt 注册 `Utilities` 分类下的核心包，限定 `ramips/mt7621`，准备源码并声明安装规则。 | 核心 IPK，包含下列程序、配置及服务脚本。 |
| [src/Makefile](../hlk-7621a-display/src/Makefile) | 指定源码、头文件依赖和编译参数，使用外部传入的 `CC` 编译、链接。 | 生成 `hlk-display`，由外层打包规则安装到 `/usr/bin/hlk-display`。 |
| [src/UserApp/](../hlk-7621a-display/src/UserApp/) | 解析命令行，核对板型，注册退出信号，提供板级参数和公共类型。 | 编入显示程序。 |
| [src/UserBsp/](../hlk-7621a-display/src/UserBsp/) | 管理复位时序、面板初始化、显示窗口、RGB565 彩条和退出时的电平恢复。 | 编入显示程序。 |
| [src/UserDrv/](../hlk-7621a-display/src/UserDrv/) | 核对 GPIO 控制器标签，申请和释放引脚，通过 GPIO 字符设备 v2 执行电平操作并模拟 SPI。 | 编入显示程序。 |
| [files/hlk-display.conf](../hlk-7621a-display/files/hlk-display.conf) | 提供 UCI 默认值，三个开关初始均为 `0`。外层 Makefile 将安装路径声明为配置文件。 | `/etc/config/hlk_display` |
| [files/hlk-display.init](../hlk-7621a-display/files/hlk-display.init) | 读取配置，将选项转换成程序参数，向 procd 注册 `panel` 实例及配置重载触发器。 | `/etc/init.d/hlk-display` |

核心包的两个 Makefile 分工不同。OpenWrt 调用外层 `Makefile`，其 `Build/Prepare` 只复制 `src/Makefile` 和三个源码目录到临时构建目录。随后默认编译规则调用内层 `Makefile`，最后由外层规则收集产物。独立构建时可以只使用内层规则，**不会生成 IPK，也不会安装服务**。

### files/hlk-display.conf：UCI 默认配置

LuCI 表单和 `uci` 命令操作同一份配置。启动脚本读取配置并生成命令行参数，C 程序只解析这些参数，不直接读取 UCI 文件。

核心包的 `Makefile` 用 `INSTALL_CONF` 将这个文件安装为 `/etc/config/hlk_display`。它提供首次安装时的默认设置：

```uci
config display 'main'
    option enabled '0'
    option use_cs '0'
    option fullscreen '0'
```

`config display 'main'` 声明一个类型为 `display`、名称为 `main` 的配置节。下面三行 `option` 都属于这个节。用命令行访问具名配置节时，写法为 `配置名.节名.选项名`，例如：

```text
hlk_display.main.fullscreen
│           │    └─ 选项名：全屏开关
│           └────── 节名：main，不是类型 display
└────────────────── 配置名：对应 /etc/config/hlk_display
```

三个开关默认均为 `0`。`enabled` 是总开关：只有启用后，`use_cs` 和 `fullscreen` 才会影响程序的启动参数。只开启 `enabled` 时，程序显示中央彩条，不申请 GPIO48。

**仓库里的 `.conf` 决定新包的默认值，开发板上的 `/etc/config/hlk_display` 保存当前设置。** 修改仓库文件不会同步到已安装的设备。调整当前设备时，使用 LuCI 保存并应用，或在板上通过 UCI 修改、提交配置后重启服务。

### files/hlk-display.init：配置读取与服务管理

核心包的 `Makefile` 用 `INSTALL_BIN` 将这个 Shell 脚本安装为 `/etc/init.d/hlk-display`。脚本负责把 UCI 设置转换成显示程序的启动参数，屏幕初始化和绘图由 C 程序完成。

1. `start_service()` 通过 `config_load hlk_display` 读取设备上的配置。若 `main.enabled` 为 `0`，函数直接返回，不创建显示进程。
2. 启用后，脚本根据 `use_cs` 选择 `--cs` 或 `--no-cs`，再根据 `fullscreen` 决定是否追加 `--full`。脚本将命令交给 procd 管理的 `panel` 实例，并将标准输出和错误输出接入系统日志。
3. `service_triggers()` 通过 `procd_add_reload_trigger hlk_display` 注册配置重载触发器。收到该配置的变更通知后，服务重新读取设置。

### start 命令的执行流程与职责分工

在开发板上执行 `/etc/init.d/hlk-display start` 时，**`start` 由 OpenWrt 的 `/etc/rc.common` 解析，不会传给显示程序的 `main()`**。插件的 [启动脚本](../hlk-7621a-display/files/hlk-display.init) 首行是 `#!/bin/sh /etc/rc.common`，因此这条命令等价于：

```sh
/bin/sh /etc/rc.common /etc/init.d/hlk-display start
```

`/bin/sh` 执行 `rc.common`。后者用 `. "$initscript"` 在当前 Shell 中加载插件脚本，取得 `USE_PROCD=1` 和 `start_service()` 等函数定义，再分派 `start` 命令。加载脚本时还没有启动 C 程序。

```text
/etc/init.d/hlk-display start               用户在终端执行
    ↓
/bin/sh 执行 /etc/rc.common                 OpenWrt：解析脚本路径和 start 命令
    ↓
加载 /etc/init.d/hlk-display                插件：提供服务配置和回调函数
    ↓
start() → rc_procd()                       OpenWrt：调用插件的启动回调
    ↓
start_service()                            插件：读取 UCI 配置
    ├─ enabled=0 → 返回，不创建 panel 实例
    └─ enabled=1 → 设置 panel 的程序路径和参数
                     ↓
             procd_close_service()         OpenWrt：提交服务定义给 procd
                     ↓
                   procd                   OpenWrt：启动并管理显示进程
                     ↓
             /usr/bin/hlk-display          插件：编译后的 C 程序
                     ↓
                   main()                  插件：解析显示参数，初始化屏幕并绘图
```

例如，`enabled=1`、`use_cs=0`、`fullscreen=1` 时，`start_service()` 把程序路径和参数写入 `panel` 的实例定义。回调返回后，OpenWrt 将定义提交给 procd，由它启动 `/usr/bin/hlk-display --no-cs --full`。因此，`main()` 收到的两个选项是 `--no-cs` 和 `--full`，无需处理 `start`、`stop` 或 `restart`。

## 四、LuCI 管理包

以下路径相对于 [luci-app-hlk-7621a-display/](../luci-app-hlk-7621a-display/)。

| 文件或源码目录 | 作用 |
| --- | --- |
| [Makefile](../luci-app-hlk-7621a-display/Makefile) | 声明 LuCI 和核心包依赖，引入 `luci.mk` 打包页面、系统文件和翻译。页面资源不区分 CPU 架构，但核心包仍受目标平台限制。 |
| [htdocs/luci-static/resources/view/](../luci-app-hlk-7621a-display/htdocs/luci-static/resources/view/) | 页面源码目录。提供三个开关，每 5 秒查询一次显示进程的状态。安装到 `/www/luci-static/resources/view/`。 |
| [po/zh_Hans/hlk-7621a-display.po](../luci-app-hlk-7621a-display/po/zh_Hans/hlk-7621a-display.po) | 保存菜单、选项、接线提示和服务状态的简体中文译文。 |
| [root/usr/share/luci/menu.d/luci-app-hlk-7621a-display.json](../luci-app-hlk-7621a-display/root/usr/share/luci/menu.d/luci-app-hlk-7621a-display.json) | 注册 `admin/services/hlk-display` 路由，指定 `hlk-display` 视图及菜单所需的 ACL 和 UCI 配置。 |
| [root/usr/share/rpcd/acl.d/luci-app-hlk-7621a-display.json](../luci-app-hlk-7621a-display/root/usr/share/rpcd/acl.d/luci-app-hlk-7621a-display.json) | 声明 `hlk_display` 配置的读写权限和 `service.list` 查询权限。页面通过它读取进程状态，不直接访问 GPIO。 |

两个 JSON 文件同名，职责由目录区分：`menu.d` 决定入口和视图，`acl.d` 声明可访问的资源。打包时 `root/` 对应设备的文件系统根目录，例如 `root/usr/share/luci/menu.d/` 安装到 `/usr/share/luci/menu.d/`。

## 五、配置生效与状态反馈

### 1. 配置项与程序参数

程序名和服务名使用连字符 `hlk-display`，UCI 配置名使用下划线 `hlk_display`。`start_service()` 先读取总开关，再按下表生成启动命令。

| LuCI 选项 | UCI 键 | `0`（默认） | `1` |
| --- | --- | --- | --- |
| 启用屏幕 | `hlk_display.main.enabled` | 不创建显示进程 | 创建 `panel` 服务实例 |
| 使用 JP3-12 控制片选 | `hlk_display.main.use_cs` | `--no-cs`，不申请 GPIO48 | `--cs`，申请 GPIO48 |
| 全屏显示 | `hlk_display.main.fullscreen` | 中央 160 × 64 彩条 | 追加 `--full`，显示 320 × 240 彩条 |

### 2. 全屏开关的传递过程

以无独立片选的屏幕为例，在 LuCI 的“服务 → HLK 屏幕管理”中勾选“启用屏幕”和“全屏显示”，保持片选关闭，点击“保存并应用”。服务已注册重载触发器时，配置按以下路径生效：

```text
LuCI 表单 → UCI：enabled=1、use_cs=0、fullscreen=1
    ↓ 配置变更触发服务重载
/etc/init.d/hlk-display → procd：hlk-display / panel
    ↓ 启动前台进程
/usr/bin/hlk-display --no-cs --full
    ↓
UserApp → UserBsp → UserDrv → /dev/gpiochip1 → JP3 → ST7789V
```

在 [启动脚本](../hlk-7621a-display/files/hlk-display.init) 中，下面两行分别完成读取和传参：

```sh
config_get_bool fullscreen main fullscreen 0
[ "$fullscreen" = 1 ] && procd_append_param command --full
```

第一行的四个参数依次是 **Shell 变量名、UCI 节名、UCI 选项名、默认值**。前一个 `fullscreen` 是接收结果的变量，后一个 `fullscreen` 是要读取的选项。第二行只在变量值为 `1` 时追加 `--full`。

`UserApp` 校验参数后，将片选和全屏两个标志传给 `BspSt7789vRun()`。`UserBsp` 据此选择 320 × 240 全屏窗口或 160 × 64 中央窗口。`UserDrv` 则按片选标志申请 5 根或 6 根 GPIO，第 6 根是 GPIO48。**`--cs` 只用于 JP3-12 实际连接屏幕 CS 输入的接线。**

### 3. 开发板命令行控制

以下命令在已安装核心包的 OpenWrt 开发板上执行。先确认旧测试程序已退出，并用 `uci show hlk_display` 核对 `use_cs` 与接线一致。示例保留现有片选设置。

```sh
# 启用显示并切换到全屏彩条
uci set hlk_display.main.enabled='1'
uci set hlk_display.main.fullscreen='1'
uci commit hlk_display
/etc/init.d/hlk-display restart
```

`uci set` 暂存修改，`uci commit hlk_display` 将修改写入配置文件。**保存配置不会改写运行中进程的启动参数。** 这里显式重启服务，使脚本重新读取配置。切回中央彩条时，将 `fullscreen` 设为 `0`，再执行相同的提交和重启命令。

```sh
# 关闭显示并保留片选和窗口设置
uci set hlk_display.main.enabled='0'
uci commit hlk_display
/etc/init.d/hlk-display restart
```

重启时先停止旧实例。由于 `enabled=0`，脚本不会再创建 `panel` 实例。只想临时停止时，执行 `/etc/init.d/hlk-display stop` 即可，不会修改 UCI 配置。

### 4. 开机启动与运行状态

`/etc/init.d/hlk-display enable` 控制开机时是否执行服务脚本，`hlk_display.main.enabled` 控制脚本是否启动显示程序。直接运行命令行程序则使用命令行参数，不读取这三个 UCI 开关。

画完彩条后，进程保持运行，收到退出信号才关闭背光并释放引脚。LuCI 通过 `service.list` 查询 `hlk-display` 下的 `panel` 实例。**“运行中”表示进程存在，不能证明屏幕已经显示图像。**

## 六、板级约束

构建时选择 `ramips/mt7621` 只限制目标平台。运行时应用还会核对 `hilink,hlk-7621a-evb` 板型和 `1e000600.gpio-bank1` 控制器标签。安装插件不会修改设备树，固件需提前将 `sdhci` 引脚组复用为 GPIO。

屏幕使用外接电源，与开发板共地，BLK 只控制背光使能。仅当 JP3-12 实际连接屏幕 CS 输入时才选择 `--cs`。**JP3-12 接地时禁止将其配置为输出。** 手动验证前先停止现有显示服务，不要与原测试程序同时占用引脚。
