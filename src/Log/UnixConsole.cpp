#include<hgl/log/Logger.h>
#include<hgl/log/LogMessage.h>
#include<unistd.h>
#include<errno.h>
#include<string.h>

namespace hgl::logger
{
    namespace
    {
        void WriteAll(int fd,const char *data,size_t size)
        {
            while(size>0)
            {
                const ssize_t written=write(fd,data,size);
                if(written<0)
                {
                    if(errno==EINTR)continue;
                    return;
                }
                if(written==0)return;
                data+=written;
                size-=size_t(written);
            }
        }

        const char *GetAnsiColor(LogLevel level)
        {
            switch(level)
            {
                case LogLevel::Fatal:   return "\033[1;31m";
                case LogLevel::Error:   return "\033[31m";
                case LogLevel::Warning: return "\033[33m";
                case LogLevel::Notice:  return "\033[32m";
                case LogLevel::Info:    return "\033[36m";
                case LogLevel::Debug:   return "\033[34m";
                case LogLevel::Verbose:
                default:                return "\033[37m";
            }
        }

        class LogUnixConsole:public Logger
        {
            int fd=STDOUT_FILENO;
            bool is_console=false;

        public:

            LogUnixConsole(LogLevel ll):Logger(ll)
            {
                SetOutputterName(OS_TEXT("Console"));
                is_console=(isatty(fd)==1);
            }

            bool Create(const OSString &)
            {
                return(true);
            }

            ~LogUnixConsole()
            {
                Close();
            }

            void Close() override
            {
                fd=STDOUT_FILENO;
                is_console=false;
            }

            void Write(const LogMessage *msg) override
            {
                if(!msg)return;

                const U8String line=FormatLogLineUtf8(*msg);
                const int len=line.Length();
                if(len<=0)return;

                const char *data=reinterpret_cast<const char *>(line.c_str());

                if(is_console)
                    WriteAll(fd,GetAnsiColor(msg->meta.level),strlen(GetAnsiColor(msg->meta.level)));

                WriteAll(fd,data,size_t(len));

                if(is_console)
                    WriteAll(fd,"\033[0m",4);

                WriteAll(fd,"\n",1);
            }
        };
    }

    Logger *CreateLoggerConsole(LogLevel ll)
    {
        return(new LogUnixConsole(ll));
    }
}//namespace hgl::logger
