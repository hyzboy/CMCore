#include<time.h>
#include<math.h>
#include<hgl/CoreType.h>

namespace hgl
{
    /**
    * 将相对等待秒数转换为 CLOCK_REALTIME 绝对时间，供 POSIX 条件变量/信号量使用。
    */
    void GetWaitTime(struct timespec &abstime,double t)
    {
        struct timespec now={0,0};

        clock_gettime(CLOCK_REALTIME,&now);

        if(!(t>0.0)||!isfinite(t))
        {
            abstime=now;
            return;
        }

        double whole=0.0;
        const double frac=modf(t,&whole);
        const double max_add=(sizeof(time_t)==4?2147483647.0:9000000000000000000.0)-(double)now.tv_sec-1.0;

        if(whole>max_add)
            whole=max_add;

        time_t add_sec=(time_t)whole;
        long add_nsec=(long)(frac*1000000000.0);

        if(add_nsec<0)
            add_nsec=0;
        else if(add_nsec>=1000000000L)
        {
            add_nsec-=1000000000L;
            ++add_sec;
        }

        long total_nsec=now.tv_nsec+add_nsec;

        if(total_nsec>=1000000000L)
        {
            total_nsec-=1000000000L;
            ++add_sec;
        }

        abstime.tv_sec=now.tv_sec+add_sec;
        abstime.tv_nsec=total_nsec;
    }
}//namespace hgl
