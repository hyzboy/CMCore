#include<hgl/log/Log.h>
#include<hgl/log/LogMessage.h>
#include<hgl/platform/PlatformLog.h>
#include<hgl/Charset.h>
#include<hgl/type/StdString.h>
#include<hgl/time/DateTime.h>
#include<hgl/time/Time.h>
#include<hgl/thread/ThreadIdentity.h>
#include<hgl/sync/Atomic.h>
#include<hgl/sync/Mutex.h>
#include<hgl/type/UnorderedMap.h>
#include<hgl/type/ManagedArray.h>
#include<cstdarg>
#include<cstring>
#include<chrono>
#include<hgl/log/RingBufferLogger.h>
#include<hgl/utf.h>
#include<format>
#include<string>
#include<string_view>
#include<vector>

namespace hgl::logger
{
    void LogOutput(const LogMessage &msg);

    static hgl::atom_uint64 GlobalLogSequence=0;
    static hgl::atom_uint64 GlobalObjectLoggerId=0;
    static hgl::atom_uint64 GlobalLogFrameSerial=0;
    static hgl::atom_bool   GlobalLogTimestampEnabled{true};
    static thread_local OSString CurrentLogThreadName;

    namespace
    {
        hgl::Mutex &LogThreadNamesMutex()
        {
            static hgl::Mutex mutex;
            return mutex;
        }

        hgl::UnorderedMap<uint64,OSString> &LogThreadNames()
        {
            static hgl::UnorderedMap<uint64,OSString> names;
            return names;
        }
    }//namespace

    void SetLogFrameSerial(const uint64 frame_serial)
    {
        GlobalLogFrameSerial=frame_serial;
    }

    uint64 GetLogFrameSerial()
    {
        return GlobalLogFrameSerial;
    }

    void SetLogTimestampEnabled(const bool enabled)
    {
        GlobalLogTimestampEnabled=enabled;
    }

    bool IsLogTimestampEnabled()
    {
        return GlobalLogTimestampEnabled.load();
    }

    uint64 GetLogBootWallTimeUs()
    {
        static const uint64 boot_wall_time_us=[]()->uint64
        {
            using namespace std::chrono;
            const uint64 wall_now=static_cast<uint64>(
                duration_cast<microseconds>(system_clock::now().time_since_epoch()).count());
            const uint64 uptime_now=hgl::GetUptimeUs();
            return wall_now>uptime_now?wall_now-uptime_now:0;
        }();
        return boot_wall_time_us;
    }

    void SetCurrentLogThreadName(const os_char *name)
    {
        if(name&&*name)
            CurrentLogThreadName=OSString(name);
        else
            CurrentLogThreadName.Clear();

        const uint64 tid=hgl::CurrentThreadID();
        MutexLock lock(&LogThreadNamesMutex());
        auto &names=LogThreadNames();

        if(CurrentLogThreadName.IsEmpty())
        {
            names.DeleteByKey(tid);
            return;
        }

        if(!names.Update(tid,CurrentLogThreadName))
            names.Add(tid,CurrentLogThreadName);
    }

    const OSString &GetCurrentLogThreadName()
    {
        return CurrentLogThreadName;
    }

    bool GetLogThreadName(const uint64 thread_id,OSString &out)
    {
        MutexLock lock(&LogThreadNamesMutex());
        const OSString *name=LogThreadNames().GetValuePointer(thread_id);
        if(!name)
            return false;

        out=*name;
        return true;
    }

    int GetLogThreadCount()
    {
        MutexLock lock(&LogThreadNamesMutex());
        return LogThreadNames().GetCount();
    }

    bool GetLogThreadByIndex(const int index,uint64 &id,OSString &out)
    {
        MutexLock lock(&LogThreadNamesMutex());
        hgl::UnorderedMap<uint64,OSString> &names=LogThreadNames();
        if(index<0||index>=names.GetCount())
            return false;

        int current=0;
        for(const auto &item:names)
        {
            if(current++==index)
            {
                id=item.first;
                out=item.second;
                return true;
            }
        }

        return false;
    }

    static ObjectLoggerId CreateObjectLoggerId()
    {
        return ++GlobalObjectLoggerId;
    }

    namespace
    {
        hgl::Mutex &LogEmitMutex()
        {
            static hgl::Mutex mutex;
            return mutex;
        }

        inline OSString GetLogLevelText(const LogLevel level)
        {
            switch(level)
            {
                case LogLevel::Verbose: return OS_TEXT("Verbose");
                case LogLevel::Debug:   return OS_TEXT("Debug");
                case LogLevel::Info:    return OS_TEXT("Info");
                case LogLevel::Notice:  return OS_TEXT("Notice");
                case LogLevel::Warning: return OS_TEXT("Warning");
                case LogLevel::Error:   return OS_TEXT("Error");
                case LogLevel::Fatal:   return OS_TEXT("Fatal");
                default:                return OS_TEXT("Unknown");
            }
        }

        inline const char *GetFileNameOnly(const char *path)
        {
            if(!path||!*path)
                return nullptr;

            const char *s1=std::strrchr(path,'/');
            const char *s2=std::strrchr(path,'\\');
            const char *s=s1>s2?s1:s2;

            return s?s+1:path;
        }

        inline OSString BuildDateTimeString()
        {
            CalendarDate d;
            TimeOfDay t;

            ToDateTime(d,t);

            return  OSString::numberOf(d.GetYear()) +OS_TEXT("-")+
                    OSString::numberOf(d.GetMonth())+OS_TEXT("-")+
                    OSString::numberOf(d.GetDay())  +OS_TEXT(" ")+
                    OSString::numberOf(t.GetHour()) +OS_TEXT(":")+
                    OSString::numberOf(t.GetMinute())+OS_TEXT(":")+
                    OSString::numberOf(t.GetSecond());
        }
    }//namespace

    ObjectLogger GlobalLogger;///<全局日志对象
}//namespace hgl::logger

namespace hgl::logger
{
    ObjectLogger::ObjectLogger()
    {
        object_logger_id=CreateObjectLoggerId();
        object_type_info=nullptr;
        object_type_name=OSString(OS_TEXT("Global"));
        object_instance_name.Clear();
        category_id=RegisterLogCategory(object_type_name,LogLevel::Verbose);
    }

    ObjectLogger::ObjectLogger(const std::type_info *info):object_type_info(info)
    {
        object_logger_id=CreateObjectLoggerId();
        object_type_name=info?ToOSString(info->name()):OSString(OS_TEXT("?"));

        object_instance_name.Clear();
        category_id=RegisterLogCategory(object_type_name,LogLevel::Verbose);
    }

    ObjectLogger::ObjectLogger(const os_char *name)
        :ObjectLogger(name,LogLevel::Verbose)
    {
    }

    ObjectLogger::ObjectLogger(const os_char *name,const LogLevel default_level)
    {
        object_logger_id=CreateObjectLoggerId();
        object_type_info=nullptr;

        object_type_name=name?OSString(name):OSString(OS_TEXT("?"));
        object_instance_name.Clear();
        category_id=RegisterLogCategory(object_type_name,default_level);
    }

    ObjectLogger::ObjectLogger(const ObjectLogger &other)
        :object_type_info(other.object_type_info),
         object_logger_id(CreateObjectLoggerId()),
         category_id(other.category_id),
         object_type_name(other.object_type_name),
         object_instance_name(other.object_instance_name),
         bound_object_id(other.bound_object_id),
         bound_object_type_id(other.bound_object_type_id),
         module_message_count(other.module_message_count),
         time_output_interval(other.time_output_interval),
         source_location_min_level(other.source_location_min_level),
         output_module_name(other.output_module_name),
         output_level_name(other.output_level_name)
    {
    }

    ObjectLogger &ObjectLogger::operator=(const ObjectLogger &other)
    {
        if(this==&other)
            return *this;

        object_type_info=other.object_type_info;
        category_id=other.category_id;
        object_type_name=other.object_type_name;
        object_instance_name=other.object_instance_name;
        bound_object_id=other.bound_object_id;
        bound_object_type_id=other.bound_object_type_id;
        module_message_count=other.module_message_count;
        time_output_interval=other.time_output_interval;
        source_location_min_level=other.source_location_min_level;
        output_module_name=other.output_module_name;
        output_level_name=other.output_level_name;

        return *this;
    }

    void ObjectLogger::BindObjectIdentity(const ObjectId object_id,const ObjectTypeId type_id,
                                          const LogCategoryId cat_id,const os_char *type_name)
    {
        bound_object_id      =object_id;
        bound_object_type_id =type_id;

        if(cat_id!=InvalidLogCategoryId)
            category_id=cat_id;

        if(type_name&&*type_name)
            object_type_name=OSString(type_name);
    }

    namespace
    {
        OSString BuildLogPrefix(const LogMessageMeta &meta)
        {
            if(meta.raw_text)
                return OSString();

            OSString prefix=OS_TEXT("[#")+OSString::numberOf(meta.sequence_id)+OS_TEXT("]");
            prefix+=OS_TEXT("[ObjectLogger:")+OSString::numberOf(meta.object_logger_id)+OS_TEXT("]");

            if(!meta.object_instance_name.IsEmpty())
            {
                prefix+=OS_TEXT("[");
                prefix+=meta.object_instance_name;
                prefix+=OS_TEXT("]");
            }

            if(meta.include_timestamp&&GlobalLogTimestampEnabled.load())
            {
                prefix+=OS_TEXT("[");
                prefix+=BuildDateTimeString();
                prefix+=OS_TEXT("]");
            }

            if(meta.output_module_name && meta.object_instance_name.IsEmpty())
            {
                prefix+=OS_TEXT("[");
                prefix+=(meta.object_type_name&&*meta.object_type_name)
                        ? OSString(meta.object_type_name)
                        : OSString(OS_TEXT("Global"));
                prefix+=OS_TEXT("]");
            }

            if(meta.output_level_name)
            {
                prefix+=OS_TEXT("[");
                prefix+=GetLogLevelText(meta.level);
                prefix+=OS_TEXT("]");
            }

            if(meta.include_source_location)
            {
                const char *file_name=GetFileNameOnly(meta.source_location.file_name());

                if(file_name&&*file_name)
                {
                    prefix+=OS_TEXT("[");
                    prefix+=ToOSString(file_name);
                    prefix+=OS_TEXT(":");
                    prefix+=OSString::numberOf(uint(meta.source_location.line()));
                    prefix+=OS_TEXT("]");
                }
            }

            prefix+=OS_TEXT(" ");
            return prefix;
        }
    }//namespace

    U8String FormatLogLineUtf8(const LogMessage &msg)
    {
        const OSString prefix=BuildLogPrefix(msg.meta);
        const U8String prefix_u8=ToU8String(prefix);

        if(msg.text.message_u8&&msg.text.message_u8_length>0)
            return (prefix_u8.IsEmpty()?U8String():prefix_u8) + U8String(msg.text.message_u8,msg.text.message_u8_length);

        if(msg.text.message_u16&&msg.text.message_u16_length>0)
            return (prefix_u8.IsEmpty()?U8String():prefix_u8) + to_u8(msg.text.message_u16,msg.text.message_u16_length);

        return prefix_u8;
    }

    U16String FormatLogLineUtf16(const LogMessage &msg)
    {
        const U8String u8=FormatLogLineUtf8(msg);
        return to_u16(u8);
    }

    void ObjectLogger::EmitRaw(const std::source_location &sl,const LogLevel level,const char *text,const int length)
    {
        if(!text||length<=0||!IsEnabled(level))
            return;

        MutexLock emit_lock(&LogEmitMutex());

        const uint64 seq=++GlobalLogSequence;
        const uint64 module_seq=++module_message_count;

        LogMessage msg;
        msg.meta.object_logger_id     =object_logger_id;
        msg.meta.object_id            =bound_object_id;
        msg.meta.object_type_id       =bound_object_type_id;
        msg.meta.category_id          =category_id;
        msg.meta.object_type_info     =object_type_info;
        msg.meta.object_instance_name =object_instance_name;
        msg.meta.category_name        =object_type_name.c_str();
        msg.meta.object_type_name     =object_type_name.IsEmpty()?OS_TEXT("Global"):object_type_name.c_str();
        const bool timestamp_enabled=GlobalLogTimestampEnabled.load();
        msg.meta.sequence_id          =seq;
        msg.meta.timestamp_us         =timestamp_enabled?hgl::GetUptimeUs():0;
        msg.meta.thread_id            =hgl::CurrentThreadID();
        msg.meta.frame_serial         =GetLogFrameSerial();
        if(!CurrentLogThreadName.IsEmpty())
            msg.meta.thread_name      =CurrentLogThreadName;
        msg.meta.source_location      =sl;
        msg.meta.level                =level;
        msg.meta.message_encoding     =LogTextEncoding::UTF8;
        msg.meta.include_timestamp    =timestamp_enabled&&(time_output_interval>0&&(module_seq%time_output_interval)==0);
        msg.meta.include_source_location=(int(level)>=int(source_location_min_level));
        msg.meta.output_module_name   =output_module_name;
        msg.meta.output_level_name    =output_level_name;
        msg.text.message_u8           =reinterpret_cast<const u8char *>(text);
        msg.text.message_u8_length    =length;
        msg.text.message_u16          =nullptr;
        msg.text.message_u16_length   =0;

        LogOutput(msg);
    }

    void ObjectLogger::LogString(const std::source_location &sl,const LogLevel level,const os_char *str,const int size)
    {
        if(!str||size<=0)
            return;

        const OSString text(str,size);
        const U8String utf8=ToU8String(text);

        EmitRaw(sl,level,reinterpret_cast<const char *>(utf8.c_str()),static_cast<int>(utf8.Length()));
    }

    void ObjectLogger::LogPrintf(const std::source_location &sl,const LogLevel level,const u8char *fmt, va_list args)
    {
        if(!fmt||!*fmt||!IsEnabled(level))return;
        va_list args_copy;
        va_copy(args_copy,args);
        const int len=std::vsnprintf(nullptr,0,(const char *)fmt,args_copy);
        va_end(args_copy);

        if(len>0)
        {
            thread_local std::vector<char> buffer;
            buffer.resize(static_cast<size_t>(len)+1);

            std::vsnprintf(buffer.data(),static_cast<size_t>(len)+1,(const char *)fmt,args);

            EmitRaw(sl,level,buffer.data(),len);
        }
    }

#ifdef HGL_SUPPORT_CHAR8_T
    void ObjectLogger::LogPrintf(const std::source_location &sl,const LogLevel level,const char *fmt, va_list args)
    {
        LogPrintf(sl,level,(const u8char *)fmt,args);
    }
#endif//HGL_SUPPORT_CHAR8_T

#if HGL_OS == HGL_OS_Windows
    void ObjectLogger::LogPrintf(const std::source_location &sl,const LogLevel level,const u16char *fmt, va_list args)
    {
        if(!fmt||!*fmt||!IsEnabled(level))return;
        va_list args_copy;
        va_copy(args_copy,args);
        const int len=std::vswprintf(nullptr,0,fmt,args_copy);
        va_end(args_copy);

        if(len>0)
        {
            thread_local std::vector<u16char> buffer;
            buffer.resize(static_cast<size_t>(len)+1);
            std::vswprintf(buffer.data(),static_cast<size_t>(len)+1,fmt,args);

            const U8String utf8=to_u8(U16String(buffer.data(),len));
            EmitRaw(sl,level,reinterpret_cast<const char *>(utf8.c_str()),static_cast<int>(utf8.Length()));
        }
    }
#endif

    void ObjectLogger::LogVFormat(const std::source_location &sl,const LogLevel level,
                                   std::string_view fmt,std::format_args args)
    {
        if(!IsEnabled(level))
            return;

        thread_local std::string buffer;
        buffer.clear();
        std::vformat_to(std::back_inserter(buffer),fmt,args);

        EmitRaw(sl,level,buffer.data(),static_cast<int>(buffer.size()));
    }

    namespace
    {
        hgl::Mutex &LogFileNameTableMutex()
        {
            static hgl::Mutex mutex;
            return mutex;
        }

        hgl::UnorderedMap<uint64,uint32> &LogFileNamePtrMap()
        {
            static hgl::UnorderedMap<uint64,uint32> map;
            return map;
        }

        hgl::ManagedArray<AnsiString> &LogFileNameTable()
        {
            static hgl::ManagedArray<AnsiString> names;
            return names;
        }
    }//namespace

    uint32 LogInternFileName(const char *file_name)
    {
        if(!file_name||!*file_name)
            return 0;

        const uint64 ptr_key=reinterpret_cast<uint64>(file_name);
        MutexLock lock(&LogFileNameTableMutex());

        hgl::UnorderedMap<uint64,uint32> &ptr_map=LogFileNamePtrMap();
        hgl::ManagedArray<AnsiString> &names=LogFileNameTable();

        if(const uint32 *cached=ptr_map.GetValuePointer(ptr_key))
        {
            if(*cached>=1&&*cached<=static_cast<uint32>(names.GetCount())&&
               strcmp(names[*cached-1]->c_str(),file_name)==0)
                return *cached;
        }

        for(int i=0;i<names.GetCount();++i)
        {
            if(strcmp(names[i]->c_str(),file_name)==0)
            {
                const uint32 id=static_cast<uint32>(i+1);
                if(!ptr_map.Update(ptr_key,id))
                    ptr_map.Add(ptr_key,id);
                return id;
            }
        }

        names.Create(file_name);
        const uint32 id=static_cast<uint32>(names.GetCount());
        if(!ptr_map.Update(ptr_key,id))
            ptr_map.Add(ptr_key,id);
        return id;
    }

    bool GetLogFileNameById(const uint32 id,AnsiString &out)
    {
        if(id==0)
            return false;

        MutexLock lock(&LogFileNameTableMutex());
        hgl::ManagedArray<AnsiString> &names=LogFileNameTable();
        if(id>static_cast<uint32>(names.GetCount()))
            return false;

        out=*names[id-1];
        return true;
    }

    int GetLogFileNameCount()
    {
        MutexLock lock(&LogFileNameTableMutex());
        return LogFileNameTable().GetCount();
    }

    bool GetLogFileNameByIndex(const int index,uint32 &id,AnsiString &out)
    {
        MutexLock lock(&LogFileNameTableMutex());
        hgl::ManagedArray<AnsiString> &names=LogFileNameTable();
        if(index<0||index>=names.GetCount())
            return false;

        id=static_cast<uint32>(index+1);
        out=*names[index];
        return true;
    }

    RingBufferLogger::RingBufferLogger(const uint32_t capacity,const LogLevel default_level)
        :Logger(default_level),
         capacity_(capacity>0?capacity:kDefaultCapacity)
    {
        SetOutputterName(OS_TEXT("RingBuffer"));
        records_=new Record[capacity_];
    }

    RingBufferLogger::~RingBufferLogger()
    {
        delete[] records_;
        records_=nullptr;
        capacity_=0;
    }

    void RingBufferLogger::Write(const LogMessage *msg)
    {
        if(!msg||!records_||capacity_==0)
            return;

        MutexLock lock(&lock_);

        const uint32_t index=static_cast<uint32_t>(total_written_%capacity_);
        Record &rec=records_[index];
        rec=Record{};

        rec.sequence_id=msg->meta.sequence_id;
        rec.timestamp_us=msg->meta.timestamp_us;
        rec.thread_id=msg->meta.thread_id;
        rec.frame_serial=msg->meta.frame_serial;
        rec.object_logger_id=msg->meta.object_logger_id;
        rec.object_id=msg->meta.object_id;
        rec.object_type_id=msg->meta.object_type_id;
        rec.category_id=msg->meta.category_id;
        rec.file_id=LogInternFileName(msg->meta.source_location.file_name());
        rec.line=msg->meta.source_location.line();
        rec.level=msg->meta.level;

        if(msg->text.message_u8&&msg->text.message_u8_length>0)
        {
            const char *src=reinterpret_cast<const char *>(msg->text.message_u8);
            const int src_len=msg->text.message_u8_length;
            const int copy=(src_len>static_cast<int>(kMaxTextBytes-1))?static_cast<int>(kMaxTextBytes-1):src_len;
            memcpy(rec.text,src,static_cast<size_t>(copy));
            rec.text[copy]=0;
            rec.text_length=static_cast<uint32_t>(copy);
            rec.text_truncated=(copy<src_len)?1u:0u;
        }
        else if(msg->text.message_u16&&msg->text.message_u16_length>0)
        {
            const U8String utf8=to_u8(msg->text.message_u16,msg->text.message_u16_length);
            int src_len=utf8.Length();
            const int copy=(src_len>static_cast<int>(kMaxTextBytes-1))?static_cast<int>(kMaxTextBytes-1):src_len;
            if(copy>0)
                memcpy(rec.text,utf8.c_str(),static_cast<size_t>(copy));
            rec.text[copy]=0;
            rec.text_length=static_cast<uint32_t>(copy);
            rec.text_truncated=(copy<src_len)?1u:0u;
        }

        if(total_written_>=capacity_)
            ++dropped_count_;

        ++total_written_;
        latest_sequence_=msg->meta.sequence_id;
    }

    uint64_t RingBufferLogger::GetDroppedCount() const
    {
        MutexLock lock(&lock_);
        return dropped_count_;
    }

    uint64_t RingBufferLogger::GetLatestSequence() const
    {
        MutexLock lock(&lock_);
        return latest_sequence_;
    }

    uint32_t RingBufferLogger::ReadAfter(const uint64_t after_sequence,
                                         Record *out,
                                         const uint32_t max_count,
                                         const LogLevel min_level,
                                         const LogCategoryId category_id,
                                         const uint64_t thread_id,
                                         const bool filter_frame,
                                         const uint64_t frame_serial) const
    {
        if(!out||max_count==0||!records_||capacity_==0)
            return 0;

        MutexLock lock(&lock_);

        const uint64_t count=(total_written_<capacity_)?total_written_:capacity_;
        if(count==0)
            return 0;

        const uint64_t oldest_index=(total_written_-count)%capacity_;
        uint32_t written=0;

        for(uint64_t k=0;k<count&&written<max_count;++k)
        {
            const Record &rec=records_[(oldest_index+k)%capacity_];

            if(rec.sequence_id<=after_sequence)
                continue;

            if(static_cast<int>(rec.level)<static_cast<int>(min_level))
                continue;

            if(category_id!=InvalidLogCategoryId&&rec.category_id!=category_id)
                continue;

            if(thread_id!=0&&rec.thread_id!=thread_id)
                continue;

            if(filter_frame&&rec.frame_serial!=frame_serial)
                continue;

            out[written++]=rec;
        }

        return written;
    }

    namespace
    {
        hgl::Mutex &ActiveRingBufferMutex()
        {
            static hgl::Mutex lock;
            return lock;
        }

        RingBufferLogger *&ActiveRingBufferSlot()
        {
            static RingBufferLogger *active=nullptr;
            return active;
        }
    }//namespace

    RingBufferLogger *GetActiveLogRingBuffer()
    {
        RingBufferLogger *active=nullptr;

        {
            MutexLock guard(&ActiveRingBufferMutex());

            RingBufferLogger *&slot=ActiveRingBufferSlot();
            if(!slot)
                slot=new RingBufferLogger();

            active=slot;
        }

        AddLogger(active);
        return active;
    }

    RingBufferLogger *PeekActiveLogRingBuffer()
    {
        MutexLock guard(&ActiveRingBufferMutex());
        return ActiveRingBufferSlot();
    }
}//namespace hgl::logger

namespace
{
    hgl::U8String BuildPlatformLogMessage(const char *module,const hgl::U8String &text)
    {
        if(!module||!*module||text.IsEmpty())
            return(text);

        return hgl::U8String(u8"[")+hgl::U8String(reinterpret_cast<const hgl::u8char *>(module))+u8"] "+text;
    }

    void EmitPlatformLog(const hgl::LogLevel level,const char *module,const std::source_location &sl,const hgl::U8String &text)
    {
        if(text.IsEmpty()||!hgl::logger::GlobalLogger.IsEnabled(level))
            return;

        const hgl::U8String message=BuildPlatformLogMessage(module,text);
        hgl::logger::GlobalLogger.EmitRaw(sl,level,reinterpret_cast<const char *>(message.c_str()),static_cast<int>(message.Length()));
    }

    void PlatformLogOSSink(const hgl::LogLevel level,const char *module,const std::source_location &sl,const hgl::OSString &text)
    {
        EmitPlatformLog(level,module,sl,hgl::ToU8String(text));
    }

    void PlatformLogU16Sink(const hgl::LogLevel level,const char *module,const std::source_location &sl,const hgl::U16String &text)
    {
        EmitPlatformLog(level,module,sl,hgl::to_u8(text));
    }

    void PlatformLogU8Sink(const hgl::LogLevel level,const char *module,const std::source_location &sl,const hgl::U8String &text)
    {
        EmitPlatformLog(level,module,sl,text);
    }

    void PlatformLogAnsiSink(const hgl::LogLevel level,const char *module,const std::source_location &sl,const hgl::AnsiString &text)
    {
        const hgl::U8String utf8(reinterpret_cast<const hgl::u8char *>(text.c_str()),static_cast<int>(text.Length()));
        EmitPlatformLog(level,module,sl,utf8);
    }

    struct PlatformLogRegistration
    {
        PlatformLogRegistration()
        {
            hgl::platform::PlatformLogSinks sinks;
            sinks.os=PlatformLogOSSink;
            sinks.u16=PlatformLogU16Sink;
            sinks.u8=PlatformLogU8Sink;
            sinks.ansi=PlatformLogAnsiSink;
            hgl::platform::SetPlatformLogSinks(sinks);
        }

        ~PlatformLogRegistration()
        {
            hgl::platform::SetPlatformLogSinks(hgl::platform::PlatformLogSinks{});
        }
    };//struct PlatformLogRegistration

    const PlatformLogRegistration platform_log_registration;
}//namespace
