#include<hgl/type/String.h>
#include<unistd.h>
#include<pwd.h>
#include<stdlib.h>

namespace hgl
{
    namespace filesystem
    {
        static bool ReadCurrentProgramPath(os_char *path,const size_t path_size,int &out_len)
        {
            const ssize_t len=readlink("/proc/self/exe",path,path_size-1);

            if(len<=0 || size_t(len)>=path_size)
                return(false);

            path[len]=0;
            out_len=int(len);
            return(true);
        }

        bool GetLocalAppdataPath(OSString &result)
        {
            const char *xdg_data_home=getenv("XDG_DATA_HOME");

            if(xdg_data_home && xdg_data_home[0]=='/')
            {
                result=xdg_data_home;
                return(true);
            }

            struct passwd pwd;
            struct passwd *pw_result=nullptr;
            char *buf=nullptr;
            size_t bufsize=sysconf(_SC_GETPW_R_SIZE_MAX);

            if(bufsize==size_t(-1) || bufsize==0)
                bufsize=16384;

            buf=(char *)malloc(bufsize);

            if(!buf)
                return(false);

            const int rc=getpwuid_r(getuid(),&pwd,buf,bufsize,&pw_result);

            if(rc!=0 || !pw_result || !pw_result->pw_dir || !pw_result->pw_dir[0])
            {
                free(buf);
                return(false);
            }

            result=pw_result->pw_dir;
            result += "/.local/share";

            free(buf);
            return(true);
        }

        /**
        * 取得当前程序完整路径名称
        */
        bool GetCurrentProgram(OSString &result)
        {
            os_char path[HGL_MAX_PATH];
            int len=0;

            if(!ReadCurrentProgramPath(path,HGL_MAX_PATH,len))
                return(false);

            result.fromString(path,len);
            return(true);
        }

        /**
         * 取得当前程序所在路径
         */
        bool GetCurrentProgramPath(OSString &result)
        {
            os_char path[HGL_MAX_PATH];
            int len=0;

            if(!ReadCurrentProgramPath(path,HGL_MAX_PATH,len))
                return(false);

            int slash=len-1;

            while(slash>=0 && path[slash]!=HGL_DIRECTORY_SEPARATOR)
                --slash;

            if(slash<0)
                return(false);

            if(slash==0)
            {
                result=OS_TEXT("/");
                return(true);
            }

            result.fromString(path,slash);
            return(true);
        }
    }//namespace filesystem
}//namespace hgl

