#include<hgl/platform/Platform.h>
#include<hgl/time/TimeConst.h>

#if HGL_OS == HGL_OS_Windows
#include<WinSock2.h>
#else
#include<sys/time.h>
#endif//

namespace hgl
{
    void SetTimeVal(timeval &tv,const double t_sec)
    {
        tv.tv_sec=t_sec;
        tv.tv_usec=(t_sec-(double)tv.tv_sec)*HGL_MICRO_SEC_PER_SEC;
    }
}//namespace hgl
