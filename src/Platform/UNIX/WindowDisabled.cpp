#include<hgl/platform/Window.h>

#include<hgl/platform/PlatformLog.h>
namespace hgl
{
    void InitNativeWindowSystem()
    {
        PlatformLogWarning(OS_TEXT("Native window backend is disabled or unavailable in this build."));
    }

    Window *CreateRenderWindow(const OSString &)
    {
        PlatformLogWarning(OS_TEXT("Native window backend is disabled or unavailable in this build."));
        return(nullptr);
    }
}//namespace hgl
