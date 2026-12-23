#include<hgl/thread/Thread.h>
#include<hgl/thread/ThreadIdentity.h>
#include<hgl/sync/CondVar.h>
#include<hgl/platform/PlatformLog.h>
#include<hgl/time/Time.h>
#include<signal.h>
#include<errno.h>
#include<string.h>
#include<hgl/type/StrChar.h>

namespace hgl
{
    extern THREAD_FUNC ThreadFunc(Thread *tc);

    /// 当前线程的进程内标识：按 pthread_t 的位模式取值，避免对具体类型做指针/整数假定。
    /// glibc 的 pthread_t 是整数类型，对整数用 reinterpret_cast 是非法转换；macOS 等
    /// 平台是指针。位拷贝对两者都成立，且同一线程取值稳定相等。
    uint64 CurrentThreadID() noexcept
    {
        const pthread_t self = pthread_self();

        static_assert(sizeof(pthread_t) <= sizeof(uint64),
                      "pthread_t 超出 64 位，线程标识会截断");

        uint64 id = 0;
        memcpy(&id, &self, sizeof(self));
        return id;
    }

    /**
    * (线程外部调用)执行当前线程
    * @return 是否创建线程成功
    */
    bool Thread::Start()
    {
        thread_lock.Lock();

        if(tp)
        {
            thread_lock.Unlock();
            PlatformLogError(OS_TEXT("Thread::Start() error,tp!=nullptr."));
            return(false);
        }

        // CN: 使用 joinable 线程：结束后由调用方 Join 回收系统资源，支持对象安全复用。
        // EN: Use joinable threads so callers reclaim resources with Join and may safely reuse the object.
        pthread_attr_t attr;
        const int attr_init_result=pthread_attr_init(&attr);

        if(attr_init_result!=0)
        {
            stop_requested.store(false);
            thread_running.store(false);
            thread_lock.Unlock();
            PlatformLogError(OS_TEXT("Create Thread (pthread_attr_init) failed,error:")+OSString::numberOf(attr_init_result));
            return(false);
        }

        const int detach_result=pthread_attr_setdetachstate(&attr,PTHREAD_CREATE_JOINABLE);

        if(detach_result!=0)
        {
            pthread_attr_destroy(&attr);
            stop_requested.store(false);
            thread_running.store(false);
            thread_lock.Unlock();
            PlatformLogError(OS_TEXT("Create Thread (pthread_attr_setdetachstate) failed,error:")+OSString::numberOf(detach_result));
            return(false);
        }

        stop_requested.store(false);
        thread_running.store(true);

        const int create_result=pthread_create(&tp,&attr,(void *(*)(void *))ThreadFunc,this);        //返回0表示正常

        if(create_result!=0)
        {
            thread_running.store(false);
            tp=0;
            thread_lock.Unlock();

            pthread_attr_destroy(&attr);
            PlatformLogError(OS_TEXT("Create Thread (pthread_create) failed,error:")+OSString::numberOf(create_result));
            return(false);
        }

        pthread_attr_destroy(&attr);
        thread_lock.Unlock();
        return(true);
    }

    /**
    * 是否是当前线程
    */
    bool Thread::IsCurThread()
    {
        thread_lock.Lock();
        const thread_ptr cur_thread=tp;
        thread_lock.Unlock();

        if(!cur_thread)
        {
            PlatformLogError(OS_TEXT("Thread::IsCurThread() error,tp=nullptr."));
            return(false);
        }

        return pthread_equal(pthread_self(),cur_thread)!=0;        //返回非0表示一致
    }

    void GetWaitTime(struct timespec &abstime,double t);

    bool Thread::StopAndJoin(const double &time_out)
    {
        // CN: RequestStop 设置协作标记；线程须自行离开 Execute，Join 不会强制终止它。
        // EN: RequestStop sets a cooperative flag; the thread must leave Execute itself, since Join does not terminate it.
        RequestStop();
        return Join(time_out);
    }

    bool Thread::Join(const double &time_out)
    {
        // CN: 自连接必须在获取 join_lock 之前拒绝；否则另一个线程持有 join_lock
        //     等待本线程结束时，本线程会在 join_lock 上永久阻塞。
        // EN: Reject self-join before taking join_lock; otherwise a caller holding
        //     join_lock and waiting for this worker would block the worker forever.
        thread_lock.Lock();
        const thread_ptr initial_thread=tp;
        thread_lock.Unlock();

        if(!initial_thread)
            return(true);

        if(pthread_equal(pthread_self(),initial_thread))
            return(false);

        // CN: 串行化 pthread_join，防止两个调用者同时回收同一 pthread_t。
        // EN: Serialize pthread_join to prevent concurrent callers from reclaiming the same pthread_t.
        join_lock.Lock();
        thread_lock.Lock();

        if(!tp)
        {
            thread_lock.Unlock();
            join_lock.Unlock();
            return(true);
        }

        // CN: 复制线程句柄后释放状态锁，避免在阻塞 join 期间妨碍工作线程退出。
        // EN: Copy the thread handle and release the state lock so a blocking join cannot prevent worker exit.
        const thread_ptr joining_thread=tp;
        thread_lock.Unlock();

        if(pthread_equal(pthread_self(),joining_thread))
        {
            join_lock.Unlock();
            return(false);
        }

        bool completed=false;
        int join_result=0;

        if(time_out>0)
        {
#if HGL_OS == HGL_OS_Linux
            struct timespec ts;

            GetWaitTime(ts,time_out);

            void *res=nullptr;
            join_result=pthread_timedjoin_np(joining_thread,&res,&ts);
            completed=(join_result==0);
#else
            // CN: 不支持可移植限时 join 的平台：先观察运行标志并轮询超时，
            //     只有确认工作体结束后才调用 pthread_join 完成句柄回收。
            // EN: On platforms without portable timed join, poll the running flag until
            //     timeout and call pthread_join only after the worker body has ended.
            const double start=GetUptimeSec();

            while(thread_running.load())
            {
                if(GetUptimeSec()-start>=time_out)
                {
                    join_lock.Unlock();
                    return(false);
                }

                SleepSecond(0.001);
            }

            void *res=nullptr;
            join_result=pthread_join(joining_thread,&res);
            completed=(join_result==0);
#endif//HGL_OS == HGL_OS_Linux
        }
        else
        {
            void *res=nullptr;
            join_result=pthread_join(joining_thread,&res);
            completed=(join_result==0);
        }

        if(!completed)
        {
            if(join_result!=0)
                PlatformLogError(OS_TEXT("Thread::Join failed,error:")+OSString::numberOf(join_result));
#ifdef _DEBUG
            else
                PlatformLogInfo(U8_TEXT("pthread_timedjoin_np/pthread_join did not complete"));
#endif//_DEBUG
        }

        if(completed)
        {
            thread_lock.Lock();
            tp=0;
            thread_lock.Unlock();
        }

        join_lock.Unlock();
        return(completed);
    }

    bool WaitThreadExit(thread_ptr tp,const double &time_out)
    {
        if(!tp)
            return(true);

        if(pthread_equal(pthread_self(),tp))
        {
            PlatformLogError(OS_TEXT("WaitThreadExit error,cannot join the current thread."));
            return(false);
        }

        if(time_out>0)
        {
#if HGL_OS == HGL_OS_Linux
            struct timespec ts;
            GetWaitTime(ts,time_out);
            void *res=nullptr;
            const int join_result=pthread_timedjoin_np(tp,&res,&ts);

            if(join_result==0)
                return(true);

            if(join_result==ETIMEDOUT)
                return(false);

            PlatformLogError(OS_TEXT("WaitThreadExit failed,error:")+OSString::numberOf(join_result));
            return(false);
#else
            // CN: 非 Linux 平台没有标准限时 join；不支持正超时且不消费线程句柄。
            // EN: Non-Linux platforms have no standard timed join; positive timeout is
            //     unsupported and leaves the native handle unconsumed.
            return(false);
#endif//HGL_OS == HGL_OS_Linux
        }

        void *res=nullptr;
        const int join_result=pthread_join(tp,&res);

        if(join_result!=0)
        {
            PlatformLogError(OS_TEXT("WaitThreadExit failed,error:")+OSString::numberOf(join_result));
            return(false);
        }

        return(true);
    }

    /**
    * 等待线程集合中任意一个结束
    * @note 只观察运行状态，不请求停止，也不 Join 或回收任何线程句柄。
    */
    void WaitThread(Thread **mt,int count,double time_out)
    {
        if(!mt||count<=0)
            return;

        bool has_valid_thread=false;

        for(int i=0;i<count;i++)
            if(mt[i])
            {
                has_valid_thread=true;

                if(!mt[i]->IsRunning())
                    return;
            }

        if(!has_valid_thread)
            return;

        const double start=GetUptimeSec();

        for(;;)
        {
            for(int i=0;i<count;i++)
                if(mt[i]&&!mt[i]->IsRunning())
                    return;

            if(time_out>0&&GetUptimeSec()-start>=time_out)
                return;

            SleepSecond(0.001);
        }
    }
}//namespace hgl
