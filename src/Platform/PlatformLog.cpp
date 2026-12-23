#include<hgl/platform/PlatformLog.h>

namespace hgl::platform
{
    namespace
    {
        PlatformLogSinks g_sinks;
    }//namespace

    void SetPlatformLogSinks(const PlatformLogSinks &sinks)
    {
        g_sinks=sinks;
    }

    void WriteLog(const LogLevel level,const char *module,const std::source_location &sl,const OSString &text)
    {
        if(g_sinks.os)
            g_sinks.os(level,module,sl,text);
    }

#if HGL_OS != HGL_OS_Windows
    void WriteLog(const LogLevel level,const char *module,const std::source_location &sl,const U16String &text)
    {
        if(g_sinks.u16)
            g_sinks.u16(level,module,sl,text);
    }
#endif

#ifdef HGL_SUPPORT_CHAR8_T
    void WriteLog(const LogLevel level,const char *module,const std::source_location &sl,const U8String &text)
    {
        if(g_sinks.u8)
            g_sinks.u8(level,module,sl,text);
    }
#endif

#if HGL_OS == HGL_OS_Windows
    void WriteLog(const LogLevel level,const char *module,const std::source_location &sl,const AnsiString &text)
    {
        if(g_sinks.ansi)
            g_sinks.ansi(level,module,sl,text);
    }
#endif
}//namespace hgl::platform