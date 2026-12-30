# ktoolkit 头文件使用说明

使用方只需要配置对应的包含目录并包含入口头文件。无需编译工具包的 .cpp，无需链接 KLogSupport、kloglib 或 LibNetwork 的 .lib，也无需调用 add_subdirectory。保留包内头文件目录结构及内置的 spdlog 目录。

| 功能 | 包含目录（相对于 ktoolkit 根目录） | 入口 |
| --- | --- | --- |
| 通用工具 | kcommonhpp | `kcommon.h` 或具体功能头 |
| Windows 模块、管道、进程、权限 | kcommonhpp | `kcommonfunction_win.h` |
| 单实例锁 | kcommonhpp | `ProgramLock.h` |
| 崩溃转储 | KLogSDK/include | `klogdump.h` |
| 本地日志 | KLogSDK/include | `klogspd.h`（自动初始化）或 `spdlogwrapper.h`（手动创建） |
| Trace 日志 | KLogSDK/include | `kloglib.h` |
| TCP、串口 | KNetworkSDK/include | `TcpPackage.h` （创建、释放及动态加载） |

例如，仅使用本地日志时，将 KLogSDK/include 加到包含目录后即可调用。

```cpp
#include "klogspd.h"

int main()
{
    LOG_INFO("camera frame {}", 3);
    LOG_SUCCESS("相机初始化成功，设备编号 {}", 3);
    KSpdlog::FlushLog();
}
```

## 接口头与平台入口

公共头只包含需要的接口。调用具体平台功能的源文件显式包含右侧入口，保留目录结构即可。所有实现都在头文件中。

| 功能 | 可供公共头包含的接口 | 实际执行时包含 |
| --- | --- | --- |
| TCP 和串口 | `tcpclient.h`、`tcpserver.h`、`serialport.h`、`serialportk.h` | `TcpPackage.h` 提供 New、Delete 和 TcpLibrary |
| Trace | `traceprinter.h`、`traceloader.h`、`klogcustomsetting.h` | `TracePackage.h` 提供模块名查询和工厂函数，输出宏直接包含 `kloglib.h` |
| 转储 | 无需在公共头中声明系统类型 | `klogdump.h` 提供 `KLogDump::Generate` |
| 本地日志 | 业务公共头避免引入输出通道 | `klogspd.h` 初始化控制台和转储，`spdlogwrapper.h` 使用内置 spdlog 的平台输出通道 |

过去只包含接口头就使用动态工厂的调用方，需要在对应源文件直接包含表中右侧入口。Windows 下 kloglib.h 通过 TracePackage.h 加载日志 DLL，klogspd.h 通过 klogdump.h 注册异常处理器。第三方 spdlog 保留自身的系统依赖。

## 运行条件

- 通用工具和本地 spdlog 日志无需厂商 DLL。C++17 内联函数、内联变量及函数局部静态对象允许在多个翻译单元中重复包含。Coroutine.h 要求 C++20，qstandard.h 仍需要对应的 Qt 模块。
- Trace 和 TCP、串口的设备实现来自原有厂商 DLL。使用时按平台、位数和构建配置部署 kloglib 或 LibNetwork 及其运行依赖。工厂函数按需加载 DLL。模块或导出缺失时创建接口返回空指针，Trace 无法输出，调用方应检查结果。
- Windows 专用功能仍使用系统 SDK。MSVC 在使用进程和权限头时自动链接系统导入库。一般业务头不要转引平台入口。kcommon.h 不包含 Windows、Winsock 或日志网络 SDK，也不修改 Unicode 设置。
- 需要 Windows 原生能力的日志和网络入口应由使用它们的源文件直接包含。新代码通过 `KLogDump::Generate("./crash")` 注册异常处理器，调用前创建输出目录。Windows 同一进程的后一次注册会覆盖前一次。

## KLog 进程日志（Windows x64）

业务代码只需包含 `klogspd.h`。默认等级是 trace，输出根目录是首次初始化时工作目录下的 `./klog`。不需要注册日志器、调用初始化函数或链接 KLog 静态库。旧版本 DLL 必须和宿主一同重新编译，旧代码不参与本协议。

| 入口 | 行为 |
| --- | --- |
| 主 EXE 包含头文件 | 静态初始化时自动接入。多个翻译单元与静态库共享同一个进程运行时 |
| 只有 DLL 包含头文件 | 第一次正常业务日志或管理调用选举所属模块。第一次调用就是 `InitLog` 时直接采用指定参数 |
| `KSpdlog::InitLog(root, level, async)` | 主动创建下一代，切换输出并清理上一代。相同根目录也会换代。返回空指针表示未能完成配置 |
| `KSpdlog::SwitchLogFile(name)` | 在当前代下创建单层会话目录并切换，保留本代其他文件 |
| `KSpdlog::FlushLog()` | 等待之前的日志完成写入并刷新到操作系统，保留已有日志器 |
| `KSpdlog::BindConsole()` | 绑定已有 Windows 控制台，保留字体、输出代码页和标准输出重定向。返回 0 表示成功，重复绑定不会重复输出 |
| `KSpdlog::BindConsole(KSpdlog::ConsoleMode::NewlyAllocated)` | 仅在调用方成功执行 `AllocConsole()` 后使用。KLog 为新建的传统控制台设置 UTF-8 输出和按 DPI 缩放的 Cascadia Mono 12 磅。Windows Terminal 等伪控制台仍由宿主管理字体。字体设置失败时保留日志输出并记录警告 |
| `GetInstanceId()`、`GetInitCount()`、`GetGeneration()` | 分别返回当前代的唯一编号、运行时初始化次数和当前代号 |
| `GetLogRootDir()`、`GetInstanceLogDir()`、`GetCurrentLogDir()`、`GetCurrentLogFile()` | 返回 UTF-8 根目录、实例目录、当前输出目录和实际文件路径 |
| `SetLogLevel(level)` | 改变进程共享的日志等级。返回的 logger 是模块内的转发器，不跨 DLL 传递 |
| `Shutdown()` | 所有生产者退出后由业务在正常线程调用一次，排空队列并终止输出。此操作不可逆 |

交互终端按进程日志等级输出整行彩色文本。TRACE 为灰色，DEBUG 为青色，INFO 为白色，SUCCESS 为绿色，WARN 为黄色，ERROR 为红色，CRITICAL 为红底白字。Windows 控制台使用 Unicode，写完恢复原来颜色。重定向的标准输出仍仅记录 INFO 及以上等级。文件和重定向输出都不添加颜色控制字符。

`LOG_SUCCESS("连接成功 {}", id)` 在默认日志的等级栏显示 `[SUCCESS]`。成功消息按 INFO 过滤，最低等级设为 WARN 时不输出。指定日志器可用 `LOGGER_SUCCESS(logger, "连接成功")`，按已注册名称调用可用 `LOGGERNAME_SUCCESS("camera", "连接成功")`。独立创建的日志器沿用其输出格式，`%l` 仍为 INFO，`%v` 中包含 `[SUCCESS]` 标记。

### 按模块分文件

同一 Windows 进程只创建一个实例目录，所有模块共享异步队列、等级、目录切换与崩溃目录。EXE 和每个 DLL 各自按本地日期写入一个文件。静态库的日志归入链接它的 EXE 或 DLL。纯 DLL 宿主由首个管理模块打开自己的文件，不额外生成宿主 EXE 文件。

```text
klog/2026-12-30/App.exe_20261230_08.30.00.123/
    crash/
    App.exe_2026-12-30.log
    Camera.dll_2026-12-30.log
    Camera.dll_2_2026-12-30.log
    Algorithm.dll_2026-12-30.log
```

不同路径的同名 DLL 按首次接入顺序追加编号，同一进程内保留编号。普通模块首次写入或查询文件路径时打开文件，卸载后再从同一路径加载会继续追加。跨日后各模块在下一条日志到达时切换日期。日志内容仍保留模块标记。

`GetCurrentLogFile()` 返回调用模块自己的文件路径。`FlushLog()` 刷新所有模块。`SwitchLogFile()` 将所有模块切换到同一个新会话目录，保留旧文件。`InitLog()` 会排空并关闭所有旧通道，再按所有权规则清理上一代目录。升级时应同时重编宿主和所有使用该头文件的 DLL。

### DLL 生命周期与兼容边界

- `klogprocessapi.h` 使用会话内命名互斥量和文件映射，名称带 PID 和进程创建时间。映射只保存已选模块的身份。调用方核对模块和 `KLogGetProcessApiV1` 的版本及结构长度，通过函数表传递 UTF-8 消息，不跨模块传递 C++ 对象。查询初始化状态也会绑定当前模块，但不创建日志目录。
- 首个管理 DLL 由 Windows 固定到进程结束，其他 DLL 可卸载。若插件需要真正卸载，优先让 EXE 接入。不要在 DllMain 或 DLL 静态构造、析构中调用日志接口。普通插件卸载前应停止其业务线程，不能调用进程级 Shutdown。
- EXE 接入时正常退出自动排空。纯 DLL 宿主在正常业务结束时调用 FlushLog 或 Shutdown 确认最后一批消息写完。Windows 终止进程时不会在 DLL 分离阶段等待工作线程。进程突然退出可能丢失尚在队列中的消息。
- 默认队列容量沿用 819200，只有管理模块按需分配一套队列和一个消费者。转发器只格式化消息。EXE 每 3 秒刷新，纯 DLL 所有者的后台消费者逐条刷新。主动改为同步模式后，已有线程池保留给下次异步配置复用。
- KLog 的异常捕获由管理模块首次注册，后续换代只更新路径。宿主已有其他进程级异常过滤器时需协调注册顺序。直接调用独立 spdlog 工厂、外部 Dump 工具以及不同版本的 KLog 不受该进程协议管理。非 Windows 平台不提供 Windows DLL 选举。

### 目录与重新初始化

每次初始化都会按本地时间创建独立目录，格式为 `进程名_YYYYMMDD_HH.mm.ss.fff`，毫秒固定三位。若目录已存在，按毫秒顺延，最多尝试 1000 个时间点。进程 ID 和随机实例号不写入目录名，仍可通过 `GetProcessId()` 和 `GetInstanceId()` 查询。

KLog 在进程内持有原目录句柄，不写归属标记文件。新根目录不能位于已有实例内，检查时兼容旧版随机后缀。已有日志目录不会因升级而被扫描清理。

新文件可写且旧队列排空后，KLog 切换到新实例。只有创建进程可以清理旧目录，且路径对应的文件系统标识必须与原句柄一致。清理只进入本实例登记的 `crash` 和会话子目录。Windows 通过已验证的句柄删除，遇到目录替换、联接、符号链接、未知子目录或文件占用时保留目录并记录警告。

主动换代会清除旧实例内的日志、会话子目录、转储和其他普通文件。请勿把业务数据放进实例目录。公共根目录、日期目录、其他进程及历史实例不属于清理范围。旧目录清理失败不会回退已经成功切换的新日志。

## 独立构建和测试

从包含本文件的 ktoolkit 根目录运行。需要 CMake 3.24 或更高版本和支持 C++20 的编译器。常规头文件和日志测试使用 C++17，只有 `Coroutine.h` 的检查使用 C++20。以下命令适用于 Windows 和 Visual Studio 2022 x64。

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -T host=x64 -DCMAKE_TRY_COMPILE_CONFIGURATION=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

独立配置默认启用 `KTOOLKIT_CHECK_HEADERS`，生成头文件检查目标和测试程序。通过 `add_subdirectory` 引用时默认关闭。工具包本身仍为头文件库，无需生成或链接额外的库文件。

Qt 6 Widgets 和 SerialPort 仅用于检查 `qstandard.h`。独立构建未找到这两个组件时会跳过该头文件并打印提示。要检查全部头文件，可在配置命令中加入 `-DCMAKE_PREFIX_PATH=C:/Qt/6.9.3/msvc2022_64`，路径按本机安装位置调整。

测试工程逐个编译公开头，检查平台依赖、Unicode 宏和 Winsock 包含顺序。KLogCheck 由两个独立的调用方源文件组成，验证多个翻译单元的链接、共享对象、日志输出和缺少厂商 DLL 时的处理。tests 目录中的源文件只供测试使用。

Windows 测试包括 KLogLink（10 个调用单元和 5 个静态库）、KLogDllAuto、KLogDllManual、KLogDllExit（不接入 KLog 的宿主）、KLog_mixed、KLog_threads、KLog_processes、KLog_console 和 KLog_directories。验证 Debug 时只需将构建与 CTest 命令中的 Release 改成 Debug。配置命令中的 `CMAKE_TRY_COMPILE_CONFIGURATION` 仅指定编译器探测所用的配置。压力测试会在构建目录写入百万条消息，子进程测试会同时启动 10 个进程，需预留足够内存和可用磁盘空间。
