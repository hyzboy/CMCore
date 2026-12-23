#include<hgl/filesystem/FileSystem.h>
#include<hgl/io/FileInputStream.h>
#include<hgl/io/FileOutputStream.h>
#include<hgl/log/Log.h>
#include<hgl/platform/Platform.h>

#ifdef _WIN32
#include<process.h>
#else
#include<unistd.h>
#endif

using namespace hgl;
using namespace hgl::filesystem;

namespace
{
    bool WriteFile(const OSString &path,const char *text)
    {
        io::FileOutputStream fos;

        if(!fos.CreateTrunc(path))
            return(false);

        const int length=static_cast<int>(strlen(text));
        return fos.Write(text,length)==length;
    }

    bool FileEquals(const OSString &path,const char *expected)
    {
        io::OpenFileInputStream fis(path);

        if(!fis)
            return(false);

        const int64 size=fis->GetSize();
        const int expected_size=static_cast<int>(strlen(expected));

        if(size!=expected_size)
            return(false);

        if(size==0)
            return(true);

        char buf[64];
        return fis->Read(buf,expected_size)==expected_size&&memcmp(buf,expected,expected_size)==0;
    }

    int Fail(const char *name,int code)
    {
        GLogError(u8"FileMoveTest failed: %s",name);
        return(code);
    }
}

int main()
{
    OSString cwd;

    if(!GetCurrentPath(cwd))
        return(Fail("current path",1));

#ifdef _WIN32
    const int pid=_getpid();
#else
    const int pid=getpid();
#endif

    const OSString dir=JoinPathWithFilename(cwd,OS_TEXT("cmcore_filemove_test_")+OSString::numberOf(pid));

    const OSString source=JoinPathWithFilename(dir,OS_TEXT("source.txt"));
    const OSString target=JoinPathWithFilename(dir,OS_TEXT("target.txt"));
    const OSString missing=JoinPathWithFilename(dir,OS_TEXT("missing.txt"));
    const OSString absent=JoinPathWithFilename(dir,OS_TEXT("absent.txt"));

    auto Cleanup=[&]()
    {
        FileDelete(source);
        FileDelete(target);
        FileDelete(missing);
        FileDelete(absent);
        DeletePath(dir);
    };

    Cleanup();

    if(!MakePath(dir))
        return(Fail("create test directory",2));

    int result=0;

    if(!WriteFile(source,"source-A")||!FileMove(target,source)||FileExist(source)||
       !FileEquals(target,"source-A"))
        result=Fail("move to absent target",3);

    if(result==0)
    {
        if(!WriteFile(source,"source-B")||!WriteFile(target,"target-B")||
           FileMove(target,source)||!FileEquals(source,"source-B")||!FileEquals(target,"target-B"))
            result=Fail("existing target must be preserved",4);
    }

    if(result==0)
    {
        if(FileMove(absent,missing)||FileExist(absent))
            result=Fail("missing source",5);
    }

    if(result==0)
    {
        if(FileMove(target,target)||!FileEquals(target,"target-B"))
            result=Fail("same source and target",6);
    }

    if(result==0)
    {
        if(FileMove(OSString(),source)||FileMove(target,OSString())||!FileEquals(target,"target-B"))
            result=Fail("empty path",7);
    }

    Cleanup();
    return(result);
}
