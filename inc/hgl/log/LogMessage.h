#pragma once

#include<source_location>
#include<hgl/Charset.h>
#include<hgl/log/LogCategory.h>
#include<hgl/log/LogLevel.h>
#include<hgl/object/ObjectIdentity.h>

namespace hgl::logger
{
    enum class LogTextEncoding
    {
        Native,
        UTF8,
        UTF16,
    };

    struct LogMessageMeta
    {
        ObjectLoggerId          object_logger_id=InvalidObjectLoggerId; ///<产生此消息的logger实例ID

        ObjectId                object_id=InvalidObjectId;      ///<宿主对象唯一ID(未绑定为0)
        ObjectTypeId            object_type_id=InvalidObjectTypeId; ///<宿主对象类型ID(未绑定为0)

        LogCategoryId           category_id=InvalidLogCategoryId; ///<所属日志类别

        const std::type_info *  object_type_info=nullptr;      ///<对象数据类型的type_info指针

        OSString                object_instance_name;          ///<可读对象实例名

        std::source_location    source_location;               ///<调用位置

        LogLevel                level=LogLevel::Info;          ///<日志级别

        LogTextEncoding         message_encoding=LogTextEncoding::Native; ///<正文编码

        // ── 结构化诊断元数据（供 Sink / RingBufferLogger / DebugBridge / Viewer 使用）──
        uint64                  sequence_id=0;                 ///<全局单调消息序号
        uint64                  timestamp_us=0;                ///<单调时钟微秒时间戳（hgl::GetUptimeUs）
        uint64                  thread_id=0;                   ///<hgl::CurrentThreadID()
        uint64                  frame_serial=0;                ///<当前渲染帧序号（未设置时为 0）
        const os_char *         category_name=nullptr;         ///<类别名只读视图（生命周期由 ObjectLogger 保证）
        OSString                thread_name;                   ///<当前线程可读名（未命名时为空）

        // ── 延迟文本化：前缀策略由 ObjectLogger 记录，Sink 组装最终文本 ──
        bool                    include_timestamp=false;       ///<本条是否输出时间前缀
        bool                    include_source_location=false; ///<本条是否输出文件:行号
        bool                    output_module_name=false;      ///<是否输出模块名前缀
        bool                    output_level_name=false;       ///<是否输出级别名前缀
        bool                    raw_text=false;                ///<为 true 时不添加任何前缀（如启动 Header）
        const os_char *         object_type_name=nullptr;      ///<模块/类型名只读视图
    };

    struct LogMessageText
    {
        const u8char *          message_u8=nullptr;            ///<UTF-8正文视图
        int                     message_u8_length=0;          ///<UTF-8正文长度

        const u16char *         message_u16=nullptr;           ///<UTF-16正文视图
        int                     message_u16_length=0;          ///<UTF-16正文长度
    };

    struct LogMessage
    {
        LogMessageMeta          meta;
        LogMessageText          text;
    };

    /// 由结构化元数据+原始正文组装最终文本行（各 Sink 共用，保持既有前缀格式）
    U8String FormatLogLineUtf8(const LogMessage &msg);
    U16String FormatLogLineUtf16(const LogMessage &msg);

    /// 渲染帧上下文（CMCore 不依赖 ULRE.ECS；由引擎帧边界设置）
    void SetLogFrameSerial(uint64 frame_serial);
    uint64 GetLogFrameSerial();

    /// 日志时间采样开关：关闭时 EmitRaw 跳过 GetUptimeUs()（timestamp_us=0），
    /// 且 Console/File 前缀跳过日历时间格式化（sequence_id 仍严格递增）。
    void SetLogTimestampEnabled(bool enabled);
    bool IsLogTimestampEnabled();

    /// 进程启动时的墙钟时间（Unix epoch 微秒），供外部查看器把 timestamp_us 换算成本地时间
    uint64 GetLogBootWallTimeUs();

    /// 当前线程可读名（可选；未命名时为空）
    void SetCurrentLogThreadName(const os_char *name);
    const OSString &GetCurrentLogThreadName();

    /// 线程 ID -> 可读名映射（供 DebugBridge 字典下发；未命名返回 false）
    bool GetLogThreadName(uint64 thread_id,OSString &out);
    int  GetLogThreadCount();
    bool GetLogThreadByIndex(int index,uint64 &id,OSString &out);
}//namespace hgl::logger
