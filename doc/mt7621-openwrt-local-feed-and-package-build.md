---
title: OpenWrt 本地 Feed 接入与软件包编译——以 HLK-7621A 显示插件为例
date: 2026-12-27 16:30:00
description: 以 HLK-7621A 显示插件为例，说明如何把本地 Git 仓库注册为 OpenWrt Feed，理解 feeds update 与 feeds install 的目录变化，在 menuconfig 中启用软件包并单独编译出 IPK，以及排查 Nothing to be done for 'compile' 等常见问题。
categories:
  - openwrt
top_img: /img/linux.jpg
cover: /img/linux.jpg
tags:
  - OpenWrt
  - Feed
  - 软件包
  - IPK
  - MT7621
---

## TL;DR（核心速览）

- **本地 Feed**　插件仓库根目录同时包含核心包和 LuCI 包两个目录，在 `feeds.conf` 中用 `src-link` 指向该目录，OpenWrt 就能把它当作 Feed 扫描，无须打包上传。
- **update 与 install**　`feeds update` 扫描 Feed 并建立索引和符号链接；`feeds install -p` 把指定软件包挂进 `package/feeds/`，供构建系统识别。
- **menuconfig 选中**　软件包必须在 `.config` 中选中并生成 `CONFIG_PACKAGE_xxx=y/m`，`make package/.../compile` 才会真正编译。
- **编译产物**　单独编译指定的包会先构建其依赖，最后在 `bin/packages/mipsel_24kc/` 下生成 `.ipk`。
- **常见假成功**　未选中软件包时直接执行 `compile`，日志会出现 `Nothing to be done for 'compile'`，`find` 也找不到 IPK。

<!-- more -->

## 缩写说明

| 缩写或名称 | 英文全称或含义 | 在本文中的作用 |
|---|---|---|
| Feed | Package feed | OpenWrt 的软件包来源，可以是远程 Git 仓库，也可以是本地目录。 |
| `src-link` | Local source link | `feeds.conf` 中的本地 Feed 条目，直接指向本地目录。 |
| `src-git` | Git repository source | `feeds.conf` 中指向远程 Git 仓库的条目，可附加提交号固定版本。 |
| OpenWrt | OpenWrt Project | 目标固件与软件包构建框架。 |
| menuconfig | Kconfig menu configuration | 交互式配置界面，生成和修改顶层 `.config`。 |
| `.config` | Top-level configuration | 保存目标平台、软件包开关和镜像选项的配置文件。 |
| `feeds.conf` | Feed configuration | 列出当前使用的软件包来源。 |
| `feeds.conf.default` | Default feed configuration | OpenWrt 自带的默认 Feed 列表模板。 |
| `feeds/` | Feed checkout directory | `feeds update` 后存放各 Feed 目录或符号链接的位置。 |
| `package/feeds/` | Installed feed packages | `feeds install` 后指向 Feed 内软件包的符号链接目录。 |
| IPK | `.ipk` package file | OpenWrt 在 24.10 下生成的软件包文件，由 `opkg` 安装。 |
| OPKG | OpenWrt Package Manager | 开发板上的软件包管理程序。 |
| LuCI | Lua Configuration Interface | OpenWrt 的网页管理界面，本插件用 JavaScript 视图实现。 |
| `V=s` | Verbose output | 让 `make` 输出完整编译命令，便于定位失败步骤。 |
| `-j` | Parallel jobs | 指定并行编译任务数，`$(nproc)` 为当前 CPU 核心数。 |

## 一、Feed 与软件包目录的关系

OpenWrt 把每个软件包看作一个目录：目录里有 `Makefile`，由它声明包名、版本、依赖和编译安装规则。构建系统扫描软件包时，默认只看两类位置：

```text
openwrt-24.10.8/
├── package/                     OpenWrt 自带的核心软件包
└── feeds/                       通过 feeds.conf 引入的外部软件包
```

本项目的插件仓库本身就是一个 Feed 根目录，里面并列放着两个软件包：

```text
luci-app-hlk-7621a-display/      插件仓库，同时也是 Feed 根目录
├── hlk-7621a-display/           核心包：C 程序、启动脚本和默认配置
│   └── Makefile
└── luci-app-hlk-7621a-display/  LuCI 管理包：页面、菜单、ACL 和翻译
    └── Makefile
```

这里的目录名和仓库根目录同名，容易混淆：**外层是仓库和 Feed，内层才是 LuCI 管理包。** Feed 路径必须指向仓库根目录，不能指向内层管理包目录，否则 OpenWrt 只会发现一个包，核心包 `hlk-7621a-display` 会缺失，管理包的依赖也无法满足。

## 二、在 feeds.conf 中注册本地 Feed 路径

以下命令在 WSL 的 `openwrt-24.10.8/` 根目录执行，前提是插件仓库与 OpenWrt 目录同级：

```sh
cd /home/yjrqz/hlk_7621_all_kit/hlk_7621_all_kit_new/openwrt-24.10.8
test -f feeds.conf || cp feeds.conf.default feeds.conf
grep -qE '^src-link[[:space:]]+hlkdisplay[[:space:]]' feeds.conf || \
    printf 'src-link hlkdisplay %s\n' "$(realpath ../luci-app-hlk-7621a-display)" >> feeds.conf
```

逐行说明：

| 命令 | 作用 |
|---|---|
| `cd .../openwrt-24.10.8` | 进入 OpenWrt 构建根目录，`scripts/feeds` 必须在顶层执行。 |
| `test -f feeds.conf \|\| cp feeds.conf.default feeds.conf` | 首次使用时生成 `feeds.conf`。新环境通常只有 `feeds.conf.default`。 |
| `grep -qE ... \|\| printf ... >> feeds.conf` | 检查是否已有名为 `hlkdisplay` 的本地 Feed 条目，没有才追加一行 `src-link hlkdisplay <绝对路径>`。重复执行不会产生多条记录。 |
| `realpath ../luci-app-hlk-7621a-display` | 把相对路径解析为绝对路径，避免以后切换目录时 Feed 路径失效。 |

`feeds.conf.default` 中的标准 Feed 使用 `src-git` 并附带提交号，例如：

```text
src-git packages https://git.openwrt.org/feed/packages.git^23abaa6f3b0fdfd76b570031107e5718476ff0c8
src-git luci https://git.openwrt.org/project/luci.git^cac97ed67cfbcad90db49f5f3b1245c2c4cbfae5
```

`^提交号` 用于固定 Feed 的版本，保证多人构建结果一致。本地 Feed 使用 `src-link` 后不涉及克隆和固定提交，OpenWrt 每次构建时直接读取本地仓库当前的工作区内容，所以尚未提交的源码改动也会进入构建。

## 三、扫描 Feed 与安装软件包

注册 `feeds.conf` 只是告诉 OpenWrt 去哪里找，还需要两步把包纳入构建系统。

### 1. 更新 Feed 索引

```sh
./scripts/feeds update hlkdisplay
```

这条命令只处理名为 `hlkdisplay` 的 Feed，输出大致如下：

```text
Updating feed 'hlkdisplay' from '/home/.../luci-app-hlk-7621a-display' ...
Create index file './feeds/hlkdisplay.index'
Collecting package info: done
Collecting target info: done
```

它完成两件事：

1. 在 `feeds/` 下创建符号链接 `feeds/hlkdisplay`，指向插件仓库根目录。
2. 扫描该目录下的软件包 `Makefile`，生成 `feeds/hlkdisplay.index` 等索引文件，记录包名、版本、分类和依赖。

此时执行 `ls -l feeds/hlkdisplay` 看到的应该是一个符号链接：

```text
feeds/hlkdisplay -> /home/.../luci-app-hlk-7621a-display
```

### 2. 把指定软件包挂进软件包树

```sh
./scripts/feeds install -p hlkdisplay hlk-7621a-display luci-app-hlk-7621a-display
```

`-p hlkdisplay` 指定从哪个 Feed 安装，避免与标准 Feed 中同名软件包冲突。执行后在 `package/feeds/hlkdisplay/` 下出现两个符号链接：

```text
package/feeds/hlkdisplay/
├── hlk-7621a-display -> ../../../feeds/hlkdisplay/hlk-7621a-display
└── luci-app-hlk-7621a-display -> ../../../feeds/hlkdisplay/luci-app-hlk-7621a-display
```

构建系统遍历 `package/` 时会顺着这些链接读到插件的 `Makefile`，因此 `make menuconfig` 中才会出现这两个选项，`make package/feeds/hlkdisplay/.../compile` 也才有目标。

这一步出现的无关警告可以忽略：

```text
WARNING: Makefile 'package/feeds/luci/luci-app-radicale3/Makefile' has a dependency on 'rpcd-mod-rad3-enc', which does not exist
```

它来自标准 LuCI Feed 中与本项目无关的 `luci-app-radicale3`，不影响插件的注册和编译。

## 四、在 menuconfig 中启用软件包

Feed 扫描和安装只让软件包“可被发现”，是否参与构建由顶层 `.config` 决定。执行：

```sh
make menuconfig
```

在界面中找到：

- `Utilities` → `hlk-7621a-display`，按 `M` 选为模块；
- `LuCI` → `Applications` → `luci-app-hlk-7621a-display`，按 `M` 选为模块；
- 需要中文界面时，`LuCI` → `Translations` → `luci-i18n-hlk-7621a-display-zh-cn` 也选为 `M`。

`M` 表示单独生成 IPK，不编进固件镜像；`*` 表示随固件一起打包。保存退出后，`.config` 中应出现：

```text
CONFIG_PACKAGE_hlk-7621a-display=m
CONFIG_PACKAGE_luci-app-hlk-7621a-display=m
```

不想进入交互界面时，也可以在 `.config` 末尾追加这两行再让 OpenWrt 补全配置：

```sh
printf 'CONFIG_PACKAGE_hlk-7621a-display=m\nCONFIG_PACKAGE_luci-app-hlk-7621a-display=m\n' >> .config
make defconfig
```

`make defconfig` 根据各软件包的 Kconfig 定义补齐新增选项并检查依赖关系。验证方式：

```sh
grep -E 'CONFIG_PACKAGE_(luci-app-)?hlk-7621a-display' .config
```

翻译包不需要单独写目录。`luci.mk` 会根据管理包下的 `po/` 目录自动生成 `luci-i18n-<包名>-<语言>` 目标，是否编译由 `LuCI → Translations` 的选项决定。

## 五、单独编译软件包

确认 `.config` 已选中后，再执行编译命令：

```sh
make package/feeds/hlkdisplay/hlk-7621a-display/compile V=s -j$(nproc)
make package/feeds/hlkdisplay/luci-app-hlk-7621a-display/compile V=s -j$(nproc)
```

- 路径中的 `package/feeds/hlkdisplay/` 对应上一步 `feeds install` 创建的符号链接位置。
- `V=s` 打印完整编译命令；正常时输出很多，失败时能看出是哪一步出的问题。
- 编译管理包会自动先编译它声明的依赖，例如 `luci-base`、`lua` 等，所以日志中会穿插很多其他包的构建过程。
- 只编译单个包比执行整机 `make` 快得多，适合迭代外设驱动或页面脚本。

产物位于 `bin/packages/mipsel_24kc/` 下，按 Feed 名分目录：

```sh
find bin/packages -name '*hlk-7621a-display*.ipk'
```

核心包编译完成后可见：

```text
bin/packages/mipsel_24kc/hlkdisplay/hlk-7621a-display_0.1.0-r1_mipsel_24kc.ipk
```

同时选中并编译 LuCI 管理包后，还会生成 `luci-app-hlk-7621a-display_..._all.ipk` 和可选的 `luci-i18n-hlk-7621a-display-zh-cn_..._all.ipk`。文件名中的 `mipsel_24kc` 表示目标 CPU 架构，`all` 表示与架构无关的前端和翻译资源。

## 六、构建目录中的源码来自哪里

OpenWrt 不在插件仓库里直接编译。核心包的 `Makefile` 定义了 `Build/Prepare`，先从插件目录复制源码到临时构建目录，默认规则再在该目录执行内层 `Makefile`：

```text
openwrt-24.10.8/
  → 读取 package/feeds/hlkdisplay/hlk-7621a-display/Makefile
  → Build/Prepare 复制 src/Makefile、lv_conf.h、UserApp、UserBsp、UserDrv、UserPort、lvgl
  → 进入 build_dir/target-mipsel_24kc_musl/... 编译
  → 收集 hlk-display 与 files/ 下的脚本配置
  → 打包为 bin/packages/mipsel_24kc/hlkdisplay/*.ipk
```

LuCI 管理包沿用 `luci.mk`：把 `htdocs/`、`root/` 和 `po/` 安装到镜像目录并生成 IPK。两类包的构建产物都不会写回插件仓库。

## 七、常见问题排查

### 1. 日志提示 `Nothing to be done for 'compile'`

```text
make[2]: Entering directory '.../hlk-7621a-display'
make[2]: Nothing to be done for 'compile'.
```

这不是编译成功。OpenWrt 只给 `.config` 中选中的软件包挂上 `compile` 依赖；未选中时 `compile:` 是空规则，Make 没有命令可执行。检查：

```sh
grep -E 'CONFIG_PACKAGE_(luci-app-)?hlk-7621a-display' .config
```

如果没有任何 `=m` 或 `=y` 输出，回到第四节启用软件包，然后重新执行 `make defconfig`，并注意日志开头的提示：

```text
WARNING: your configuration is out of sync. Please run make menuconfig, oldconfig or defconfig!
```

### 2. `find bin/packages` 找不到 IPK

按以下顺序核对：

1. `feeds.conf` 中是否有指向仓库根目录的 `src-link hlkdisplay` 条目；
2. `feeds/hlkdisplay` 和 `package/feeds/hlkdisplay/*` 符号链接是否存在，目录是否有效；
3. `.config` 中是否选中对应软件包；
4. 编译命令是否真的执行到打包阶段，而不是在准备或配置阶段提前结束。

### 3. 改了源码后重新编译

`Build/Prepare` 会检测插件源文件的变化并重新复制，一般直接再次执行 `compile` 即可。切换目标平台、修改编译参数或怀疑旧目标文件残留时，先清掉单独软件包的构建状态再编译：

```sh
make package/feeds/hlkdisplay/hlk-7621a-display/clean
```

### 4. 开发板安装顺序

将 IPK 传到开发板 `/tmp` 后使用 `opkg` 安装。LuCI 管理包声明了 `+hlk-7621a-display` 依赖，因此先安装核心包，再安装管理包和可选的翻译包：

```sh
opkg install /tmp/hlk-7621a-display_0.1.0-r1_mipsel_24kc.ipk
opkg install /tmp/luci-app-hlk-7621a-display_0.1.0-r1_all.ipk
```

`opkg` 默认使用设备上已有的配置文件，升级或重新安装核心包不会改写 `/etc/config/hlk_display` 中的现有设置。

## 八、命令速查

```sh
# 1. 注册本地 Feed（只做一次）
test -f feeds.conf || cp feeds.conf.default feeds.conf
grep -qE '^src-link[[:space:]]+hlkdisplay[[:space:]]' feeds.conf || \
    printf 'src-link hlkdisplay %s\n' "$(realpath ../luci-app-hlk-7621a-display)" >> feeds.conf

# 2. 扫描并安装 Feed 中的软件包
./scripts/feeds update hlkdisplay
./scripts/feeds install -p hlkdisplay hlk-7621a-display luci-app-hlk-7621a-display

# 3. 启用软件包
make menuconfig
make defconfig

# 4. 单独编译软件包
make package/feeds/hlkdisplay/hlk-7621a-display/compile V=s -j$(nproc)
make package/feeds/hlkdisplay/luci-app-hlk-7621a-display/compile V=s -j$(nproc)

# 5. 查找生成的 IPK
find bin/packages -name '*hlk-7621a-display*.ipk'
```

## 参考资料

- [OpenWrt 文档：Feeds](https://openwrt.org/docs/guide-developer/feeds)
- [OpenWrt 文档：构建系统使用](https://openwrt.org/docs/guide-developer/toolchain/use-buildsystem)
- [OpenWrt 文档：软件包 Makefile 编写](https://openwrt.org/docs/guide-developer/packages)
- [OpenWrt 文档：opkg 软件包管理](https://openwrt.org/docs/guide-user/additional-software/opkg)
