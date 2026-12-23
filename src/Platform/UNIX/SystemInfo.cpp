#include<hgl/platform/SystemInfo.h>
#include<hgl/filesystem/FileSystem.h>
#include<string.h>
#include<unistd.h>
#include<pwd.h>
#include<stdlib.h>
#include<sys/stat.h>

namespace hgl
{
    MemInfo::MemInfo()
    {
        memset(this,0,sizeof(MemInfo));
    }

    SystemInfo::SystemInfo()
    {
        memset(os_name,0,sizeof(os_name));
    }

    namespace
    {
        bool ReadHomePath(OSString &result)
        {
            struct passwd pwd;
            struct passwd *pw_result=nullptr;
            size_t bufsize=sysconf(_SC_GETPW_R_SIZE_MAX);

            if(bufsize==size_t(-1) || bufsize==0)
                bufsize=16384;

            char *buf=(char *)malloc(bufsize);
            if(!buf)return(false);

            const int rc=getpwuid_r(getuid(),&pwd,buf,bufsize,&pw_result);
            const bool ok=(rc==0 && pw_result && pw_result->pw_dir && pw_result->pw_dir[0]);

            if(ok)
                result=pw_result->pw_dir;

            free(buf);
            return(ok);
        }
    }

    void GetOSPath(SystemPath &cp)
    {
        filesystem::GetCurrentPath(cp.work);
        filesystem::GetCurrentProgramPath(cp.cur_app);

        cp.os=OS_TEXT("/");
        cp.osfont=OS_TEXT("/usr/share/fonts");

        struct stat st;
        if(stat("/usr/lib64",&st)==0 && S_ISDIR(st.st_mode))
            cp.library=OS_TEXT("/usr/lib64");
        else
            cp.library=OS_TEXT("/usr/lib");

        cp.common_data=OS_TEXT("/usr/share");
        cp.local_data=OS_TEXT("/usr/local");

        const char *tmp=getenv("TMPDIR");
        cp.temp=(tmp && tmp[0]=='/')?tmp:"/tmp";

        if(!filesystem::GetLocalAppdataPath(cp.mydata))
        {
            OSString home;
            if(ReadHomePath(home))
                cp.mydata=home+OS_TEXT("/.local/share");
        }

        OSString home;
        if(ReadHomePath(home))
        {
            cp.myprogram=home+OS_TEXT("/bin");
            cp.mydesktop=home+OS_TEXT("/Desktop");
        }

        cp.desktop=OS_TEXT("/usr/share/desktop-directories");
    }

    bool InitOSupport()
    {
        return(true);
    }
}//namespace hgl
