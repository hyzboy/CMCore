#include<hgl/proc/Proc.h>
#include<hgl/filesystem/FileSystem.h>
#include<hgl/type/Smart.h>
#include<hgl/platform/PlatformLog.h>
#include<unistd.h>
#include<sys/wait.h>
#include<fcntl.h>
#include<signal.h>
#include<errno.h>

namespace hgl
{
    using namespace filesystem;

    namespace
    {
        bool SetCloseOnExec(int fd)
        {
            const int flags=fcntl(fd,F_GETFD);

            if(flags==-1)
                return(false);

            return fcntl(fd,F_SETFD,flags|FD_CLOEXEC)!=-1;
        }

        // CN: 仅供 fork 后的子进程调用，只使用 write/_exit 等 async-signal-safe 操作。
        // EN: Called only in the forked child; uses only async-signal-safe operations such as write/_exit.
        bool WriteChildError(int fd,int error_code)
        {
            const char *data=reinterpret_cast<const char *>(&error_code);
            size_t left=sizeof(error_code);

            while(left>0)
            {
                const ssize_t written=write(fd,data,left);

                if(written>0)
                {
                    data+=written;
                    left-=size_t(written);
                    continue;
                }

                if(written<0&&errno==EINTR)
                    continue;

                return(false);
            }

            return(true);
        }

        void ReapChild(pid_t child_pid)
        {
            int status=0;
            pid_t result;

            do
            {
                result=waitpid(child_pid,&status,0);
            }
            while(result<0&&errno==EINTR);

            if(result<0)
                PlatformLogWarning(OS_TEXT("Process failed to reap child,error:")+OSString::numberOf(errno));
        }
    }//namespace

    bool Process::SetWorkPath(const OSString &wp)
    {
        if(!IsDirectory(wp))
            return(false);

        work_path=wp;
        return(true);
    }

    bool Process::SetExecFile(const OSString &ef)
    {
        if(!FileCanExec(ef))
            return(false);

        filename=ef;
        return(true);
    }

    bool Process::Execute()
    {
        exit_code=0;
        exit_status_valid=false;

        if(pid>=0)
        {
            PlatformLogError(OS_TEXT("Process::Execute failed,a child process is already running or unreaped."));
            return(false);
        }

        if(filename.IsEmpty())
        {
            PlatformLogError(OS_TEXT("Process::Execute failed,executable filename is empty."));
            return(false);
        }

        // CN: 在 fork 前用 HGL 数组准备好 argv，子进程只读取继承的内存。
        // EN: Prepare argv with an HGL array before fork so the child only reads inherited memory.
        const int arg_count=args.GetCount();
        AutoDeleteArray<char *> argv(static_cast<size_t>(arg_count)+2);

        argv[0]=filename.c_str();

        for(int i=0;i<arg_count;i++)
            argv[static_cast<size_t>(i)+1]=args[i].c_str();

        argv[static_cast<size_t>(arg_count)+1]=nullptr;

        int error_pipe[2];

        if(pipe(error_pipe)!=0)
        {
            const int pipe_error=errno;
            PlatformLogError(OS_TEXT("Process::Execute pipe failed,error:")+OSString::numberOf(pipe_error));
            return(false);
        }

        if(!SetCloseOnExec(error_pipe[0])||!SetCloseOnExec(error_pipe[1]))
        {
            const int fcntl_error=errno;
            close(error_pipe[0]);
            close(error_pipe[1]);
            PlatformLogError(OS_TEXT("Process::Execute fcntl failed,error:")+OSString::numberOf(fcntl_error));
            return(false);
        }

        const pid_t child_pid=fork();

        if(child_pid<0)
        {
            const int fork_error=errno;
            close(error_pipe[0]);
            close(error_pipe[1]);
            PlatformLogError(OS_TEXT("Process::Execute fork failed,error:")+OSString::numberOf(fork_error));
            return(false);
        }

        if(child_pid==0)
        {   //fork会复制出一个子进程并从这里开始执行
            close(error_pipe[0]);

            if(!work_path.IsEmpty()&&chdir(work_path.c_str())!=0)
            {
                WriteChildError(error_pipe[1],errno);
                _exit(127);
            }

            execvp(filename.c_str(),argv.data());
            WriteChildError(error_pipe[1],errno);
            _exit(127);
        }

        // CN: 父进程关闭写端；exec 成功时子进程的写端随 CLOEXEC 关闭，读取得到 EOF。
        // EN: Parent closes the write end. On successful exec the child's CLOEXEC write end
        //     closes as well, so reading yields EOF; on failure the child sends errno first.
        close(error_pipe[1]);

        int child_error=0;
        char *error_data=reinterpret_cast<char *>(&child_error);
        size_t received=0;
        bool read_failed=false;

        while(received<sizeof(child_error))
        {
            const ssize_t result=read(error_pipe[0],error_data+received,sizeof(child_error)-received);

            if(result>0)
            {
                received+=size_t(result);
                continue;
            }

            if(result==0)
                break;

            if(errno==EINTR)
                continue;

            read_failed=true;
            break;
        }

        const int read_error=read_failed?errno:0;
        close(error_pipe[0]);

        if(!read_failed&&received==0)
        {
            pid=child_pid;
            return(true);
        }

        if(!read_failed&&received==sizeof(child_error))
        {
            ReapChild(child_pid);
            PlatformLogError(OS_TEXT("Process::Execute <")+filename+OS_TEXT("> failed,error:")+OSString::numberOf(child_error));
            return(false);
        }

        // CN: 启动状态无法确认时，终止并回收刚创建的子进程，避免留下无人管理的进程。
        // EN: If startup status cannot be confirmed, terminate and reap the newly created
        //     child so no unmanaged process is left behind.
        PlatformLogError(OS_TEXT("Process::Execute startup status pipe failed,error:")+OSString::numberOf(read_failed?read_error:EIO));

        if(kill(child_pid,SIGKILL)!=0&&errno!=ESRCH)
            PlatformLogWarning(OS_TEXT("Process::Execute failed to terminate unconfirmed child,error:")+OSString::numberOf(errno));

        ReapChild(child_pid);
        return(false);
    }

    bool Process::Wait()
    {
        if(pid<0)
            return(false);

        exit_status_valid=false;

        int status=0;
        pid_t result;

        do
        {
            result=waitpid(pid,&status,0);
        }
        while(result<0&&errno==EINTR);

        if(result<0)
        {
            const int wait_error=errno;

            if(wait_error==ECHILD)
                pid=-1;

            PlatformLogError(OS_TEXT("Process::Wait failed,error:")+OSString::numberOf(wait_error));
            return(false);
        }

        if(result!=pid)
        {
            PlatformLogError(OS_TEXT("Process::Wait returned unexpected pid."));
            return(false);
        }

        int result_code=0;

        if(WIFEXITED(status))
            result_code=WEXITSTATUS(status);
        else if(WIFSIGNALED(status))
            result_code=-WTERMSIG(status);
        else
        {
            PlatformLogError(OS_TEXT("Process::Wait received unknown child status."));
            return(false);
        }

        exit_code=result_code;
        exit_status_valid=true;
        pid=-1;
        return(true);
    }

    bool Process::GetExitCode(int &code) const
    {
        if(!exit_status_valid)
            return(false);

        code=exit_code;
        return(true);
    }

    bool Process::Kill()
    {
        if(pid<0)
            return(false);

        if(kill(pid,SIGKILL)!=0)
        {
            PlatformLogError(OS_TEXT("Process::Kill failed,error:")+OSString::numberOf(errno));
            return(false);
        }

        return(true);
    }

    bool Process::RequestTerminate()
    {
        if(pid<0)
            return(false);

        if(kill(pid,SIGINT)!=0)
        {
            PlatformLogError(OS_TEXT("Process::RequestTerminate failed,error:")+OSString::numberOf(errno));
            return(false);
        }

        return(true);
    }
}//namespace hgl
