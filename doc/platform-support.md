# CMCore 平台层支持基线

本文档记录平台层的支持基线、已验证范围与尚未验证的边界。除明确标为“已验证”的项目外，不应将源码存在、条件编译成功或 Windows 结果视为目标平台已通过。

## 验证环境

| 环境 | 状态 |
|---|---|
| Windows x64 / MSVC | 可构建和运行 |
| Linux x64 / WSL openSUSE Tumbleweed | 已验证 CMake + Ninja Debug 配置与 `CMPlatform` / `CMCore` 构建；已安装 `libxcb-devel`、`xvfb-run`、`ninja`。验证范围为无显示启动失败、Xvfb 下的 XCB 窗口回归、关闭 XCB 的禁用构建与缺少 xcb 的配置失败。真桌面/窗口管理器、Vulkan surface 与输入法尚未验证 |
| Apple / Android / BSD | 当前没有对应工具链和运行环境，仅审查共享源码与 CMake 选源；未构建或运行 |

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

## 依赖与归属现状

- `CMCoreType/inc/hgl/platform` 保存 OS、CPU、编译器识别和插件命名等基础设定；`CMCore/inc/hgl/platform` 保存运行时公开契约以及通用导出宏 `Export.h`。
- `CMPlatform` 是 CMCore 内部实现目标，但文件、线程、日志、窗口等实现调用 CMCore 的字符串、文件、日志和输入事件接口，存在高层与底层反向依赖。
- 图形集成通过 `hgl/platform/Vulkan.h` 占据平台公共头位置，实际实现属于渲染模块。不能因此让基础平台库无条件链接 Vulkan。
- 通用导出宏继续归属 CMCore；基础层不得反向依赖 CMCore。

## 后续验收边界

- Windows：构建并运行直接相关的平台、文件、线程和插件回归。
- Linux：已完成上述 Debug 配置、构建与限定范围的运行时验证；其余平台运行时路径与发布构建仍按各自任务验收；缺少显示服务时的启用后端失败及关闭后端的禁用行为分别记录，不用构建成功替代显示行为验证。
- Apple / Android / BSD：记录共享改动的影响、缺口的源码位置及所需工具链；没有实际构建和运行前保持“待验证”。
