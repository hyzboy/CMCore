#include<hgl/filesystem/FileSystem.h>
#include<hgl/platform/PlatformLog.h>
#include<hgl/type/Smart.h>

#include <unistd.h>
#include <fcntl.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/stat.h>
#ifdef __linux__
#include <sys/syscall.h>
#endif
#include <string.h>
#include <errno.h>

namespace hgl
{
    namespace filesystem
    {
        namespace
        {
            bool WriteFileAll(int fd,const char *data,size_t size)
            {
                while(size>0)
                {
                    const ssize_t n=write(fd,data,size);
                    if(n>0)
                    {
                        data+=n;
                        size-=size_t(n);
                        continue;
                    }
                    if(n<0 && errno==EINTR)continue;
                    return(false);
                }
                return(true);
            }
        }

        bool FileCopy(const OSString &targetname,const OSString &sourcename)
        {
            if(targetname.IsEmpty()||sourcename.IsEmpty())
                return(false);

            const int src=open(sourcename.c_str(),O_RDONLY|O_CLOEXEC);
            if(src<0)return(false);

            const int dst=open(targetname.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0666);
            if(dst<0)
            {
                close(src);
                return(false);
            }

            bool ok=true;
            char buf[64*1024];

            while(ok)
            {
                ssize_t count;
                do
                {
                    count=read(src,buf,sizeof(buf));
                }
                while(count<0 && errno==EINTR);

                if(count==0)break;
                if(count<0)
                {
                    ok=false;
                    break;
                }
                if(!WriteFileAll(dst,buf,size_t(count)))
                {
                    ok=false;
                    break;
                }
            }

            if(close(dst)!=0)ok=false;
            if(close(src)!=0)ok=false;

            if(!ok)
                unlink(targetname.c_str());

            return(ok);
        }

        bool FileDelete(const OSString &filename)
        {
            return(unlink(filename.c_str())==0);
        }

        namespace
        {
            bool CopyFileExclusive(const OSString &targetname,const OSString &sourcename,mode_t mode)
            {
                const int src=open(sourcename.c_str(),O_RDONLY|O_CLOEXEC);
                if(src<0)return(false);

                const int dst=open(targetname.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,mode&0777);

                if(dst<0)
                {
                    close(src);
                    return(false);
                }

                bool ok=true;
                char buf[64*1024];

                while(ok)
                {
                    ssize_t count;

                    do
                    {
                        count=read(src,buf,sizeof(buf));
                    }
                    while(count<0&&errno==EINTR);

                    if(count==0)break;
                    if(count<0)
                    {
                        ok=false;
                        break;
                    }

                    if(!WriteFileAll(dst,buf,size_t(count)))
                    {
                        ok=false;
                        break;
                    }
                }

                if(close(dst)!=0)ok=false;
                if(close(src)!=0)ok=false;

                if(!ok)
                    unlink(targetname.c_str());

                return(ok);
            }
        }

        bool FileMove(const OSString &targetname,const OSString &sourcename)
        {
            if(sourcename.IsEmpty()||targetname.IsEmpty())
                return(false);

            struct stat source_st;

            if(lstat(sourcename.c_str(),&source_st)!=0)
                return(false);

            struct stat target_st;

            if(lstat(targetname.c_str(),&target_st)==0)
                return(false);

            if(errno!=ENOENT)
                return(false);

        #if defined(__linux__) && defined(SYS_renameat2)
            constexpr unsigned rename_noreplace=1;
            const long result=syscall(SYS_renameat2,AT_FDCWD,sourcename.c_str(),
                                      AT_FDCWD,targetname.c_str(),rename_noreplace);

            if(result==0)
                return(true);

            if(errno!=ENOSYS&&errno!=EINVAL&&errno!=EXDEV&&errno!=EOPNOTSUPP)
                return(false);
        #endif

            if(S_ISREG(source_st.st_mode)||S_ISLNK(source_st.st_mode))
            {
                if(link(sourcename.c_str(),targetname.c_str())==0)
                {
                    if(unlink(sourcename.c_str())==0)
                        return(true);

                    unlink(targetname.c_str());
                    return(false);
                }

                if(!S_ISREG(source_st.st_mode))
                    return(false);

                if(!CopyFileExclusive(targetname,sourcename,source_st.st_mode))
                    return(false);

                if(unlink(sourcename.c_str())==0)
                    return(true);

                unlink(targetname.c_str());
                return(false);
            }

            return(false);
        }

        bool FileRename(const OSString &newname,const OSString &oldname)
        {
            return(rename(oldname.c_str(),newname.c_str())==0);
        }

        bool FileExist(const OSString &filename)
        {
            return access(filename.c_str(),F_OK)>=0;
        }

        bool FileCanRead(const OSString &filename)
        {
            return access(filename.c_str(),R_OK)>=0;
        }

        bool FileCanWrite(const OSString &filename)
        {
            return access(filename.c_str(),W_OK)>=0;
        }

        bool FileCanExec(const OSString &filename)
        {
            return access(filename.c_str(),X_OK)>=0;
        }

        bool IsDirectory(const os_char *name)
        {
            struct stat buf;
            if(lstat(name,&buf)==-1)
                return(false);
            return S_ISDIR(buf.st_mode);
        }

        bool IsLink(const os_char *name)
        {
            struct stat buf;
            if(lstat(name,&buf)==-1)
                return(false);
            return S_ISLNK(buf.st_mode);
        }

        bool MakeDirectory(const os_char *name)
        {
            if(mkdir(name,S_IRWXU|S_IRWXG|S_IROTH|S_IXOTH)==0)
                return(true);

            if(errno==EEXIST && IsDirectory(name))
                return(true);

            PlatformLogWarning(OS_TEXT("Create Directory <")+OSString(name)+OS_TEXT("> failed,errno: ")+OSString::numberOf(errno));
            return(false);
        }

        os_char *GetRootPath(os_char *str)
        {
            if(!str || str[0]==0)
                return(str);
            if(str[0]==HGL_DIRECTORY_SEPARATOR)
                return(str+1);
            return(str);
        }

        bool DeletePath(const OSString &name)
        {
            return rmdir(name.c_str())==0;
        }

        bool GetCurrentPath(OSString &path)
        {
            long len=pathconf(".",_PC_PATH_MAX);
            if(len<=0)
                len=4096;

            AutoDeleteArray<char> buf(size_t(len)+1);
            if(!getcwd(buf.data(),size_t(len)+1))
                return(false);

            path=OSString(buf.data());
            return(true);
        }
    }//namespace filesystem
}//namespace hgl
