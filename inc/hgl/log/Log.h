#pragma once

#include<hgl/type/String.h>
#include<hgl/log/LogCategory.h>
#include<hgl/log/LogLevel.h>
#include<hgl/object/ObjectIdentity.h>
#include<hgl/Charset.h>
#include<typeinfo>
#include<source_location>
#include<cstdarg>
#include<cstdint>
#include<format>

#ifdef HGL_SUPPORT_CHAR8_T
namespace std
{
    // HGL 的 u8char 在 C++20 char8_t 模式下是独立类型；std::format 只认 char/UTF-8 文本。
    // 为日志格式化提供只读适配，避免业务调用点到处写 reinterpret_cast。
    template<> struct formatter<hgl::u8char*,char> : formatter<const char*,char>
    {
        template<typename FormatContext>
        auto format(hgl::u8char *value,FormatContext &ctx) const
        {
            return formatter<const char*,char>::format(reinterpret_cast<const char*>(value),ctx);
        }
    };

    template<> struct formatter<const hgl::u8char*,char> : formatter<const char*,char>
    {
        template<typename FormatContext>
        auto format(const hgl::u8char *value,FormatContext &ctx) const
        {
            return formatter<const char*,char>::format(reinterpret_cast<const char*>(value),ctx);
        }
    };

    template<size_t N> struct formatter<hgl::u8char[N],char> : formatter<const char*,char>
    {
        template<typename FormatContext>
        auto format(const hgl::u8char (&value)[N],FormatContext &ctx) const
        {
            return formatter<const char*,char>::format(reinterpret_cast<const char*>(value),ctx);
        }
    };

    template<size_t N> struct formatter<const hgl::u8char[N],char> : formatter<const char*,char>
    {
        template<typename FormatContext>
        auto format(const hgl::u8char (&value)[N],FormatContext &ctx) const
        {
            return formatter<const char*,char>::format(reinterpret_cast<const char*>(value),ctx);
        }
    };
}//namespace std
#endif//HGL_SUPPORT_CHAR8_T

#if HGL_OS == HGL_OS_Windows
namespace std
{
    // Windows 下 HGL 的 os_char 是 wchar_t(UTF-16)；日志格式化统一转为 UTF-8 文本输出。
    template<> struct formatter<const wchar_t*,char> : formatter<string_view,char>
    {
        template<typename FormatContext>
        auto format(const wchar_t *value,FormatContext &ctx) const
        {
            const hgl::U8String u8=hgl::ToU8String(value?value:L"");
            return formatter<string_view,char>::format(
                string_view(reinterpret_cast<const char*>(u8.c_str()),static_cast<size_t>(u8.Length())),ctx);
        }
    };

    template<> struct formatter<wchar_t*,char> : formatter<const wchar_t*,char>
    {
        template<typename FormatContext>
        auto format(wchar_t *value,FormatContext &ctx) const
        {
            return formatter<const wchar_t*,char>::format(value,ctx);
        }
    };

    template<size_t N> struct formatter<const wchar_t[N],char> : formatter<const wchar_t*,char>
    {
        template<typename FormatContext>
        auto format(const wchar_t (&value)[N],FormatContext &ctx) const
        {
            return formatter<const wchar_t*,char>::format(value,ctx);
        }
    };

    template<size_t N> struct formatter<wchar_t[N],char> : formatter<const wchar_t*,char>
    {
        template<typename FormatContext>
        auto format(const wchar_t (&value)[N],FormatContext &ctx) const
        {
            return formatter<const wchar_t*,char>::format(value,ctx);
        }
    };
}//namespace std
#endif//HGL_OS == HGL_OS_Windows

namespace hgl::logger
{
    /**
    * 对像日志输出类
    */
    class ObjectLogger
    {
        const std::type_info * object_type_info      =nullptr;         ///< 所属对象类型信息(可为空：全局/匿名logger)

        ObjectLoggerId         object_logger_id      =InvalidObjectLoggerId; ///< 此logger实例的唯一ID
        LogCategoryId          category_id           =InvalidLogCategoryId;
        OSString               object_type_name;                       ///< 模块/类型名(来自typeid或手工命名)
        OSString               object_instance_name;                   ///< 开发者设置的人类可读实例名

        ObjectId               bound_object_id       =InvalidObjectId; ///< 绑定的宿主对象ID(未绑定为0)
        ObjectTypeId           bound_object_type_id  =InvalidObjectTypeId; ///< 绑定的宿主对象类型ID(未绑定为0)

        uint64                 module_message_count    =0;             ///< 当前logger已输出消息计数(用于时间采样)
        uint32                 time_output_interval    =100;           ///< 时间输出间隔(每N条输出一次时间，默认100)
        LogLevel               source_location_min_level=LogLevel::Error;///< 输出source_location的最低级别(默认Error)
        bool                   output_module_name      =false;         ///< 是否输出模块名前缀(默认关闭)
        bool                   output_level_name       =false;         ///< 是否输出日志级别前缀(默认关闭)

    public:

        ObjectLogger();                                                ///< 默认构造：全局logger语义
        ObjectLogger(const std::type_info *);                          ///< 按类型构造：自动提取类型名
        ObjectLogger(const os_char *name);                             ///< 按名称构造：用于模块logger
        ObjectLogger(const os_char *name,LogLevel default_level);
        ObjectLogger(const ObjectLogger &);
        ObjectLogger &operator=(const ObjectLogger &);

        virtual ~ObjectLogger()=default;                               ///< 虚析构：支持多态使用

        ObjectLoggerId GetLoggerId()const{return object_logger_id;}
        const OSString &GetLoggerTypeName()const { return object_type_name; }                    ///< 获取logger类型名
        LogCategoryId GetCategoryId()const{return category_id;}
        bool IsEnabled(LogLevel level)const{return IsLogEnabled(category_id,level);}

        /**
         * 将logger与宿主对象身份绑定，之后此logger输出的所有消息都会携带宿主对象ID/类型ID
         * @param object_id 宿主对象唯一ID(InvalidObjectId表示解绑)
         * @param type_id 宿主对象类型ID
         * @param cat_id 日志类别ID(InvalidLogCategoryId表示保持原类别)
         * @param type_name 宿主对象类型名(可为空，非空时同时更新logger类型名)
         */
        void BindObjectIdentity(const ObjectId object_id,const ObjectTypeId type_id,
                                const LogCategoryId cat_id=InvalidLogCategoryId,
                                const os_char *type_name=nullptr);

        const ObjectId     GetBoundObjectId()const{return bound_object_id;}                      ///< 获取绑定的宿主对象ID
        const ObjectTypeId GetBoundObjectTypeId()const{return bound_object_type_id;}             ///< 获取绑定的宿主对象类型ID
        const bool         IsBoundToObject()const{return bound_object_id!=InvalidObjectId;}       ///< 是否绑定到宿主对象

        const size_t   GetLoggerTypeHash()const { return object_type_info?object_type_info->hash_code():0; } ///< 获取类型哈希(空则0)

        void           SetLoggerInstanceName(const OSString &name) { object_instance_name=name; } ///< 设置可读实例名(不作为唯一身份)

        const OSString &GetLoggerInstanceName()const { return object_instance_name; }             ///< 获取实例名

        void           SetTimeOutputInterval(uint32 interval) { time_output_interval=interval>0?interval:1; } ///< 设置时间输出间隔(最小1)

        const uint32   GetTimeOutputInterval()const { return time_output_interval; }              ///< 获取时间输出间隔

        void           SetSourceLocationMinLevel(const LogLevel level) { source_location_min_level=level; }   ///< 设置source_location输出阈值

        const LogLevel GetSourceLocationMinLevel()const { return source_location_min_level; }     ///< 获取source_location输出阈值

        void           SetOutputModuleName(const bool value) { output_module_name=value; }         ///< 设置是否输出模块名

        const bool     IsOutputModuleName()const { return output_module_name; }                    ///< 查询模块名输出开关

        void           SetOutputLevelName(const bool value) { output_level_name=value; }           ///< 设置是否输出级别名

        const bool     IsOutputLevelName()const { return output_level_name; }                      ///< 查询级别名输出开关

public:

        void LogText(const std::source_location &sl,const LogLevel level,const U16String &text)
        {
            if(text.IsEmpty()||!IsEnabled(level))
                return;

            const U8String utf8_text=to_u8(text);
            const OSString os_text=ToOSString(utf8_text);
            LogString(sl,level,os_text.c_str(),static_cast<int>(os_text.Length()));
        }

    #define LOG_HELPER_DECL_U16_STRING(LEVEL_ENUM) \
        void LEVEL_ENUM(const std::source_location &sl,const U16String &text) \
        {   \
            LogText(sl,LogLevel::LEVEL_ENUM,text); \
        }

        LOG_HELPER_DECL_U16_STRING(Verbose)
        LOG_HELPER_DECL_U16_STRING(Debug)
        LOG_HELPER_DECL_U16_STRING(Info)
        LOG_HELPER_DECL_U16_STRING(Notice)
        LOG_HELPER_DECL_U16_STRING(Warning)
        LOG_HELPER_DECL_U16_STRING(Error)
        LOG_HELPER_DECL_U16_STRING(Fatal)

    #undef LOG_HELPER_DECL_U16_STRING

        void LogString(const std::source_location &,const LogLevel,const os_char *,const int);     ///< 预格式化原文入口：下发原始正文（前缀由 Sink 组装）

        void LogPrintf(const std::source_location &,const LogLevel,const u8char *,va_list);        ///< UTF-8格式化输出(va_list)

        /// C++20 std::format 核心入口：类型擦除后的 format_args；实现只在 ObjectLogger.cpp 实例化
        void LogVFormat(const std::source_location &,LogLevel,std::string_view fmt,std::format_args args);

        /// 下发已经格式化好的 UTF-8 正文（内部/扩展使用）
        void EmitRaw(const std::source_location &,LogLevel,const char *text,int length);

        /// C++20 类型安全格式日志：格式串在编译期检查，参数在调用点擦除为 format_args
        template<typename... Args>
        void LogFormat(const std::source_location &sl,const LogLevel level,
                       std::format_string<Args...> fmt,Args&&... args)
        {
            if(!IsEnabled(level))
                return;

            LogVFormat(sl,level,fmt.get(),std::make_format_args(args...));
        }

    #ifdef HGL_SUPPORT_CHAR8_T
        void LogString(const std::source_location &,const LogLevel,const char *,const size_t);     ///< char*直写入口(兼容char8_t场景)
        void LogPrintf(const std::source_location &,const LogLevel,const char *,va_list);          ///< char*格式化入口(兼容char8_t场景)
    #endif//HGL_SUPPORT_CHAR8_T

    #if HGL_OS == HGL_OS_Windows
        void LogPrintf(const std::source_location &,const LogLevel,const u16char *,va_list);       ///< Windows UTF-16格式化输出(va_list)
    #endif

    #define LOG_HELPER_DECL(LEVEL_ENUM,CHAR_TYPE) \
        void LEVEL_ENUM(const std::source_location &sl,const CHAR_TYPE *fmt,...) \
        {   \
            if(!fmt||!*fmt) return; \
        \
            va_list args;   \
        \
            va_start(args,fmt); \
            LogPrintf(sl,LogLevel::LEVEL_ENUM,fmt,args);  \
            va_end(args);   \
        }

    #define LOG_HELPER_DECL_CHAR(CHAR_TYPE)   \
        LOG_HELPER_DECL(Verbose,CHAR_TYPE)    \
        LOG_HELPER_DECL(Debug,CHAR_TYPE)    \
        LOG_HELPER_DECL(Info,CHAR_TYPE)       \
        LOG_HELPER_DECL(Notice,CHAR_TYPE)       \
        LOG_HELPER_DECL(Warning,CHAR_TYPE)    \
        LOG_HELPER_DECL(Error,CHAR_TYPE)      \
        LOG_HELPER_DECL(Fatal,CHAR_TYPE)

        LOG_HELPER_DECL_CHAR(u8char)

        #ifdef HGL_SUPPORT_CHAR8_T
            LOG_HELPER_DECL_CHAR(char)
        #endif//HGL_SUPPORT_CHAR8_T

    #if HGL_OS == HGL_OS_Windows
        LOG_HELPER_DECL_CHAR(u16char)
    #endif

    #undef LOG_HELPER_DECL_CHAR
    #undef LOG_HELPER_DECL
    };//ObjectLogger

    extern ObjectLogger GlobalLogger;///<全局日志对象

#define OBJECT_LOGGER   ::hgl::logger::ObjectLogger Log{&typeid(*this)};

#ifdef _DEBUG
    #define LogVerbose(...) this->Log.Verbose   (std::source_location::current(),__VA_ARGS__);
    #define LogDebug(...)   this->Log.Debug     (std::source_location::current(),__VA_ARGS__);
#else
    #define LogVerbose(...) {}
    #define LogDebug(...)   {}
#endif//

    #define LogInfo(...)    this->Log.Info      (std::source_location::current(),__VA_ARGS__);
    #define LogNotice(...)  this->Log.Notice    (std::source_location::current(),__VA_ARGS__);
    #define LogWarning(...) this->Log.Warning   (std::source_location::current(),__VA_ARGS__);
    #define LogError(...)   this->Log.Error     (std::source_location::current(),__VA_ARGS__);
    #define LogFatal(...)   this->Log.Fatal     (std::source_location::current(),__VA_ARGS__);

    // C++20 std::format 版本（编译期检查格式串；旧 printf 宏在迁移完成前保留）
    #define LogInfoF(...)    this->Log.LogFormat(std::source_location::current(),LogLevel::Info,__VA_ARGS__);
    #define LogNoticeF(...)  this->Log.LogFormat(std::source_location::current(),LogLevel::Notice,__VA_ARGS__);
    #define LogWarningF(...) this->Log.LogFormat(std::source_location::current(),LogLevel::Warning,__VA_ARGS__);
    #define LogErrorF(...)   this->Log.LogFormat(std::source_location::current(),LogLevel::Error,__VA_ARGS__);
    #define LogFatalF(...)   this->Log.LogFormat(std::source_location::current(),LogLevel::Fatal,__VA_ARGS__);
#ifdef _DEBUG
    #define LogVerboseF(...) this->Log.LogFormat(std::source_location::current(),LogLevel::Verbose,__VA_ARGS__);
    #define LogDebugF(...)   this->Log.LogFormat(std::source_location::current(),LogLevel::Debug,__VA_ARGS__);
#else
    #define LogVerboseF(...) {}
    #define LogDebugF(...)   {}
#endif//

    //全局日志对象的快捷方式

#ifdef _DEBUG
    #define GLogVerbose(...)    {::hgl::logger::GlobalLogger.Verbose   (std::source_location::current(),__VA_ARGS__);}
    #define GLogDebug(...)      {::hgl::logger::GlobalLogger.Debug     (std::source_location::current(),__VA_ARGS__);}
#else
    #define GLogVerbose(...)    {}
    #define GLogDebug(...)      {}
#endif//

    #define GLogInfo(...)       {::hgl::logger::GlobalLogger.Info      (std::source_location::current(),__VA_ARGS__);}
    #define GLogNotice(...)     {::hgl::logger::GlobalLogger.Notice    (std::source_location::current(),__VA_ARGS__);}
    #define GLogWarning(...)    {::hgl::logger::GlobalLogger.Warning   (std::source_location::current(),__VA_ARGS__);}
    #define GLogError(...)      {::hgl::logger::GlobalLogger.Error     (std::source_location::current(),__VA_ARGS__);}
    #define GLogFatal(...)      {::hgl::logger::GlobalLogger.Fatal     (std::source_location::current(),__VA_ARGS__);}

    #define GLogInfoF(...)      {::hgl::logger::GlobalLogger.LogFormat(std::source_location::current(),::hgl::LogLevel::Info,__VA_ARGS__);}
    #define GLogNoticeF(...)    {::hgl::logger::GlobalLogger.LogFormat(std::source_location::current(),::hgl::LogLevel::Notice,__VA_ARGS__);}
    #define GLogWarningF(...)   {::hgl::logger::GlobalLogger.LogFormat(std::source_location::current(),::hgl::LogLevel::Warning,__VA_ARGS__);}
    #define GLogErrorF(...)     {::hgl::logger::GlobalLogger.LogFormat(std::source_location::current(),::hgl::LogLevel::Error,__VA_ARGS__);}
    #define GLogFatalF(...)     {::hgl::logger::GlobalLogger.LogFormat(std::source_location::current(),::hgl::LogLevel::Fatal,__VA_ARGS__);}
#ifdef _DEBUG
    #define GLogVerboseF(...)   {::hgl::logger::GlobalLogger.LogFormat(std::source_location::current(),::hgl::LogLevel::Verbose,__VA_ARGS__);}
    #define GLogDebugF(...)     {::hgl::logger::GlobalLogger.LogFormat(std::source_location::current(),::hgl::LogLevel::Debug,__VA_ARGS__);}
#else
    #define GLogVerboseF(...)   {}
    #define GLogDebugF(...)     {}
#endif//

    #define DEFINE_LOGGER_MODULE(name) namespace hgl::logger{::hgl::logger::ObjectLogger Log##name(OS_TEXT(#name));}
    #define DEFINE_LOGGER_MODULE_WITH_LEVEL(name,level) namespace hgl::logger{::hgl::logger::ObjectLogger Log##name(OS_TEXT(#name),level);}
    #define EXTERN_LOGGER_MODULE(name) namespace hgl::logger{extern ::hgl::logger::ObjectLogger Log##name;}

    // 非类成员函数/静态函数日志绑定：
    // 用法：
    //   1) 在某处定义模块对象：DEFINE_LOGGER_MODULE(Render)
    //   2) 在需要输出的.cpp顶部绑定：USE_MODULE_LOGGER(Render)
    //   3) 在自由函数中直接使用：FLogInfo(...), FLogError(...)
    #define USE_MODULE_LOGGER(name) \
        namespace hgl::logger{extern ::hgl::logger::ObjectLogger Log##name;} \
        static inline ::hgl::logger::ObjectLogger &GetModuleLogger(){return ::hgl::logger::Log##name;}

#ifdef _DEBUG
    #define FLogVerbose(...)   {GetModuleLogger().Verbose(std::source_location::current(),__VA_ARGS__);}
    #define FLogDebug(...)     {GetModuleLogger().Debug  (std::source_location::current(),__VA_ARGS__);}
#else
    #define FLogVerbose(...)   {}
    #define FLogDebug(...)     {}
#endif//

    #define FLogInfo(...)      {GetModuleLogger().Info   (std::source_location::current(),__VA_ARGS__);}
    #define FLogNotice(...)    {GetModuleLogger().Notice (std::source_location::current(),__VA_ARGS__);}
    #define FLogWarning(...)   {GetModuleLogger().Warning(std::source_location::current(),__VA_ARGS__);}
    #define FLogError(...)     {GetModuleLogger().Error  (std::source_location::current(),__VA_ARGS__);}
    #define FLogFatal(...)     {GetModuleLogger().Fatal  (std::source_location::current(),__VA_ARGS__);}

    #define FLogInfoF(...)     {GetModuleLogger().LogFormat(std::source_location::current(),::hgl::LogLevel::Info,__VA_ARGS__);}
    #define FLogNoticeF(...)   {GetModuleLogger().LogFormat(std::source_location::current(),::hgl::LogLevel::Notice,__VA_ARGS__);}
    #define FLogWarningF(...)  {GetModuleLogger().LogFormat(std::source_location::current(),::hgl::LogLevel::Warning,__VA_ARGS__);}
    #define FLogErrorF(...)    {GetModuleLogger().LogFormat(std::source_location::current(),::hgl::LogLevel::Error,__VA_ARGS__);}
    #define FLogFatalF(...)    {GetModuleLogger().LogFormat(std::source_location::current(),::hgl::LogLevel::Fatal,__VA_ARGS__);}
#ifdef _DEBUG
    #define FLogVerboseF(...)  {GetModuleLogger().LogFormat(std::source_location::current(),::hgl::LogLevel::Verbose,__VA_ARGS__);}
    #define FLogDebugF(...)    {GetModuleLogger().LogFormat(std::source_location::current(),::hgl::LogLevel::Debug,__VA_ARGS__);}
#else
    #define FLogVerboseF(...)  {}
    #define FLogDebugF(...)    {}
#endif//

#ifdef _DEBUG
    #define MLogVerbose(name,...)   {::hgl::logger::Log##name.Verbose(std::source_location::current(),__VA_ARGS__);}
    #define MLogDebug(name,...)     {::hgl::logger::Log##name.Debug  (std::source_location::current(),__VA_ARGS__);}
#else
    #define MLogVerbose(name,...)   {}
    #define MLogDebug(name,...)     {}
#endif//

    #define MLogInfo(name,...)      {::hgl::logger::Log##name.Info   (std::source_location::current(),__VA_ARGS__);}
    #define MLogNotice(name,...)    {::hgl::logger::Log##name.Notice (std::source_location::current(),__VA_ARGS__);}
    #define MLogWarning(name,...)   {::hgl::logger::Log##name.Warning(std::source_location::current(),__VA_ARGS__);}
    #define MLogError(name,...)     {::hgl::logger::Log##name.Error  (std::source_location::current(),__VA_ARGS__);}
    #define MLogFatal(name,...)     {::hgl::logger::Log##name.Fatal  (std::source_location::current(),__VA_ARGS__);}

    #define MLogInfoF(name,...)     {::hgl::logger::Log##name.LogFormat(std::source_location::current(),::hgl::LogLevel::Info,__VA_ARGS__);}
    #define MLogNoticeF(name,...)   {::hgl::logger::Log##name.LogFormat(std::source_location::current(),::hgl::LogLevel::Notice,__VA_ARGS__);}
    #define MLogWarningF(name,...)  {::hgl::logger::Log##name.LogFormat(std::source_location::current(),::hgl::LogLevel::Warning,__VA_ARGS__);}
    #define MLogErrorF(name,...)    {::hgl::logger::Log##name.LogFormat(std::source_location::current(),::hgl::LogLevel::Error,__VA_ARGS__);}
    #define MLogFatalF(name,...)    {::hgl::logger::Log##name.LogFormat(std::source_location::current(),::hgl::LogLevel::Fatal,__VA_ARGS__);}
#ifdef _DEBUG
    #define MLogVerboseF(name,...)  {::hgl::logger::Log##name.LogFormat(std::source_location::current(),::hgl::LogLevel::Verbose,__VA_ARGS__);}
    #define MLogDebugF(name,...)    {::hgl::logger::Log##name.LogFormat(std::source_location::current(),::hgl::LogLevel::Debug,__VA_ARGS__);}
#else
    #define MLogVerboseF(name,...)  {}
    #define MLogDebugF(name,...)    {}
#endif//

    #define RETURN_FALSE            {GLogVerbose(   OS_TEXT("return(false)"));return(false);}
    #define RETURN_ERROR(v)         {GLogInfo(      OS_TEXT("return error(")+OSString::numberOf(v)+OS_TEXT(")"));return(v);}
    #define RETURN_ERROR_NULL       {GLogInfo(      OS_TEXT("return error(nullptr)"));return(nullptr);}

    #define RETURN_BOOL(proc)       {if(proc)return(true);RETURN_FALSE}

    #define IF_FALSE_RETURN(str)    if(!str)RETURN_FALSE;
}//namespace hgl::logger
