#include<hgl/log/Logger.h>
#include<hgl/log/LogMessage.h>
#include<hgl/CodePage.h>
#include<hgl/sync/Mutex.h>
#include<unistd.h>
#include<pthread.h>

#ifdef LOG_INFO_TIME
#include<hgl/Time.h>
#endif//LOG_INFO_TIME

namespace hgl
{
    namespace logger
    {
        constexpr uint LOG_BUF_SIZE=4096;

        /**
        * unix控制台日志插件接口
        */
        class LogUnixConsole:public Logger
        {
#ifdef LOGINFO_THREAD_MUTEX
            Mutex mutex;
#endif//LOGINFO_THREAD_MUTEX

        public:

            LogUnixConsole(LogLevel ll):Logger(ll)
            {
                SetOutputterName(OS_TEXT("Console"));
            }

            bool Create(const OSString &)
            {
                return(true);
            }

            void Close(){}

            void Write(const LogMessage *msg) override
            {
                if(!msg)
                    return;

            #ifdef LOGINFO_THREAD_MUTEX
                mutex.Lock();
            #endif//LOGINFO_THREAD_MUTEX

                thread_local char log_buf[LOG_BUF_SIZE];
                int pos=0;

                #ifdef LOG_INFO_THREAD
                {
                    memcpy(log_buf+pos,"[Thread:",8); pos+=8;
                    htos(log_buf+pos,LOG_BUF_SIZE-pos-2,pthread_self());
                    pos+=static_cast<int>(hgl::strlen(log_buf+pos));
                    log_buf[pos++]=']';
                }
                #endif//LOG_INFO_THREAD

                #ifdef LOG_INFO_TIME
                {
                    memcpy(log_buf+pos,"[Time:",6); pos+=6;
                    ftos(log_buf+pos,LOG_BUF_SIZE-pos-2,GetDoubleTime());
                    pos+=static_cast<int>(hgl::strlen(log_buf+pos));
                    log_buf[pos++]=']';
                }
                #endif//LOG_INFO_TIME

                const U8String line=FormatLogLineUtf8(*msg);
                int copy_len=line.Length();

                if(copy_len>int(LOG_BUF_SIZE-2-pos))
                    copy_len=LOG_BUF_SIZE-2-pos;

                if(copy_len>0)
                {
                    memcpy(log_buf+pos,line.c_str(),copy_len);
                    pos+=copy_len;
                }

                if(pos>0)
                    write(STDOUT_FILENO,log_buf,pos);

                write(STDOUT_FILENO,"\n",1);
            #ifdef LOGINFO_THREAD_MUTEX
                mutex.Unlock();
            #endif//LOGINFO_THREAD_MUTEX
            }
        };//class LogInterface

        Logger *CreateLoggerConsole(LogLevel ll)
        {
            return(new LogUnixConsole(ll));
        }
    }//logger
}//namespace hgl
