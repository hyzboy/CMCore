#include<hgl/log/Log.h>
#include<hgl/log/RingBufferLogger.h>
#include<hgl/log/LogMessage.h>
#include<hgl/thread/Thread.h>
#include<hgl/sync/Atomic.h>
#include<hgl/type/ValueArray.h>
#include<cstring>

DEFINE_LOGGER_MODULE(LogTelemetryCoreTest)

namespace
{
    class WriterThread:public hgl::Thread
    {
    public:
        int id=0;
        int count=0;

        WriterThread(int writer_id,int messages):id(writer_id),count(messages){}

        bool ProcStartThread() override
        {
            if(!hgl::Thread::ProcStartThread())
                return(false);

            const hgl::OSString name=OS_TEXT("log-worker-")+hgl::OSString::numberOf(id);
            hgl::logger::SetCurrentLogThreadName(name.c_str());
            return(true);
        }

        bool Execute() override
        {
            for(int i=0;i<count;++i)
                GLogInfoF("worker {} message {}",id,i);

            return(false);
        }
    };

    static bool Contains(const char *text,const char *needle)
    {
        return(text&&needle&&strstr(text,needle)!=nullptr);
    }
}

int main()
{
    using namespace hgl;
    using namespace hgl::logger;

    if(!InitLogger(OS_TEXT("LogTelemetryCoreTest")))
        return 1;

    RingBufferLogger *ring=GetActiveLogRingBuffer();
    if(!ring||ring->GetCapacity()==0)
        return 2;

    const uint64 cursor_before=ring->GetLatestSequence();

    SetLogFrameSerial(1234);
    GLogInfoF("format {} {} {:.2f}",42,"abc",1.25);
    SetLogFrameSerial(0);

    const uint64 latest=ring->GetLatestSequence();
    if(latest<=cursor_before)
        return 3;

    ValueArray<RingBufferLogger::Record> records;
    records.Resize(16);

    uint32 count=ring->ReadAfter(cursor_before,records.GetData(),16);
    if(count==0)
        return 4;

    bool found_format=false;
    for(uint32 i=0;i<count;++i)
    {
        const RingBufferLogger::Record &rec=records[i];
        if(rec.text_length==0||rec.thread_id==0||rec.timestamp_us==0||rec.sequence_id<=cursor_before)
            return 5;

        if(strcmp(rec.text,"format 42 abc 1.25")==0)
        {
            if(rec.frame_serial!=1234) return 61;
            if(rec.level!=LogLevel::Info) return 62;
            if(rec.category_id==InvalidLogCategoryId) return 63;
            OSString category_name;
            if(!GetLogCategoryName(rec.category_id,category_name)||category_name.IsEmpty())
                return 64;
            if(rec.line==0) return 65;
            if(rec.file_id==0) return 66;
            AnsiString file_name;
            if(!GetLogFileNameById(rec.file_id,file_name)||file_name.IsEmpty())
                return 67;
            found_format=true;
        }
    }

    if(!found_format)
        return 7;

    // 文件名驻留：相同内容（即使指针不同）返回同一 ID，且热路径只做查表
    {
        char temp_file[]="E:\\ULRE\\CMCore\\examples\\log\\LogTelemetryCoreTest.cpp";
        const uint32 direct_a=LogInternFileName(temp_file);
        const uint32 direct_b=LogInternFileName(temp_file);
        if(direct_a==0||direct_a!=direct_b)
            return 68;

        AnsiString resolved;
        if(!GetLogFileNameById(direct_a,resolved)||
           strcmp(resolved.c_str(),temp_file)!=0)
            return 69;

        if(GetLogFileNameCount()<=0)
            return 70;
    }

    // 旧 printf 路径与新 format 路径共存
    const uint64 legacy_cursor=ring->GetLatestSequence();
    GLogInfo(u8"legacy value=%d",7);
    count=ring->ReadAfter(legacy_cursor,records.GetData(),16);
    if(count!=1||strcmp(records[0].text,"legacy value=7")!=0)
        return 8;

    // 顺序号与时间戳严格单调
    const uint64 seq_a=ring->GetLatestSequence();
    GLogInfo("sequence a");
    const uint64 seq_b=ring->GetLatestSequence();
    GLogInfo("sequence b");
    const uint64 seq_c=ring->GetLatestSequence();
    if(seq_a>=seq_b||seq_b>=seq_c)
        return 9;

    records.Resize(16);
    count=ring->ReadAfter(seq_a,records.GetData(),16);
    if(count!=2||records[0].sequence_id!=seq_b||records[1].sequence_id!=seq_c||
       records[1].timestamp_us<records[0].timestamp_us)
        return 10;

    // 线程名与并发写
    SetCurrentLogThreadName(OS_TEXT("main-log-test"));
    const uint64 thread_cursor=ring->GetLatestSequence();
    GLogInfo("main thread message");
    count=ring->ReadAfter(thread_cursor,records.GetData(),16);
    if(count!=1)
        return 11;

    {
        OSString resolved_thread;
        if(!GetLogThreadName(records[0].thread_id,resolved_thread)||
           resolved_thread!=OS_TEXT("main-log-test"))
            return 110;
    }

    const uint64 concurrency_cursor=ring->GetLatestSequence();
    constexpr int kWorkerCount=2;
    constexpr int kMessagesPerWorker=200;
    WriterThread worker_a(1,kMessagesPerWorker);
    WriterThread worker_b(2,kMessagesPerWorker);
    if(!worker_a.Start()||!worker_b.Start())
        return 12;
    if(!worker_a.Join()||!worker_b.Join())
        return 13;

    ValueArray<RingBufferLogger::Record> concurrent_records;
    concurrent_records.Resize(1024);
    const uint32 concurrent_count=ring->ReadAfter(concurrency_cursor,
                                                  concurrent_records.GetData(),1024);
    if(concurrent_count!=kWorkerCount*kMessagesPerWorker)
        return 14;

    uint64 prev_seq=0;
    int worker_a_seen=0;
    int worker_b_seen=0;
    for(uint32 i=0;i<concurrent_count;++i)
    {
        const RingBufferLogger::Record &rec=concurrent_records[i];
        if(prev_seq!=0&&rec.sequence_id<=prev_seq)
            return 15;
        prev_seq=rec.sequence_id;

        if(rec.thread_id==0)
            return 16;

        OSString resolved_thread;
        if(!GetLogThreadName(rec.thread_id,resolved_thread))
            return 170;

        if(resolved_thread==OS_TEXT("log-worker-1")&&
           strncmp(rec.text,"worker 1 ",9)==0)
            ++worker_a_seen;
        else if(resolved_thread==OS_TEXT("log-worker-2")&&
                strncmp(rec.text,"worker 2 ",9)==0)
            ++worker_b_seen;
        else
            return 17;
    }

    if(worker_a_seen!=kMessagesPerWorker||worker_b_seen!=kMessagesPerWorker)
        return 18;

    // 独立环形缓冲：回绕、淘汰计数、截断与过滤
    RingBufferLogger small(4);
    char long_text[2000];
    memset(long_text,'x',sizeof(long_text)-1);
    long_text[sizeof(long_text)-1]=0;

    for(uint64 i=1;i<=6;++i)
    {
        LogMessage msg;
        msg.meta.sequence_id=i;
        msg.meta.timestamp_us=i*10;
        msg.meta.thread_id=(i%2)?101:202;
        msg.meta.frame_serial=500+i;
        msg.meta.category_id=7;
        msg.meta.level=LogLevel::Info;
        msg.meta.category_name=OS_TEXT("SmallCategory");
        msg.meta.source_location=std::source_location::current();
        msg.text.message_u8=reinterpret_cast<const u8char *>(
            i==6?long_text:"short message");
        msg.text.message_u8_length=i==6?1999:13;
        small.Write(&msg);
    }

    if(small.GetDroppedCount()!=2||small.GetLatestSequence()!=6)
        return 19;

    RingBufferLogger::Record small_records[8];
    uint32 small_count=small.ReadAfter(0,small_records,8);
    if(small_count!=4||small_records[0].sequence_id!=3||
       small_records[3].sequence_id!=6)
        return 20;

    if(small_records[3].text_length!=RingBufferLogger::kMaxTextBytes-1||
       small_records[3].text_truncated!=1)
        return 21;

    small_count=small.ReadAfter(0,small_records,8,LogLevel::Warning);
    if(small_count!=0)
        return 22;

    // 将第 3~4 条设为 Warning 以验证级别/线程/帧过滤
    RingBufferLogger small_filter(4);
    for(uint64 i=1;i<=4;++i)
    {
        LogMessage msg;
        msg.meta.sequence_id=i;
        msg.meta.timestamp_us=i*10;
        msg.meta.thread_id=(i%2)?101:202;
        msg.meta.frame_serial=500+i;
        msg.meta.category_id=7;
        msg.meta.level=i>=3?LogLevel::Warning:LogLevel::Info;
        msg.meta.category_name=OS_TEXT("SmallCategory");
        msg.meta.source_location=std::source_location::current();
        msg.text.message_u8=reinterpret_cast<const u8char *>("filter message");
        msg.text.message_u8_length=14;
        small_filter.Write(&msg);
    }

    small_count=small_filter.ReadAfter(0,small_records,8,LogLevel::Warning);
    if(small_count!=2||small_records[0].sequence_id!=3||small_records[1].sequence_id!=4)
        return 23;

    small_count=small_filter.ReadAfter(0,small_records,8,LogLevel::Verbose,7,101);
    if(small_count!=2||small_records[0].sequence_id!=1||small_records[1].sequence_id!=3)
        return 24;

    small_count=small_filter.ReadAfter(0,small_records,8,LogLevel::Verbose,InvalidLogCategoryId,0,true,504);
    if(small_count!=1||small_records[0].sequence_id!=4)
        return 25;

    // 时间采样屏蔽：关闭后 timestamp_us=0 但仍保留严格 sequence_id 顺序
    {
        if(!IsLogTimestampEnabled())
            return 26;

        SetLogTimestampEnabled(false);
        if(IsLogTimestampEnabled())
            return 27;

        const uint64 no_ts_cursor=ring->GetLatestSequence();
        GLogInfo("no timestamp 1");
        GLogInfo("no timestamp 2");
        if(IsLogTimestampEnabled())
            return 28;

        records.Resize(8);
        count=ring->ReadAfter(no_ts_cursor,records.GetData(),8);
        if(count!=2)
            return 29;
        if(records[0].timestamp_us!=0||records[1].timestamp_us!=0)
            return 30;
        if(records[0].sequence_id>=records[1].sequence_id)
            return 31;

        SetLogTimestampEnabled(true);
        const uint64 ts_cursor=ring->GetLatestSequence();
        GLogInfo("timestamp restored");
        count=ring->ReadAfter(ts_cursor,records.GetData(),8);
        if(count!=1||records[0].timestamp_us==0)
            return 32;

        const uint64 boot_wall=GetLogBootWallTimeUs();
        if(boot_wall==0)
            return 33;
    }

    return 0;
}
