#pragma once

#include<hgl/type/StringList.h>
namespace hgl
{
    /**
    * 进程管理类（POSIX 实现）
    *
    * 契约：
    * - SetExecFile 校验可执行权限并保存程序路径；SetWorkPath 校验目录并保存工作目录。
    *   两者及 AddArgv/ClearArgs 应在 Execute 前设置。未设置工作目录（默认空）时子进程继承
    *   当前工作目录；工作目录不存在的失败由 Execute 报告。
    * - 空可执行文件名、已有尚未回收的子进程或 fork 失败时，Execute 返回 false 且不启动新进程。
    * - Execute 仅在子进程成功切换工作目录并完成 exec 后返回 true；exec/chdir 失败返回 false，
    *   并在返回前回收失败子进程，不会留下僵尸进程，调用进程也不会因此退出。
    * - 同一时间只管理一个已启动且尚未回收的进程；成功启动后到 Wait 成功前不能再次 Execute。
    * - Wait 阻塞等待并回收当前子进程。仅当 waitpid 确认回收了该子进程时返回 true，回收成功后
    *   清空进程标识并存下退出状态，因此重复 Wait 返回 false。返回 true 只表示回收成功，
    *   不表示子进程退出码为 0；退出码通过 GetExitCode 获取。进程标识失效或 waitpid 失败时
    *   返回 false（ECHILD 等情况下清空失效标识），不会把失败当作成功。
    * - GetExitCode 仅在 Wait 成功回收后返回 true：正常退出为非负退出码（0..255），
    *   被信号终止为 -信号编号（例如 SIGKILL 为 -9）；返回 false 时不修改调用方传入的 code。
    * - Kill 发送 SIGKILL，RequestTerminate 发送 SIGINT；二者只发送信号，不等待也不回收子进程，
    *   失败返回 false。信号发出后仍需 Wait 回收；Kill/RequestTerminate 成功不清除进程标识。
    * - 析构函数不等待也不终止子进程；调用方必须在销毁对象前自行 Wait（必要时先 Kill 或
    *   RequestTerminate），否则子进程可能成为孤儿或僵尸。
    */
    class Process                                                                                   ///进程管理类
    {
        OSString work_path;
        OSString filename;
        OSStringList args;

        int pid;
        int exit_code;
        bool exit_status_valid;

    public:

        Process()
        {
            pid=-1;
            exit_code=0;
            exit_status_valid=false;
        }

        virtual ~Process()
        {
        }

        bool SetWorkPath(const OSString &wp);                                                       ///<设置工作目录
        bool SetExecFile(const OSString &ef);                                                       ///<设置执行文件
        void AddArgv(const OSString &argv){if(!argv.IsEmpty())args.Add(argv);}                      ///<增加一个参数（空参数会被忽略）
        void ClearArgs(){args.Clear();}                                                             ///<清除所有参数

        bool Execute();                                                                             ///<启动子进程；确认 chdir/exec 成功返回 true，否则回收失败子进程并返回 false

        bool Wait();                                                                                ///<阻塞等待并回收子进程；仅回收成功返回 true，不代表退出码为 0
        bool GetExitCode(int &code)const;                                                           ///<取得已回收子进程的退出码；仅在 Wait 成功后返回 true
        bool Kill();                                                                                ///<向子进程发送 SIGKILL；不等待、不回收
        bool RequestTerminate();                                                                    ///<向子进程发送 SIGINT；不等待、不回收
    };//class Process
}//namespace hgl
