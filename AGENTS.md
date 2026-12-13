# HLK-7621A 显示插件协作规范

本规范适用于插件仓库及下属两个软件包。路径均相对于本仓库根目录。功能与文件职责见 [插件架构](doc/architecture.md)，使用方法见 [README](README.md)。

## 修改范围

- 使用中文沟通。用户只要求解释或分析时，不修改文件。操作前检查子仓库的 `git status --short`、目标文件内容及相关差异，保留已有改动。
- 本仓库可独立使用，也可作为主工程的 Git 子模块。只修改任务涉及的插件文件，不顺带改动主工程的 `UserApp/`、OpenWrt 源码、设备树、Feed、其他子模块或父仓库的子模块引用。
- 默认由用户交叉编译、安装、烧录和实板测试。未经明确要求，不执行上述操作，不暂存、提交或推送，不提交工具链、可执行文件、IPK 和构建缓存。
- 文档使用 UTF-8、LF 和陈述式中文标题。`README.md` 记录接线、安装与验证步骤；`doc/architecture.md` 记录文件职责、安装路径和调用关系。架构说明只介绍源码目录，不逐个展开 C、头文件或 JavaScript 源文件。

## 软件包边界

- `hlk-7621a-display/` 是核心包，必须能在没有 LuCI 的环境中运行。外层 `Makefile` 负责 OpenWrt 注册、准备与安装，`src/Makefile` 负责构建 `hlk-display`。保留独立构建能力，不硬编码本机路径或交叉编译器。
- `src/UserApp/` 负责应用入口、参数、板型检查和信号注册；`src/UserBsp/` 负责面板协议、绘图与退出清理；`src/UserDrv/` 负责 GPIO v2 和软件 SPI。新增源文件时核对 `src/Makefile` 的 `SOURCES`，新增源码目录还需核对外层 `Build/Prepare`。
- `luci-app-hlk-7621a-display/` 是管理包，依赖 `luci-base` 和核心包。沿用 `luci.mk`、JavaScript 视图、菜单 JSON、rpcd ACL 和 `po/zh_Hans/`，不在页面中直接操作硬件或执行任意命令。

## 配置与服务

- 区分软件包名 `hlk-7621a-display`、程序与服务名 `hlk-display`、procd 实例 `panel`、UCI 配置名 `hlk_display`。保持配置节 `display 'main'` 及既有键的兼容性。
- `enabled`、`use_cs`、`fullscreen` 默认均为 `0`。变更选项时同步核对默认配置、启动脚本、命令行解析、LuCI 表单、中文翻译与文档。配置值只能映射为明确允许的参数，不拼接 Shell 命令。
- 服务由 procd 管理，显示程序在前台运行。保留配置重载触发器和脚本执行权限。信号处理函数只设置退出标记；正常退出或传输失败后，恢复已申请引脚的空闲电平并释放资源。
- 管理页读取 `service.list` 的 `hlk-display.instances.panel`，区分进程停止与状态查询失败。ACL 只授权所需的配置和查询操作，新增权限须说明用途。

## 硬件约束

- 目标为 HLK-7621A EVB、V2.5 底板和 ST7789V。申请 GPIO 前保留板型与控制器标签校验。依赖固件将 `sdhci` 复用为 GPIO，不占用 Flash 的 `spi0` 或 JTAG。
- 接线参数以 `hlk-7621a-display/src/UserApp/user_config.h` 为准。区分芯片编号、控制器组内偏移和请求列表中的位序。片选保持在申请列表末尾，`--no-cs` 不得申请或驱动 GPIO48。
- 屏幕从外部供电并与开发板共地，BLK 仅作使能。JP3-12 接地时禁止启用 `--cs`。手动测试前停止显示服务，避免与其他 GPIO 程序争用。

## C 语言规范

- 仅规范自有代码。第三方、生成文件和客户提供的代码沿用原规则，不为统一风格重命名无关符号。使用 `UserApp`、`UserBsp`、`UserDrv` 目录并保留 `User_global.h`、`user_config.h`。其余文件名使用小写单词和下划线。
- `user_`、`bsp_`、`drv_` 模块的函数分别使用 `Usr`、`Bsp`、`Drv` 加 PascalCase 模块名与动作。包含指令集中在文件开头。头文件保护宏由文件名转为大写下划线形式并加双下划线，如 `__DRV_LCD_H__`。
- 模块宏集中于对应头文件，名称使用大写和下划线，数值字面量加括号。普通宏注释放在行尾，使用 `/* ... */`。
- 通过 `User_global.h` 使用标准定宽类型。全局、文件作用域静态标量和标量形参采用类型前缀加 PascalCase：`u8/u16/u32/u64`、`s8/s16/s32/s64`、`f32/f64`。普通指针和指针形参在类型前缀前加 `p`。局部标量使用无前缀的 PascalCase，循环下标可用 `i`、`j`、`k`，避免与文件作用域变量同名。
- 结构体类型、变量和指针分别使用 `tNameDef`、`tName`、`ptName`；联合体使用 `uNameDef`、`uName`、`puName`；枚举使用 `eNameDef`、`eName`，枚举值使用 `E_` 加大写下划线名称。
- 自有 `.c`、`.h` 文件在包含指令或保护宏前写英文 Doxygen 文件注释，使用 `/** ... */`、`@file`、`@brief`。完整句子以句号结尾，不写作者、日期或变更历史。
- 在 `.c` 的公共函数定义前记录意图、参数方向、返回值、约束与风险，不重复注释头文件声明。按顺序使用 `@param[in]`、`@param[out]` 或 `@param[in,out]`，按需使用 `@return`、`@retval`、`@note`、`@warning`。`void` 函数不写返回值。静态函数只说明不明显的约束或算法。
- 公开类型在定义前说明，成员和枚举值使用 `/**< ... */`。函数内仅用 `/* ... */` 解释必要的时序、寄存器操作或资源管理约束。

## 交付检查

按本次改动选择检查，不为纯文档改动启动固件构建。

| 改动范围 | 检查内容 |
| --- | --- |
| 文档 | 核对相对链接、文件清单、安装路径和示例参数。新增文件需单独回读，不能仅依赖 `git diff --check`。 |
| C 程序与构建 | 核对引脚申请顺序、片选分支和退出清理；可用主机 `gcc -fsyntax-only` 与 `make -n -C hlk-7621a-display/src` 检查语法和命令。 |
| UCI 与 procd | 用 `sh -n` 检查启动脚本；模拟三个布尔选项的八种组合，确认关闭时不启动进程，禁用片选时不传 `--cs`。 |
| LuCI | 用 `node --check` 检查视图，解析菜单及 ACL JSON，核对路由、实例名和 UCI 键；用 `msgfmt --check -o /dev/null` 检查翻译文件。 |

交付前检查 `git diff --check` 与 `git status --short`。报告实际完成的验证，区分静态检查、模拟验证、交叉编译和实板结果。
