---
title: MT7621 OpenWrt 外设接入——显示插件的 Makefile 与 LVGL 增量编译
date: 2026-12-14 21:19:10
description: 以 HLK-7621A 显示插件为例，从一条编译命令追踪 LVGL 源码的查找、目标文件的生成与头文件依赖的更新，并区分本地构建和 OpenWrt 软件包构建的入口。
categories:
  - openwrt
top_img: /img/linux.jpg
cover: /img/linux.jpg
tags:
  - MT7621
  - OpenWrt
  - 外设接入
  - Makefile
  - GNU Make
  - LVGL
  - ST7789V
---

**开源地址**　[yjrqz777/luci-app-hlk-7621a-display](https://github.com/yjrqz777/luci-app-hlk-7621a-display)

## TL;DR（核心速览）

- **构建入口**　在核心包目录执行 `make -C src -n`，查看显示程序的编译命令。外层 `Makefile` 由 OpenWrt 调用，负责准备源码和安装程序。
- **源码定位**　LVGL 清单里只有 `lv_obj.c` 这个文件名。Make 通过 `VPATH` 找到 `./lvgl/src/core/lv_obj.c`，再用 `$<` 把找到的路径传给编译器。
- **增量编译**　`.o` 保存上次编译的结果，`.d` 记录该结果依赖的源文件和头文件。只修改显示回调时，可以复用未受影响的 LVGL 目标文件。

<!-- more -->

## 缩写说明

| 缩写或名称 | 英文全称或含义 | 在本文中的作用 |
|---|---|---|
| TL;DR | Too Long; Didn't Read | 核心速览。 |
| GNU | GNU's Not Unix | GNU Make 是本文使用的构建工具。 |
| GCC | GNU Compiler Collection | 编译器集合，本文通过 `gcc` 编译和链接 C 程序。 |
| LVGL | Light and Versatile Graphics Library | 显示插件使用的图形库，本文以 8.4.0 版为例。 |
| App / BSP / Drv | Application / Board Support Package / Driver | 应用层、板级支持层和驱动层；`UserPort` 是图形库的移植层。 |
| `CC` / `CPPFLAGS` | C Compiler / C Preprocessor Flags | C 编译器和预处理参数。这里的 `CPP` 指 C 预处理器。 |
| `CFLAGS` | C Compiler Flags | C 编译选项，例如优化等级和警告选项。 |
| `LDFLAGS` / `LDLIBS` | Linker Flags / Linker Libraries | 链接选项和需要链接的库。 |
| `CSRCS` / `VPATH` | C Source Files / Virtual Path | LVGL 汇总的 C 源文件清单和 Make 的文件搜索路径。 |
| `DIR` / `INCLUDES` | Directory / Include Paths | 目录和头文件搜索路径，后者是本工程自定义的参数列表。 |
| `DEPS` / `RM` | Dependencies / Remove | 依赖文件列表和 Make 提供的删除命令。 |
| `TOPDIR` / `INCLUDE_DIR` | Top-level Directory / Include Directory | OpenWrt 源码根目录和公共构建规则目录。 |
| `PKG_BUILD_DIR` / `CP` | Package Build Directory / Copy | 软件包构建目录和复制文件的命令。 |
| `.mk` / `.o` / `.d` | Makefile Fragment / Object File / Dependency File | 构建规则片段、可重定位目标文件和依赖文件。 |

## 一、两层 Makefile 的构建入口

显示插件的核心包名是 `hlk-7621a-display`，最终运行的程序名是 `hlk-display`。下面只列出与构建该程序有关的文件。除特别说明外，命令都从**核心包目录**执行。

```text
luci-app-hlk-7621a-display/       插件仓库
└── hlk-7621a-display/            核心包，本文命令的起点
    ├── Makefile                  外层：OpenWrt 软件包规则
    ├── files/                    配置文件和启动脚本
    └── src/
        ├── Makefile              内层：构建 hlk-display
        ├── UserApp/              应用入口
        ├── UserBsp/              ST7789V 面板控制
        ├── UserDrv/              底层通信
        ├── UserPort/             LVGL 显示接口
        ├── lv_conf.h             LVGL 功能配置
        └── lvgl/
            ├── lvgl.mk           LVGL 源码清单入口
            └── src/              图形库源码
```

在核心包根目录直接执行 `make -n`，可能在尚未输出任何编译命令时就遇到以下错误：

```text
Makefile:8: /package.mk: No such file or directory
make: *** No rule to make target '/package.mk'.  Stop.
```

外层文件引用了 `$(TOPDIR)/rules.mk` 和 `$(INCLUDE_DIR)/package.mk`。脱离 OpenWrt 的构建环境后，`INCLUDE_DIR` 没有值，第二条路径就展开成了 `/package.mk`。此时应切换构建入口，无须在系统根目录补一个文件。

```sh
make -C src -n
```

`-C src` 表示先进入 `src/` 再读取 Makefile。`-n` 表示预览需要执行的命令。Make 仍然要解析 `include`、展开变量并计算依赖，因此它能发现缺失的 `.mk`，却不会替编译器检查 C 语法。解析期间的 `$(shell ...)` 仍可执行，递归调用 Make 的命令也有例外。

## 二、独立编译与链接

早期彩条测试只需要三个 C 文件。将它们放在同一条命令里很方便，但每次重新执行这条命令，编译器都要重新处理全部源文件。引入 LVGL 后，显示回调只改一行，也会连带重编图形库。

以 `UserApp/user_display.c` 为例，GCC 处理一个 C 文件时经历以下阶段：

```text
user_display.c  →  预处理  →  user_display.i
                →  编译    →  user_display.s
                →  汇编    →  user_display.o

user_display.o + bsp_st7789v.o + 其他目标文件  →  链接  →  hlk-display
```

`.i` 和 `.s` 分别表示预处理后的源码和汇编代码，普通构建不需要把它们单独保存。`user_display.c` 调用了 `BspSt7789vRun()`。编译时，头文件提供函数声明，生成的 `user_display.o` 保留对这个函数的引用。链接时，链接器在 `bsp_st7789v.o` 中找到对应的定义，将多个目标文件组成可执行程序。

**增量编译的前提是保留每个编译单元的结果。** 如果只修改 `UserPort/lv_port_disp.c`，且其他依赖都没有变化，Make 只需重新生成 `lv_port_disp.o`，再把它和已有的目标文件重新链接。

## 三、源文件清单与目录搜索

### 1. 项目源码与头文件目录

```makefile
TARGET := hlk-display
USER_DIRS := UserApp UserBsp UserDrv UserPort
USER_SOURCES := $(foreach dir,$(USER_DIRS),$(wildcard $(dir)/*.c))
INCLUDES := -I. -Ilvgl $(addprefix -I,$(USER_DIRS))
```

`:=` 在赋值时立即展开右侧内容，`=` 通常在引用变量时才展开，`+=` 向已有变量追加内容。这里先定义目录，再根据目录生成两份用途不同的列表。

| 表达式 | 展开过程 |
|---|---|
| `$(foreach dir,$(USER_DIRS),...)` | 依次把四个目录名赋给临时变量 `dir`。 |
| `$(wildcard $(dir)/*.c)` | 查找当前目录直接包含的 C 文件，不递归子目录。 |
| `$(addprefix -I,$(USER_DIRS))` | 生成 `-IUserApp -IUserBsp -IUserDrv -IUserPort`。 |

例如，新建 `UserPort/lv_port_indev.c` 后，下次读取 Makefile 就能找到它。如果文件放在 `UserPort/input/` 中，则需要再把该子目录纳入扫描范围。`-I.` 和 `-Ilvgl` 分别让编译器能从 `src/` 和 `src/lvgl/` 查找头文件。

### 2. LVGL 的模块清单

LVGL 8.4.0 已经提供了 `lvgl.mk`。主 Makefile 先定义图形库所在的父目录和目录名，再引入它。`include` 在当前位置读取另一个文件，后续规则可以直接引用其中定义的变量。

```makefile
LVGL_DIR := .
LVGL_DIR_NAME := lvgl
include $(LVGL_DIR)/$(LVGL_DIR_NAME)/lvgl.mk

LVGL_SOURCES := $(filter-out ./lvgl/demos/% ./lvgl/examples/%,$(CSRCS))
SOURCES := $(USER_SOURCES) $(LVGL_SOURCES)
```

`lvgl.mk` 继续读取各模块的 `.mk`。例如，`lvgl/src/core/lv_core.mk` 将 `lv_obj.c` 加入 `CSRCS`，同时把 `./lvgl/src/core` 加入 `VPATH`。这解释了清单里只有文件名、编译命令里却出现了完整相对路径的原因。

| 查找过程 | 执行者 | 典型输入 | 结果 |
|---|---|---|---|
| 查找规则的依赖文件 | Make | `VPATH` 和 `lv_obj.c` | `./lvgl/src/core/lv_obj.c` |
| 查找源码包含的头文件 | C 预处理器 | `-IUserBsp` 和 `#include "bsp_st7789v.h"` | `UserBsp/bsp_st7789v.h` |

直接把 `$(CSRCS)` 原样交给编译器，会绕过 Make 的目录搜索。逐个构建目标文件时，Make 能把找到的实际路径传给编译器。

### 3. 演示程序与示例的选择

`filter-out` 从清单中去掉匹配指定模式的词。保留全部演示和示例时，只需把上面的 `LVGL_SOURCES` 赋值替换为 `LVGL_SOURCES := $(CSRCS)`，位置仍在 `include` 之后、`SOURCES := ...` 之前。

| 本项目的源码选择 | LVGL 文件数 | 自有文件数 | 合计 |
|---|---:|---:|---:|
| 官方清单排除 `demos/` 和 `examples/` | 188 | 4 | 192 |
| 官方清单保留全部内容 | 422 | 4 | 426 |
| 直接递归扫描 `lvgl/src/` | 192 | 4 | 196 |

直接扫描的写法是：

```makefile
LVGL_SOURCES := $(sort $(shell find lvgl/src -type f -name '*.c'))
```

`shell` 获取 `find` 递归查找的结果，`sort` 再按名称排序并去重。两种方法选其一即可，不应把两份清单直接相加。

表中数字对应本项目的 LVGL 8.4.0 源码。官方清单中有 63 个演示文件和 171 个示例文件。直接扫描 `lvgl/src/` 会额外找到两个瑞萨平台绘图文件和两个模板文件，因此不等于过滤后的官方清单。

**进入编译清单与启用功能是两个独立条件。** 例如，保留演示源码后，还需在 `lv_conf.h` 中设置 `LV_USE_DEMO_WIDGETS` 为 `1`，并在程序初始化后调用相应入口。只打开配置宏不会把已过滤的源文件补回清单。

## 四、目标文件与模式规则

### 1. 从文件清单生成目标名称

```makefile
OBJECTS := $(patsubst %.c,.build/%.o,$(SOURCES))
DEPS := $(OBJECTS:.o=.d)
```

`patsubst` 对列表中的每个文件名执行模式替换。`%` 保留匹配到的部分，`$(OBJECTS:.o=.d)` 则把每个目标名称末尾的 `.o` 换成 `.d`。这两行只计算文件名，不会创建目录或文件。

| `SOURCES` 中的名称 | `OBJECTS` 中的名称 | `DEPS` 中的名称 |
|---|---|---|
| `UserApp/user_display.c` | `.build/UserApp/user_display.o` | `.build/UserApp/user_display.d` |
| `UserPort/lv_port_disp.c` | `.build/UserPort/lv_port_disp.o` | `.build/UserPort/lv_port_disp.d` |
| `lv_obj.c` | `.build/lv_obj.o` | `.build/lv_obj.d` |

最后一行没有 `core/`，因为替换时使用的是清单中的名字。`VPATH` 稍后才参与依赖查找，不会为目标文件补上源码目录。如果两个模块都只提供相同的文件名，就会映射到同一个目标，必须先区分路径。

可以在定义 `OBJECTS` 后统计清单长度。`words` 统计以空白分隔的条目，`info` 在 Make 读取文件时打印结果。因此即使所有目标都是最新的，以下两行仍会输出清单数量，而不是本次需要重编的数量。

```makefile
$(info TOTAL_COUNT  = $(words $(SOURCES)))
$(info OBJECT_COUNT = $(words $(OBJECTS)))
```

### 2. 编译规则的展开

Make 的基本规则由目标、依赖和命令组成。下面这条模式规则描述了所有 `.o` 的生成方式。命令行首使用制表符，续行反斜杠后不留空格。

```makefile
.build/%.o: %.c Makefile
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(INCLUDES) $(CFLAGS) \
		-std=gnu11 -Wall -Wextra -MMD -MP \
		-c $< -o $@
```

以目标 `.build/lv_obj.o` 为例，`%` 匹配 `lv_obj`，第一个依赖因此是 `lv_obj.c`。Make 在当前目录找不到它时，通过 `VPATH` 找到源码。另一个依赖是 `Makefile` 本身，因此修改本文件中的编译选项后，旧目标也会失效。

| 自动变量 | 含义 | 本次编译中的值 |
|---|---|---|
| `$@` | 当前目标文件 | `.build/lv_obj.o` |
| `$(@D)` | 当前目标所在目录 | `.build` |
| `$<` | 第一个依赖，这里是 Make 找到的源文件 | `./lvgl/src/core/lv_obj.c` |
| `$^` | 去重后的所有普通依赖 | 此处包括源文件和 `Makefile`，还可能有头文件。 |

省略头文件路径和警告选项后，实际命令可以简化为：

```sh
mkdir -p .build
cc -MMD -MP -c ./lvgl/src/core/lv_obj.c -o .build/lv_obj.o
```

`@` 放在命令开头时只抑制正常构建中的命令回显；`$@` 才表示目标文件。`mkdir -p` 负责建立输出目录，`-c` 表示编译到目标文件为止，`-o` 指定输出路径。这里使用 `$<` 而非 `$^`，避免把 Makefile 和头文件也当作编译输入。

### 3. 默认目标与链接规则

以下规则在完整文件中位于编译模式规则之前：

```makefile
.PHONY: all clean
all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS)
```

`all` 是默认入口，依赖 `hlk-display`；`hlk-display` 又依赖全部 `.o`。Make 从目标向下查找依赖，先更新过期的目标文件，再执行一次链接。此时 `$@` 是 `hlk-display`，`$^` 是全部参与链接的目标文件。库参数放在引用它们的目标文件之后。

```text
all
└── hlk-display
    ├── .build/UserApp/user_display.o  ← UserApp/user_display.c
    ├── .build/UserPort/lv_port_disp.o ← UserPort/lv_port_disp.c
    ├── .build/lv_obj.o                ← ./lvgl/src/core/lv_obj.c
    └── 其余目标文件
```

`.PHONY` 声明 `all` 和 `clean` 是伪目标，避免同名文件干扰命令。`hlk-display` 和各个 `.o` 是实际文件，需要保留时间戳判断，不能一起声明成伪目标。

## 五、头文件依赖与增量编译

### 1. 编译器生成依赖文件

仅有 `.build/%.o: %.c Makefile` 时，Make 不知道 C 文件中有哪些 `#include`。例如，`user_display.c` 直接包含 `User_global.h`，而 `User_global.h` 又包含 `user_config.h`。只修改 `user_config.h`，也可能改变最终生成的机器指令。

编译命令中的 `-MMD` 让 GCC 在生成目标文件的同时记录非系统头文件依赖。在本例中，`-o .build/UserApp/user_display.o` 对应的依赖文件是 `.build/UserApp/user_display.d`，其内容可简化为：

```makefile
.build/UserApp/user_display.o: UserApp/user_display.c \
    UserApp/User_global.h UserApp/user_config.h UserBsp/bsp_st7789v.h

UserApp/User_global.h:
UserApp/user_config.h:
UserBsp/bsp_st7789v.h:
```

最后三条空规则来自 `-MP`。头文件被重命名且源码已经同步修改后，旧的 `.d` 仍可能提到原文件名。这些空规则允许 Make 继续尝试重新编译。如果源码仍然引用不存在的头文件，编译器依旧会报错。

### 2. Make 读取依赖文件

内层 Makefile 的末尾是清理规则和一条包含指令：

```makefile
clean:
	$(RM) -r .build
	$(RM) $(TARGET)

-include $(DEPS)
```

`-include` 前面没有制表符，它不是 `clean` 的命令。它与引入 `lvgl.mk` 的 `include` 一样，在 Make 解析文件时生效。区别在于：首次构建时 `.d` 尚不存在，使用 `-include` 允许 Make 在无法生成这些包含文件时继续处理。图形库清单是必要输入，仍应使用普通 `include`。

后续构建时，Make 将 `.d` 中的头文件依赖和原来的编译规则合并。假设上次已成功构建且没有其他变化，预期结果如下：

| 变化 | 需要更新的文件 |
|---|---|
| 没有文件变化 | 复用现有结果，不重新编译或链接。 |
| 只修改 `UserPort/lv_port_disp.c` | 重新生成 `lv_port_disp.o` 和对应的 `.d`，再链接程序。 |
| 只修改 `UserBsp/bsp_st7789v.h` | 重新编译依赖它的源文件，包括应用入口和面板实现，再链接程序。 |
| 修改 `lv_conf.h` | 更新依赖该配置的编译单元，可能涉及图形库的大部分源码。 |
| 修改 `src/Makefile` | 本例中每个目标文件都依赖它，因此会全部重新编译。 |

**文件依赖不能自动记录编译命令的变化。** 只在命令行切换 `CC` 或 `CFLAGS`，不会改变 Makefile 的修改时间。切换工具链、改变源码清单或更换构建参数时，应使用独立的输出目录，或先清理旧产物。

## 六、编译参数与 OpenWrt 软件包构建

### 1. 变量来源

内层 Makefile 使用了 `$(CC)` 和 `$(CPPFLAGS)`，却没有显式为它们赋值。GNU Make 通常为 `CC` 提供默认值 `cc`，而未定义的 `CPPFLAGS` 展开为空。可以在内层文件中临时加入以下两行，直接检查值和来源：

```makefile
$(info CC = $(CC), origin = $(origin CC))
$(info CPPFLAGS = $(CPPFLAGS), origin = $(origin CPPFLAGS))
```

```sh
make -C src -n
make -C src -n CC=gcc CPPFLAGS='-DTEST=1'
```

`origin` 返回 `default` 表示内置默认值，`undefined` 表示未定义，`environment` 表示来自环境，`file` 表示来自 Makefile，`command line` 表示来自命令行。第二条命令显式传入两个变量，可用于与第一条命令对照。

### 2. 交叉编译参数的传递

在 OpenWrt 24.10.8 中，`rules.mk` 定义 `TARGET_CC`，并通过 `TARGET_CONFIGURE_OPTS` 传入 `CC`。`include/package-defaults.mk` 的默认编译规则进入软件包构建目录，再调用内层 Makefile。该版本会把目标平台的预处理参数一并放入 `CFLAGS`，因此不能只凭 `CPPFLAGS` 为空判断参数丢失。

```text
OpenWrt 根目录
  → rules.mk                         选择目标工具链
  → 核心包 Makefile 的 Build/Prepare  准备源码
  → Build/Compile/Default            进入软件包构建目录并传入参数
  → 内层 Makefile                    编译并链接 hlk-display
  → 核心包安装规则                    安装到 /usr/bin/hlk-display
```

### 3. 构建目录中的源码边界

当前外层 `Build/Prepare` 只复制内层 Makefile、`UserApp`、`UserBsp` 和 `UserDrv`。源码树中存在 `lvgl.mk`，并不代表 OpenWrt 的构建目录中也存在。接入 LVGL 后，准备阶段还需带上 `UserPort`、`lv_conf.h` 和 `lvgl`。以下是**配套调整示例**，不是现有外层规则的原文：

```makefile
define Build/Prepare
	$(INSTALL_DIR) $(PKG_BUILD_DIR)
	$(CP) ./src/Makefile ./src/lv_conf.h \
		./src/UserApp ./src/UserBsp ./src/UserDrv ./src/UserPort \
		./src/lvgl $(PKG_BUILD_DIR)/
endef
```

即使内层过滤了演示和示例，`lvgl.mk` 仍会先读取 `demos/lv_demos.mk` 和 `examples/lv_examples.mk`。仅复制 `lvgl/src/` 会缺少清单文件。上面的写法保留图形库目录，同时不复制本地生成的 `.build/` 或 `hlk-display`，避免混入主机产物。

## 七、构建规则的验证

### 1. 独立预览一个目标

在核心包目录执行以下命令，只观察 `lv_obj.o` 的生成过程。`-B` 将指定目标视为需要更新，`-n` 则只预览本例的编译命令。

```sh
make -C src -Bn .build/lv_obj.o
```

输出中应包含以下参数，分别对应 `$<` 和 `$@`：

```text
-c ./lvgl/src/core/lv_obj.c -o .build/lv_obj.o
```

### 2. 两种清单的对照

```sh
make -C src -Bn | grep -c -- '-o \.build/.*\.o$'
make -C src -Bn 'LVGL_SOURCES=$(CSRCS)' | grep -c -- '-o \.build/.*\.o$'
```

本例预览结果依次为 `192` 和 `426`。第二条命令用单引号保留 `$(CSRCS)`，让 Make 在读取清单后展开它，而不是让 Shell 把它当成命令替换。统计匹配的是目标文件输出路径，避免多行命令中 `-c` 前的制表符影响结果。

### 3. 头文件变化的模拟

完成一次真实构建并生成 `.d` 后，可以在不修改文件时间戳的情况下，预览修改一个头文件所产生的影响：

```sh
cat src/.build/UserApp/user_display.d
make -C src -n -W UserBsp/bsp_st7789v.h
```

`-W` 让 Make 假定指定文件刚刚更新。此时不要再加 `-B`，否则所有目标都会进入重建计划，无法观察头文件的实际影响范围。

**预览验证的是构建规则，不是编译结果。** 即使 Make 能正确定位 `UserPort/lv_port_disp.c`，它也不会在预览阶段发现源码仍引用旧模板名 `lv_port_disp_template.h`。编译通过、目标平台链接成功和实板显示正常，需要分别验证。

## 参考资料

- [GNU Make 使用手册](https://www.gnu.org/software/make/manual/make.html)
- [GCC 预处理选项与依赖文件](https://gcc.gnu.org/onlinedocs/gcc/Preprocessor-Options.html)
- [LVGL 8.4.0 源码清单](https://github.com/lvgl/lvgl/blob/v8.4.0/lvgl.mk)
- [OpenWrt 24.10.8 软件包默认规则](https://github.com/openwrt/openwrt/blob/v24.10.8/include/package-defaults.mk)
