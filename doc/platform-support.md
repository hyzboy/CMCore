# CMCore 平台层支持基线

本文档记录平台层的支持基线、已验证范围与尚未验证的边界。除明确标为“已验证”的项目外，不应将源码存在、条件编译成功或 Windows 结果视为目标平台已通过。

## 验证环境

| 环境 | 状态 |
|---|---|
| Windows x64 / MSVC (Debug) | 已验证 `CMCore`、`CMPlatform` 构建与日志桥探针（捕获日志并注册 sink）；未在本轮验证 Windows Release、真桌面/IME、Vulkan surface 与硬件 NUMA 节点迁移 |
| Linux x64 / WSL openSUSE Tumbleweed | 已验证 CMake + Ninja Debug/Release 的 `CMPlatform` / `CMCore` 目标构建、链接与符号依赖审计；Debug 下已验证文件、NUMA 参数/失败路径、线程/进程、插件加载、日志桥、XCB 窗口（Xvfb 显示与无显示失败）、关闭 XCB 的禁用构建及缺少 xcb 的配置失败。真桌面/窗口管理器、Vulkan surface、输入法、Release 全量构建与硬件 NUMA 成功迁移尚未验证；全量构建的既有 `CMMath` AVX2 编译失败不属于平台层改动 |
| Apple / Android / BSD | 当前没有对应工具链和运行环境，仅审查共享源码与 CMake 选源；未构建或运行，保持“待验证” |

隔离测试约定：

- 文件、路径和进程测试使用系统临时目录或测试专用目录，测试结束清理自身创建的条目。
- 会阻塞的回归必须有有限超时，不能依赖人工终止。
- 不移动或删除共享构建目录中的插件来制造“缺失”场景；使用隔离子进程和目录。
- 可选依赖不可用时，必须区分构建禁用和运行时失败。

## 基线问题与平台边界（审查记录）

下表记录初始审查发现及平台差异，不代表当前修复状态；Linux 已验证项见上一节。

| 能力 | Windows | Linux | Apple / Android |
|---|---|---|---|
| 文件移动 | MoveFileW，不覆盖已有目标；跨卷失败 | 旧实现复制/删除参数顺序错误，需要修复并明确不覆盖语义 | 共享 UNIX 文件实现，未验证 |
| 内存/NUMA 迁移 | 旧实现释放原地址却不返回新地址，存在悬空指针；需要重新设计接口 | 旧实现调用进程级迁移，未限定指定范围；需要重新设计接口并明确能力降级 | 当前无独立实现，未验证 |
| 平台选源与公共头 | 可用 | UNIX mmap 选源路径错误；公共 CPU 头缺少非 MSVC 架构识别；部分旧头文件和旧字符串 API 引用会阻塞构建 | 与 UNIX 共享部分选源，Apple 的 ProgramPath 使用旧字符串 API；Android 选源/build 依赖未验证 |
| 线程限时等待 | 已有实现 | HGL_OS_BSD 数值条件判断错误导致 Linux 限时等待路径失效，需要修复 | 共享 pthread 实现，未验证 |
| 进程启动/等待 | 已有实现 | 父进程 fork 失败退出，waitpid 失败仍报告成功，需要修复 | 共享部分 UNIX 实现，未验证 |
| 外部模块加载 | LoadLibraryW | 依赖 dlopen；需要显式链接和错误路径验证 | 共享 UNIX 实现，Apple 文件名与加载行为未验证 |
| 原生窗口 | Win32 实现 | XCB 为显式可选后端；默认开启，缺少头文件或库时配置失败；`CMCORE_PLATFORM_ENABLE_XCB=OFF` 或 Apple/Android 使用禁用占位实现 | 无完整原生后端验证 |

## XCB 窗口后端（已验证范围）

仅记录在 WSL openSUSE Tumbleweed x64 / Xvfb 实测的行为，不把 Xvfb 结果等同于真实窗口管理器或桌面环境。

- **构建选项**：Linux 非 Apple/Android 默认 `CMCORE_PLATFORM_ENABLE_XCB=ON`。找到 `xcb` 时构建并私下链接 XCB；找不到时在 CMake 配置阶段报错，提示安装 `libxcb` 开发文件或改用 `-DCMCORE_PLATFORM_ENABLE_XCB=OFF`。
- **构建禁用**：`CMCORE_PLATFORM_ENABLE_XCB=OFF` 选中 `WindowDisabled` 占位实现；实测 `libCMPlatform.so` 无 XCB 动态依赖，初始化输出警告，`CreateRenderWindow` 返回空指针。这是能力禁用，不是运行时失败。
- **启用但无显示服务**：`CreateRenderWindow` 返回对象，`Create` 失败并保持关闭、非可见、零尺寸、空原生句柄状态；重复 `Create`、`Update` 与 `Close` 安全失败。
- **Xvfb 显示与事件**：创建、幂等关闭、销毁后重建、映射/取消映射、标题 `WM_NAME` / `_NET_WM_NAME`、ConfigureNotify 尺寸与同尺寸去重、焦点激活/失活、键盘映射（字母、数字、Shift/CapsLock、NumLock 小键盘数字、功能键）、鼠标按键/滚轮/移动、`_NET_WM_STATE_HIDDEN` 最小化状态、`WM_DELETE_WINDOW`、最小化/最大化 ClientMessage、DestroyNotify，以及通过 `Update`/`WaitMessage` 检测连接丢失并只产生一次关闭通知。
- **尚未验证**：真实桌面与窗口管理器交互、Vulkan/XCB surface 集成、输入法/IME、多键盘布局、Wayland、Apple/Android/BSD 后端、地址检查器与长期压力测试。

## 依赖方向与目标边界

目标依赖是单向的：`CMCore` 对外公开链接 `CMPlatform` 并依赖其低层 OS 能力，`CMPlatform` 只依赖 `CMCoreType` 的编译期设定和自身选中的系统库，不得反向引用 `CMCore` 定义的高层符号。

```text
CMCoreType (OS/CPU/编译器/基础类型/插件命名等编译期设定，以及独立基础工具)
    ▲                         ▲
    │                         │
CMCore  ── PUBLIC link ──>  CMPlatform ── PRIVATE link ──> 系统库
公共运行时契约/导出宏/日志    低层 OS 后端             (Threads/DL、可选 XCB/NUMA、
字符串/文件/IO/插件/事件      文件/线程/进程/窗口/      Windows 系统库)
                               插件装载/日志桥接实现
    ▲
    │ 消费者（如 GLTFConvert）使用 CMCore 公共契约与导出宏
```

- **CMCoreType**：保存 OS、CPU、编译器识别、基础类型、字节序与插件命名约定等无需运行时实现的编译期设定。通用导出宏 `HGL_API_EXPORT` / `HGL_API_IMPORT` 不在此层定义，基础层不反向依赖 CMCore。
- **CMCore**：保存运行时公共契约、通用导出宏 `inc/hgl/platform/Export.h`、日志格式化与输出后端、字符串/编码转换、文件与 IO、事件类型、插件管理以及对外 CMake 目标。`CMCore` 公开链接 `CMPlatform`，供依赖 CMCore 的消费者统一获得平台能力。
- **CMPlatform**：CMCore 内部的低层 OS 实现目标。各平台源文件放在 `src/Platform/<OS>`，跨平台共用的低层源文件归入 `src/Platform`（含外部模块公共路径、事件分发/输入映射、线程公共函数、计时计数与日志桥接）。它不对外导出高层 API；Windows/Linux 下 `CMPlatform` 私有链接系统库，不链接 `CMCore`，也不依赖 `CMHash` / `CMMath`。
- **图形集成**：`hgl/platform/Vulkan.h` 仍作为渲染相关代码使用的兼容头保留在平台公共头路径；其实现与 Vulkan 加载属于渲染模块，基础平台库不得无条件链接 Vulkan。后续迁移调用方时应保持此兼容层，直到渲染模块拥有独立公开头。

### 日志桥接契约

日志平台后端的输出实现归属 CMCore，平台源码只通过 `inc/hgl/platform/PlatformLog.h` 的低层契约上报：

- `PlatformLogSinks` 携带 `os` / `u16` / `u8` / `ansi` 四种函数指针，分别匹配 `OSString` / `U16String` / `U8String` / `AnsiString`；`SetPlatformLogSinks` 由 CMCore 注册。`WriteLog` 及其 `PlatformLogXxx` / `PlatformModuleLogXxx` 宏由 `CMPlatform` 的 `src/Platform/PlatformLog.cpp` 实现，只转发到已注册 sink；未注册 sink 或 CMCore 日志未初始化时静默返回，不抛异常。
- CMCore 的 `src/Log/ObjectLogger.cpp` 在静态初始化时注册四个 sink，将文本转换为 UTF-8 后交给 `GlobalLogger` 管路（模块名格式为 `[module] `），析构时清空 sink。`Verbose` / `Debug` 平台宏仅在 `_DEBUG` 生效，Release 下编译为无操作；其余级别始终调用，最终由 `GlobalLogger` 的级别开关决定是否输出。
- Windows 上 `u16char` / `os_char` 均为 `wchar_t`，`OSString` 与 `U16String` 为同型，因此 `PlatformLog.h` 在 Windows 只声明 `OSString` 与 `AnsiString` 重载，不重复声明 `U16String`；非 Windows 声明 OS/U16（以及编译器支持 `char8_t` 时的 U8），Windows 声明 OS/Ansi。
- `PlatformLogXxx` 与旧 `GLogXxx` 不同，是普通函数调用表达式，不是带作用域块控制的日志宏，调用处必须写分号。

### 选源与归属调整

- 日志输出后端（控制台/对话框）从 `Platform` 目录移回 CMCore：`src/Log/UnixConsole.cpp`（UNIX）、`src/Log/AndroidConsole.cpp`（Android）、`src/Log/WinConsole.cpp` + `src/Log/WinDialog.cpp`（Windows），由 `src/CMakeLists.txt` 按 `WIN32` / `ANDROID` / `UNIX` 选入 `CMCore`。Platform 不再编译这些输出后端。
- 事件分发、输入映射、线程公共函数、计时计数和外部模块公共实现分别移至 `src/Platform/EventDispatcher.cpp`、`InputMapper.cpp`、`ThreadFunc.cpp`、`TimeCount.cpp`、`ExternalModuleCommon.cpp`，统一作为 `CMPlatform` 的公共源编译；对应 CMCore 源列表移除旧路径，避免同一实现被编入两个目标。
- 原 `src/Platform/Win/CodePage.cpp` 调用 CMCore 的编码转换 API，是 Windows 上 `CMPlatform` 对 `CMCore` 的最后两个未定义符号来源；该文件已改名移至 `src/Text/CodePageWin.cpp` 并只在 `WIN32` 下编入 `CMCore`。它属于编码转换实现，不再计入平台低层目标。
- `ExternalModule.h`、`Semaphore.h`、`Thread.h` 不再包含日志公共头或声明 `OBJECT_LOGGER`，平台实现改用上述低层日志桥。公共类移除日志成员会改变布局与 ABI；使用这些头文件编译的既有二进制（包括旧探针、GLTFConvert 等消费者）必须重新编译，不能只替换库文件。

### 已执行的依赖审计

- **Linux Debug 与 Release**：`libCMPlatform.so` 的 `DT_NEEDED` 只有系统库（启用 XCB 时及 `libnuma`、`libm`、`libc`、动态加载器），无 `libCMCore`；`CMPlatform` 的未定义动态符号与 `CMCore` 的已定义动态符号交集为 0。关闭 XCB 的 Debug 构建中 `DT_NEEDED` 无 `libxcb`，符号交集同样为 0。
- **Windows x64 Debug**：`CMPlatform.lib` 的默认链接指令只有运行库、`OLDNAMES` 与 `uuid.lib`，不含 `CMCore.lib`；以 `dumpbin /symbols` 提取 `CMCore.lib` 已定义外部符号与 `CMPlatform.lib` 未定义外部符号求交，CodePage 归位后交集为 0（此前仅 `hgl::u16_to_u8`、`hgl::u8_to_u16` 两项，现已随源迁移消除）。
- 以上证明 Windows/Linux 两个已构建目标没有编译期/链接期反向符号依赖；Apple/Android 的选源已同步，但未做对应链接与运行验证，BSD 不在本轮验证范围。

### 平台支持与未验证缺口

- **Windows / Linux**：已执行的修复覆盖 WP1–WP7；具体运行证据见上文验证环境与 XCB 章节，以及各工作包的独立提交。未在本轮实测的包括 Windows Release 构建、真桌面输入法、Vulkan surface、多显示器、硬件 NUMA 成功迁移及长期压力测试。
- **Apple**：共享 UNIX 源与 CMake 选源已审查，但 `ProgramPath`、动态库命名/加载、窗口占位实现、Apple 私有日志与线程路径未在工具链上构建或运行；无原生窗口后端。
- **Android**：日志输出源选择已随日志后端迁移同步调整；JNI/NativeActivity、输入设备、构建工具链与运行路径未验证。
- **BSD**：非本轮目标，仅保留共享 POSIX 源码中的条件分支；未设置构建验收。

## 后续验收边界

- Windows：在最终库上重新构建并运行与平台层直接相关的文件、线程、插件、日志桥、导出宏与 GLTFConvert 插件回归，并明确记录未执行的 Release/桌面图形验证。
- Linux：已覆盖 Debug/Release 目标构建、文件、NUMA 参数与失败路径、线程/进程、插件加载、日志桥，以及 XCB 启用/无显示/禁用和缺少依赖的配置行为；其余平台运行时路径与真实显示环境仍按各自任务验收，不用构建成功替代显示行为验证。
- Apple / Android / BSD：记录共享改动的影响、缺口的源码位置及所需工具链；没有实际构建和运行前保持“待验证”。
