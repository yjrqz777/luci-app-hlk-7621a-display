---
title: GNU Make 学习总结——从依赖规则到增量编译
date: 2026-12-14 21:19:10
description: 总结 GNU Make 的基本模型、变量与函数、模式规则、自动变量、头文件依赖生成和调试方法，并说明阅读真实项目 Makefile 的常见结构。
categories:
  - 构建工具
top_img: /img/linux.jpg
cover: /img/linux.jpg
tags:
  - Makefile
  - GNU Make
  - 编译
  - 增量编译
---

## TL;DR（核心速览）

- **依赖驱动**　Make 读取 Makefile，从默认目标出发建立依赖树，只对过期的目标执行命令。
- **规则与模式**　目标、依赖和命令组成规则；模式规则配合自动变量把一类源文件映射成目标文件。
- **变量与函数**　`:=`、`=`、`+=` 控制展开时机，`wildcard`、`foreach`、`patsubst`、`filter-out` 等函数通常用来生成文件清单。
- **增量编译**　`-MMD -MP` 在编译时生成 `.d` 依赖文件，`-include` 把它们读回 Make，头文件变化才能触发重编。
- **调试验证**　`make -n`、`-B`、`-W`、`$(info)`、`$(origin)` 可以查看规则、变量来源和重建范围。

<!-- more -->

## 缩写说明

| 缩写或名称 | 英文全称或含义 | 在本文中的作用 |
|---|---|---|
| GNU | GNU's Not Unix | GNU Make 是本文使用的构建工具。 |
| GCC | GNU Compiler Collection | 编译器集合，本文通过 `gcc` 编译和链接 C 程序。 |
| `CC` | C Compiler | C 编译器命令，默认通常为 `cc`。 |
| `CPPFLAGS` | C Preprocessor Flags | C 预处理参数，例如头文件目录和宏定义。 |
| `CFLAGS` | C Compiler Flags | C 编译选项，例如标准版本、优化等级和警告选项。 |
| `LDFLAGS` / `LDLIBS` | Linker Flags / Linker Libraries | 链接选项和需要链接的库。 |
| `VPATH` | Virtual Path | Make 查找依赖文件时使用的搜索路径。 |
| `DEPS` | Dependencies | 依赖文件列表，通常由 `.o` 名称推导出 `.d` 名称。 |
| `RM` | Remove | Make 内置的命令变量，默认值为 `rm -f`。 |
| `.mk` / `.o` / `.d` | Makefile Fragment / Object File / Dependency File | 被包含的规则片段、可重定位目标文件和依赖文件。 |

## 一、Make 的工作模型

Makefile 的基本单位是规则，由目标、依赖和命令三部分组成。命令行的行首必须是制表符，不能用空格代替。

```makefile
app: main.o math.o
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)
```

执行 `make` 时，Make 先确定默认目标（通常是文件中第一条规则的目标），沿依赖关系向下展开，再自底向上更新：依赖不存在或比目标新时执行对应命令，否则跳过。这正是增量编译的由来。

### 1. 从一条命令到分步编译

小型程序只有几个 C 文件时，用一条命令直接编译很方便：

```sh
gcc main.c math.c -o app
```

但每次执行都要重新处理所有源文件。GCC 处理单个 C 文件会经历以下阶段：

```text
main.c  →  预处理  →  main.i
        →  编译    →  main.s
        →  汇编    →  main.o

main.o + math.o + 其他目标文件  →  链接  →  app
```

`.i` 和 `.s` 一般不需要保存。保留每个编译单元生成的 `.o`，修改一个 `.c` 时只需重编对应的 `.o` 再重新链接，其他目标文件可以复用。

### 2. 伪目标

`.PHONY` 把目标声明为伪目标，Make 不再检查同名文件是否存在或更新时间，每次都执行命令。`all`、`clean`、`install` 这类入口通常声明为伪目标；真正的产物文件不能声明成伪目标，否则会失去时间戳判断。

```makefile
.PHONY: all clean
all: app
clean:
	$(RM) *.o app
```

## 二、变量与函数

### 1. 赋值方式与展开时机

| 写法 | 含义 |
|---|---|
| `=` | 递归展开，引用变量时才计算右侧内容。 |
| `:=` | 立即展开，赋值时就计算右侧内容。 |
| `?=` | 仅在变量尚未定义时赋值。 |
| `+=` | 向已有变量追加内容，展开时机跟随变量原来的类型。 |
| `!=` | 执行 Shell 命令并把输出赋给变量。 |

`:=` 与 `=` 的差异会影响引用其他变量的结果。需要保存当前值的快照时使用 `:=`，需要用到时再展开时使用 `=`。

变量也可以由命令行或环境提供：

```sh
make CC=clang CFLAGS='-O2 -g'
```

命令行变量优先级最高，会覆盖 Makefile 中的普通赋值；`override` 可以让 Makefile 中的赋值重新生效。变量来源可以用 `$(origin 变量名)` 查看，常见返回值为 `undefined`、`default`、`environment`、`file` 和 `command line`。

### 2. 常用文本函数

```makefile
SRC_DIRS := src lib
SOURCES := $(foreach dir,$(SRC_DIRS),$(wildcard $(dir)/*.c))
INCLUDES := -I. $(addprefix -I,$(SRC_DIRS))
```

| 函数 | 作用 |
|---|---|
| `$(wildcard 模式)` | 查找匹配当前文件系统的文件，只匹配指定目录，不递归子目录。 |
| `$(foreach 变量,列表,表达式)` | 依次把列表中的词赋给临时变量并展开表达式。 |
| `$(addprefix 前缀,列表)` | 给列表中的每个词加上前缀。 |
| `$(patsubst 模式,替换,列表)` | 按模式替换列表中的每个词，`%` 保留匹配到的部分。 |
| `$(filter 模式,列表)` | 只保留匹配模式的词。 |
| `$(filter-out 模式,列表)` | 去掉匹配模式的词。 |
| `$(sort 列表)` | 排序并去重。 |
| `$(words 列表)` | 统计以空白分隔的词数。 |
| `$(shell 命令)` | 执行 Shell 命令并获取输出。 |

`$(shell ...)` 在 Make 读取 Makefile 时执行，适合做简单的目录扫描，例如 `$(sort $(shell find src -type f -name '*.c'))`。但 `find` 的结果依赖当前文件系统，且会递归进入所有子目录；手工列目录配合 `wildcard` 更可控。

用 `info` 或 `warning` 可以在解析阶段打印变量值，`error` 则直接终止构建：

```makefile
$(info SOURCE_COUNT = $(words $(SOURCES)))
```

这些函数在 Make 解析 Makefile 时求值，因此即使所有目标都是最新的，信息仍会输出。

## 三、模式规则与自动变量

### 1. 从源文件清单推导目标名称

```makefile
OBJECTS := $(patsubst %.c,build/%.o,$(SOURCES))
DEPS := $(OBJECTS:.o=.d)
```

`$(OBJECTS:.o=.d)` 是替换引用的简写，把每个目标名称末尾的 `.o` 换成 `.d`。这两行只计算文件名，不创建目录或文件。由于源文件路径不同，`src/main.c` 会映射到 `build/src/main.o`，需要确保输出目录存在，或保证清单中每个名称唯一。

### 2. 模式规则

模式规则用 `%` 描述一类目标的生成方式：

```makefile
build/%.o: %.c Makefile
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(INCLUDES) $(CFLAGS) \
		-std=gnu11 -Wall -Wextra -MMD -MP \
		-c $< -o $@
```

目标 `build/src/main.o` 中 `%` 匹配 `src/main`，第一个依赖因此是 `src/main.c`。把 `Makefile` 也写成依赖，修改编译选项或规则后所有目标都会失效。命令行的 `@` 只抑制正常构建时的命令回显，不改变命令本身；`mkdir -p` 建立输出目录，`-c` 表示只编译到目标文件，`-o` 指定输出路径。

| 自动变量 | 含义 |
|---|---|
| `$@` | 当前目标文件。 |
| `$<` | 第一个普通依赖。 |
| `$^` | 去重后的所有普通依赖。 |
| `$?` | 比目标新的所有依赖。 |
| `$*` | 模式规则中 `%` 匹配到的部分。 |
| `$(@D)` / `$(@F)` | 目标所在目录和目标文件名。 |

编译规则使用 `$<` 而不是 `$^`，避免把 `Makefile` 等非源码依赖也传给编译器。链接规则则正好相反：

```makefile
app: $(OBJECTS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS)
```

此时 `$@` 是 `app`，`$^` 是全部目标文件，库参数写在引用它们的目标文件之后。

### 3. VPATH 与目录搜索

`VPATH` 让 Make 在列出的目录中查找依赖文件，但不改变目标名称。例如：

```makefile
VPATH := src:lib
```

目标 `build/main.o` 依赖 `main.c`，当前目录没有 `main.c` 时，Make 会依次查找 `src/main.c`、`lib/main.c`，并把找到的路径存入 `$<`。需要注意两点：

- `VPATH` 只影响 Make 的依赖查找，不影响目标文件的命名，也不能代替编译器的 `-I` 头文件搜索路径。
- 如果多个目录都有同名文件，Make 只会采用找到的第一个，可能导致目标映射碰撞；此时应保留相对路径区分。

## 四、依赖跟踪与增量编译

### 1. 编译器生成依赖文件

只写 `build/%.o: %.c` 时，Make 并不知道源文件中包含哪些头文件。修改被包含的 `.h` 后，如果源文件本身没变，对应的目标文件不会重编，产物可能与源码不一致。

编译选项中的 `-MMD` 让 GCC 在生成目标文件的同时记录非系统头文件依赖，`-MP` 额外为每个头文件生成空规则。以 `main.c` 包含 `config.h` 为例，生成的 `.d` 文件内容类似：

```makefile
build/main.o: src/main.c src/config.h

src/config.h:
```

空规则的作用是：当头文件被删除或重命名且源码已同步修改时，旧的 `.d` 仍可能提到它，Make 不会因为找不到该依赖而直接失败，而是继续尝试重新编译；如果源码仍然引用缺失的头文件，编译器会给出明确错误。

### 2. 读取依赖文件

在 Makefile 末尾写入：

```makefile
-include $(DEPS)
```

`-include` 与 `include` 一样在解析阶段读取文件，区别是文件不存在时不报错。首次构建时 `.d` 尚未生成，因此必须使用 `-include`。后续构建中，Make 会把 `.d` 里的头文件依赖与原有规则合并，得到完整的依赖图。

| 变化 | 需要更新的文件 |
|---|---|
| 没有文件变化 | 复用现有结果，不重新编译或链接。 |
| 只修改某个 `.c` | 重新生成对应的目标文件和 `.d`，再重新链接。 |
| 只修改某个 `.h` | 重新编译所有直接或间接包含它的编译单元，再重新链接。 |
| 修改 Makefile | 依赖 Makefile 的目标全部重编（前提是规则里显式写了该依赖）。 |

**时间戳无法记录编译命令的变化。** 只在命令行切换 `CC` 或 `CFLAGS` 不会改变任何文件的时间戳，Make 会认为目标仍然最新。切换工具链、改变编译参数或修改构建选项时，应使用独立的输出目录，或先执行清理。

## 五、阅读真实项目的 Makefile

真实项目通常由多个文件组成，常见结构如下：

```text
project/
├── Makefile            顶层入口：默认目标、变量定义、包含其他片段
├── mk/
│   └── modules.mk      模块清单：定义源文件列表与搜索路径
└── src/
    └── main.c
```

阅读时可以先回答几个问题：

1. **默认目标是什么**：第一条非模式规则的目标，或显式设置的 `.DEFAULT_GOAL`。
2. **变量从哪里来**：Makefile 赋值、`?=` 默认值、环境变量还是命令行覆盖；用 `$(origin)` 确认。
3. **包含了哪些片段**：`include` 的位置决定变量生效顺序，被包含文件可以继续定义变量和规则。
4. **模式规则如何匹配**：关注 `%`、`VPATH` 和自动变量，确定某个源文件实际变成哪个目标。
5. **增量依赖是否完整**：是否生成并读取 `.d`，是否把 Makefile 本身作为依赖。
6. **清理与并行**：`clean` 删除哪些产物；并行构建 `-j` 下是否存在未声明的依赖。

一个常见的源码清单写法是把目录列表和文件扫描分开：

```makefile
DIRS := app driver lib
SOURCES := $(foreach d,$(DIRS),$(wildcard $(d)/*.c))
```

`wildcard` 不会递归子目录，新增子目录时要显式加入列表。另一种写法是 `$(sort $(shell find ...))`，覆盖范围更广，但也更容易把示例、测试或生成代码意外纳入编译。

## 六、调试与验证

### 1. 预览与强制重建

```sh
make -n                 # 只打印将要执行的命令，不真正执行
make -B                 # 忽略时间戳，强制重建所有目标
make -Bn build/main.o   # 预览单个目标的重建命令
make -W include/a.h     # 假定某个头文件刚被修改，观察受影响范围
make -j4                # 并行构建
make -C build           # 先进入目录再读取 Makefile
```

`-n` 仍会解析 `include`、展开变量并计算依赖，所以能发现规则缺失和变量错误；解析阶段的 `$(shell ...)` 以及递归调用 Make 的命令可能例外。`-W` 适合配合 `-n` 模拟头文件变化，此时不要同时使用 `-B`，否则所有目标都会进入重建计划。

### 2. 打印与调试

```makefile
$(info CC = $(CC), origin = $(origin CC))
$(info OBJECTS = $(OBJECTS))
```

`$(info ...)` 打印变量值，`$(warning ...)` 打印警告但继续执行，`$(error ...)` 终止构建。命令行 `make -p` 或 `make -d` 输出更多内部信息，适合排查隐式规则和变量来源，但输出量较大。

**预览验证的是构建规则，不是编译结果。** `make -n` 能确认源文件路径、目标路径和参数正确，但不会检查 C 语法和链接错误。规则正确、编译通过、链接成功和程序运行正常是不同层面的验证，需要分别确认。

## 参考资料

- [GNU Make 使用手册](https://www.gnu.org/software/make/manual/make.html)
- [GCC 预处理选项与依赖文件](https://gcc.gnu.org/onlinedocs/gcc/Preprocessor-Options.html)
- [Managing Projects with GNU Make（O'Reilly）](https://www.oreilly.com/library/view/managing-projects-with/0596006101/)
