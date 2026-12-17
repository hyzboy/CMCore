#pragma once

#include<hgl/log/Logger.h>
#include<hgl/log/LogMessage.h>
#include<hgl/sync/Mutex.h>
#include<cstdint>

namespace hgl::logger
{
    /**
     * 定长环形结构化日志接收器（供 DebugBridge / 外部查看器读取）。
     *
     * 设计约束：
     * - 槽位在构造时一次性分配，Write 不做堆分配，热路径只做一次短锁+拷贝；
     * - 保留完整结构化元数据（序号/时间/线程/帧号/类别/级别/源码位置）与截断后的正文；
     * - 溢出时覆盖最旧记录并累计 dropped_count，读侧可按 after_sequence 增量拉取。
     */
    class RingBufferLogger : public Logger
    {
    public:
        static constexpr uint32_t kDefaultCapacity = 2048;
        static constexpr uint32_t kMaxTextBytes = 1024;
        static constexpr uint32_t kMaxNameBytes = 128;

        struct Record
        {
            uint64_t sequence_id = 0;
            uint64_t timestamp_us = 0;
            uint64_t thread_id = 0;
            uint64_t frame_serial = 0;
            uint64_t object_logger_id = 0;
            uint64_t object_id = 0;
            uint32_t object_type_id = 0;
            uint32_t category_id = 0;
            uint32_t file_id = 0;       ///< InternLogFileName 分配的文件名 ID（0=未知）
            uint32_t line = 0;
            LogLevel level = LogLevel::Info;
            char text[kMaxTextBytes]{};
            uint32_t text_length = 0;
            uint32_t text_truncated = 0;
        };

        explicit RingBufferLogger(uint32_t capacity = kDefaultCapacity, LogLevel default_level = LogLevel::Verbose);
        ~RingBufferLogger() override;

        void Close() override {}
        void Write(const LogMessage *msg) override;

        uint64_t GetDroppedCount() const;
        uint64_t GetLatestSequence() const;
        uint32_t GetCapacity() const { return capacity_; }

        uint32_t ReadAfter(uint64_t after_sequence,
                           Record *out,
                           uint32_t max_count,
                           LogLevel min_level = LogLevel::Verbose,
                           LogCategoryId category_id = InvalidLogCategoryId,
                           uint64_t thread_id = 0,
                           bool filter_frame = false,
                           uint64_t frame_serial = 0) const;

    private:
        uint32_t capacity_ = 0;
        Record *records_ = nullptr;
        mutable hgl::Mutex lock_;
        uint64_t total_written_ = 0;
        uint64_t dropped_count_ = 0;
        uint64_t latest_sequence_ = 0;
    };

    /// 获取/创建供 DebugBridge 读取的全局环形日志接收器（幂等；自动确保已挂入 Logger 列表）
    RingBufferLogger *GetActiveLogRingBuffer();

    /// 仅查询已创建的全局环形接收器（不创建；CloseAllLog 跳过其生命周期管理）
    RingBufferLogger *PeekActiveLogRingBuffer();

    /// 日志文件名驻留表：将源文件路径映射为稳定 uint32 ID（0 表示空/无效）。
    /// 首次登记后热路径只做短锁查表，不分配内存；ID 供 RingBuffer/DebugBridge 紧凑传输。
    uint32 LogInternFileName(const char *file_name);
    bool GetLogFileNameById(uint32 id,AnsiString &out);
    int  GetLogFileNameCount();
    bool GetLogFileNameByIndex(int index,uint32 &id,AnsiString &out);
}//namespace hgl::logger
