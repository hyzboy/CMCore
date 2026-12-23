#include<hgl/io/FileAccess.h>
#include<hgl/platform/PlatformLog.h>
#include<unistd.h>
#include<stdlib.h>
#include<fcntl.h>
#include<errno.h>

namespace hgl
{
    namespace io
    {
        bool FileAccess::CreateTemp()
        {
            char template_filename[HGL_MAX_PATH]="/tmp/hglXXXXXX";

            fp=mkstemp(template_filename);

            if(fp==-1)
                return(false);

            filename=template_filename;
            mode=FileOpenMode::Create;

            return(true);
        }

        int OpenFile(const os_char *fn,FileOpenMode fom)
        {
            int fp;

            if(fom==FileOpenMode::Create       )fp=hgl_open64(fn,O_WRONLY|O_CREAT|O_EXCL,   S_IRUSR|S_IWUSR|S_IRGRP|S_IROTH);else
            if(fom==FileOpenMode::CreateTrunc  )fp=hgl_open64(fn,O_WRONLY|O_CREAT|O_TRUNC,   S_IRUSR|S_IWUSR|S_IRGRP|S_IROTH);else
            if(fom==FileOpenMode::OnlyRead     )fp=hgl_open64(fn,O_RDONLY  );else
            if(fom==FileOpenMode::OnlyWrite    )fp=hgl_open64(fn,O_WRONLY  );else
            if(fom==FileOpenMode::ReadWrite    )fp=hgl_open64(fn,O_RDWR    );else
            if(fom==FileOpenMode::Append       )fp=hgl_open64(fn,O_APPEND  );else
            {
                PlatformLogError(OSString(OS_TEXT("UNIX,FileAccess,OpenFile("))+fn+OS_TEXT(") mode error: ")+OSString::numberOf(uint(fom)));
                PLATFORM_RETURN_ERROR(-1);
            }

            if(fp==-1)
            {
                PlatformLogError(OSString(OS_TEXT("UNIX,FileAccess,OpenFile("))+fn+OS_TEXT(") open return error: ")+OSString::numberOf(errno));
            }

            return fp;
        }

        void CloseFile(int fp)
        {
            close(fp);
        }

        int64 FileAccess::Read(int64 offset,void *buf,int64 size)
        {
            if(!CanRead())return(-1);

            return hgl_pread64(fp,buf,size,offset);
        }

        int64 FileAccess::Write(int64 offset,const void *buf,int64 size)
        {
            if(!CanWrite())return(-1);

            return hgl_pwrite64(fp,buf,size,offset);
        }
    }//namespace io
}//namespace hgl
