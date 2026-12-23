#pragma once

#include<hgl/type/String.h>
#include<hgl/log/LogLevel.h>
#include<source_location>

namespace hgl::platform
{
    /**
     * Low-level logging contract between the platform layer and CMCore.
     * Platform implementations report to registered sinks; CMCore owns formatting and output.
     */
    using PlatformLogOSSink=void (*)(LogLevel,const char *,const std::source_location &,const OSString &);
    using PlatformLogU16Sink=void (*)(LogLevel,const char *,const std::source_location &,const U16String &);
    using PlatformLogU8Sink=void (*)(LogLevel,const char *,const std::source_location &,const U8String &);
    using PlatformLogAnsiSink=void (*)(LogLevel,const char *,const std::source_location &,const AnsiString &);

    struct PlatformLogSinks
    {
        PlatformLogOSSink   os=nullptr;
        PlatformLogU16Sink  u16=nullptr;
        PlatformLogU8Sink   u8=nullptr;
        PlatformLogAnsiSink ansi=nullptr;
    };

    void SetPlatformLogSinks(const PlatformLogSinks &);

    void WriteLog(LogLevel,const char *,const std::source_location &,const OSString &);
#if HGL_OS != HGL_OS_Windows
    void WriteLog(LogLevel,const char *,const std::source_location &,const U16String &);
#endif
#ifdef HGL_SUPPORT_CHAR8_T
    void WriteLog(LogLevel,const char *,const std::source_location &,const U8String &);
#endif
#if HGL_OS == HGL_OS_Windows
    void WriteLog(LogLevel,const char *,const std::source_location &,const AnsiString &);
#endif
}//namespace hgl::platform

#ifdef _DEBUG
    #define PlatformLogVerbose(...)          ::hgl::platform::WriteLog(::hgl::LogLevel::Verbose,nullptr,std::source_location::current(),__VA_ARGS__)
    #define PlatformLogDebug(...)            ::hgl::platform::WriteLog(::hgl::LogLevel::Debug,nullptr,std::source_location::current(),__VA_ARGS__)
    #define PlatformModuleLogVerbose(module,...) ::hgl::platform::WriteLog(::hgl::LogLevel::Verbose,#module,std::source_location::current(),__VA_ARGS__)
    #define PlatformModuleLogDebug(module,...)   ::hgl::platform::WriteLog(::hgl::LogLevel::Debug,#module,std::source_location::current(),__VA_ARGS__)
#else
    #define PlatformLogVerbose(...)          do{}while(0)
    #define PlatformLogDebug(...)            do{}while(0)
    #define PlatformModuleLogVerbose(module,...) do{}while(0)
    #define PlatformModuleLogDebug(module,...)   do{}while(0)
#endif

#define PlatformLogInfo(...)                ::hgl::platform::WriteLog(::hgl::LogLevel::Info,nullptr,std::source_location::current(),__VA_ARGS__)
#define PlatformLogNotice(...)              ::hgl::platform::WriteLog(::hgl::LogLevel::Notice,nullptr,std::source_location::current(),__VA_ARGS__)
#define PlatformLogWarning(...)             ::hgl::platform::WriteLog(::hgl::LogLevel::Warning,nullptr,std::source_location::current(),__VA_ARGS__)
#define PlatformLogError(...)               ::hgl::platform::WriteLog(::hgl::LogLevel::Error,nullptr,std::source_location::current(),__VA_ARGS__)
#define PlatformLogFatal(...)               ::hgl::platform::WriteLog(::hgl::LogLevel::Fatal,nullptr,std::source_location::current(),__VA_ARGS__)

#define PlatformModuleLogInfo(module,...)      ::hgl::platform::WriteLog(::hgl::LogLevel::Info,#module,std::source_location::current(),__VA_ARGS__)
#define PlatformModuleLogNotice(module,...)    ::hgl::platform::WriteLog(::hgl::LogLevel::Notice,#module,std::source_location::current(),__VA_ARGS__)
#define PlatformModuleLogWarning(module,...)   ::hgl::platform::WriteLog(::hgl::LogLevel::Warning,#module,std::source_location::current(),__VA_ARGS__)
#define PlatformModuleLogError(module,...)     ::hgl::platform::WriteLog(::hgl::LogLevel::Error,#module,std::source_location::current(),__VA_ARGS__)
#define PlatformModuleLogFatal(module,...)     ::hgl::platform::WriteLog(::hgl::LogLevel::Fatal,#module,std::source_location::current(),__VA_ARGS__)

#define PLATFORM_RETURN_ERROR(value) do{PlatformLogInfo(OS_TEXT("return error(")+::hgl::OSString::numberOf(value)+OS_TEXT(")"));return(value);}while(0)