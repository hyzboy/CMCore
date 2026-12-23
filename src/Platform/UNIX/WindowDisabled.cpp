#include<hgl/platform/Window.h>

#include<hgl/log/Log.h>

namespace hgl
{
    void InitNativeWindowSystem()
    {
        GLogWarning(OS_TEXT("Native window backend is disabled or unavailable in this build."));
    }

    Window *CreateRenderWindow(const OSString &)
    {
        GLogWarning(OS_TEXT("Native window backend is disabled or unavailable in this build."));
        return(nullptr);
    }
}//namespace hgl
