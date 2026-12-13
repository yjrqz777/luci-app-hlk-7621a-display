# HLK-7621A 屏幕管理

OpenWrt 24.10 本地 Feed，适用于 HLK-7621A EVB 与 V2.5 底板。通过 GPIO v2 模拟 SPI，在 ST7789V 上显示中央或全屏 RGB565 彩条。默认不启用屏幕，也不申请片选引脚。

| 软件包 | 功能 |
| --- | --- |
| `hlk-7621a-display` | C 程序、UCI 配置和 procd 服务，可独立安装 |
| `luci-app-hlk-7621a-display` | LuCI 服务状态与显示选项，依赖核心包 |
| `luci-i18n-hlk-7621a-display-zh-cn` | 可选的简体中文翻译 |

## 硬件前提

`cat /tmp/sysinfo/board_name` 应返回 `hilink,hlk-7621a-evb`。固件须将 `sdhci` 引脚组复用为 GPIO，提供 `/dev/gpiochip1`，对应标签为 `1e000600.gpio-bank1`。安装软件包不会修改设备树。不要同时运行旧的 `st7789v_test`。

| 信号 | 底板排针 | GPIO |
| --- | --- | --- |
| BLK（背光使能） | JP3-3 | 43 |
| RES | JP3-4 | 44 |
| SCK | JP3-7 | 45 |
| MOSI | JP3-10 | 46 |
| DC | JP3-9 | 47 |
| CS（可选） | JP3-12 | 48 |

屏幕使用匹配模块电压的外接电源，与开发板共地。**只有 JP3-12 实际连接屏幕 CS 输入时才启用片选。片选接地或未引出时保持关闭。**

## 本地 Feed 接入

以下命令在 WSL 的 `openwrt-24.10.8/` 根目录执行，假设本仓库与 OpenWrt 目录同级，且标准 feeds 已安装。保留已有 `feeds.conf`；若其中已有 `hlkdisplay`，先确认路径正确。

```sh
test -f feeds.conf || cp feeds.conf.default feeds.conf
grep -qE '^src-link[[:space:]]+hlkdisplay[[:space:]]' feeds.conf || \
    printf 'src-link hlkdisplay %s\n' "$(realpath ../luci-app-hlk-7621a-display)" >> feeds.conf
./scripts/feeds update hlkdisplay
./scripts/feeds install -p hlkdisplay hlk-7621a-display luci-app-hlk-7621a-display
make menuconfig
```

目标选择 `ramips/mt7621`。在 `Utilities` 和 `LuCI → Applications` 分别选中核心包和管理页面。选择 `<M>` 单独打包，选择 `<*>` 随固件安装。需要中文翻译时启用 LuCI 简体中文。

```sh
make package/feeds/hlkdisplay/hlk-7621a-display/compile V=s
make package/feeds/hlkdisplay/luci-app-hlk-7621a-display/compile V=s
find bin/packages -name '*hlk-7621a-display*.ipk'
```

## 运行验证

将编译出的 IPK 传到开发板，在 `/tmp` 中用 `opkg install` 安装核心包及可选的 LuCI 包和翻译包。启动前核对接线，只运行一种测试模式。按 `Ctrl+C` 恢复空闲电平并释放引脚。

```sh
/etc/init.d/hlk-display stop
hlk-display --no-cs          # 无独立片选，中央彩条
# hlk-display --cs --full    # 仅限 JP3-12 已接 CS，全屏彩条
```

手动测试结束后执行 `/etc/init.d/hlk-display enable` 和 `/etc/init.d/hlk-display start` 注册服务。通过 **服务 → HLK 屏幕管理** 核对片选和全屏选项，勾选启用并保存应用。服务状态表示进程是否运行，不代表屏幕已显示图像。

核心包也可单独使用。以下示例适用于无独立片选的接线，使用 JP3-12 驱动 CS 时将 `use_cs` 改为 `1`。

```sh
uci set hlk_display.main.use_cs='0'
uci set hlk_display.main.fullscreen='1'
uci set hlk_display.main.enabled='1'
uci commit hlk_display
/etc/init.d/hlk-display restart
logread -e hlk-display
```

## 源码布局

核心包 `src/` 下的 `UserApp` 处理命令行和板型检查，`UserBsp` 管理面板初始化和绘图，`UserDrv` 封装 GPIO 申请、电平设置与软件 SPI。可在 `src/` 下通过 `make CC=<交叉编译器路径>` 单独构建。LuCI 只管理 `hlk_display` 的三个选项，不直接操作 GPIO。
