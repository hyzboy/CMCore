#include<hgl/log/Logger.h>
#include<hgl/log/LogMessage.h>
#include<hgl/Charset.h>
#include<hgl/utf.h>
#include<windows.h>

namespace hgl
{
    namespace logger
    {
        constexpr uint LOG_BUF_SIZE=4096;

        class LogWinConsole:public Logger
        {
        private:

            DWORD result=0;

            void *console_handle=nullptr;

            bool is_console=false;                  ///<是否为真正的控制台(而非重定向的管道/文件)

            bool EnableVirtualTerminal()
            {
                DWORD mode;
                if (!GetConsoleMode(static_cast<HANDLE>(console_handle), &mode))
                    return false;

                mode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
                return SetConsoleMode(static_cast<HANDLE>(console_handle), mode);
            }

            const u16char *GetAnsiColorByLogLevel(LogLevel level)
            {
                switch (level)
                {
                    case LogLevel::Fatal:   return L"\033[1;31m";  // 高亮红色
                    case LogLevel::Error:   return L"\033[31m";    // 红色
                    case LogLevel::Warning: return L"\033[33m";    // 黄色
                    case LogLevel::Notice:  return L"\033[32m";    // 绿色
                    case LogLevel::Info:    return L"\033[36m";    // 青色
                    case LogLevel::Debug:   return L"\033[34m";    // 蓝色
                    case LogLevel::Verbose:
                    default:                return L"\033[37m";    // 白色
                }
            }

            void WriteToConsole(const u16char *text,int text_length,LogLevel level)
            {
                thread_local u16char line[LOG_BUF_SIZE+64];
                const u16char *color=GetAnsiColorByLogLevel(level);
                int pos=0;

                while(color[pos]){ line[pos]=color[pos]; ++pos; }

                int copy_len=text_length;
                if(copy_len>LOG_BUF_SIZE-2) copy_len=LOG_BUF_SIZE-2;
                if(copy_len>0){ memcpy(line+pos,text,sizeof(u16char)*copy_len); pos+=copy_len; }

                line[pos++]=L'\n';
                const u16char reset[]=L"\033[0m";
                for(int i=0;reset[i];++i) line[pos++]=reset[i];

                WriteConsoleW(console_handle, line, (DWORD)pos, &result, nullptr);
            }

            void WriteToPipe(const LogMessage *msg)
            {
                thread_local u8char u8_buf[LOG_BUF_SIZE];
                const U8String line=FormatLogLineUtf8(*msg);
                int len=static_cast<int>(line.Length());

                if(len<=0)
                    return;

                if(len>LOG_BUF_SIZE-2)
                    len=LOG_BUF_SIZE-2;

                memcpy(u8_buf,line.c_str(),sizeof(u8char)*len);
                u8_buf[len]=(u8char)'\n';

                WriteFile(static_cast<HANDLE>(console_handle),u8_buf,static_cast<DWORD>(len+1),&result,nullptr);
            }

        public:

            LogWinConsole(LogLevel ll):Logger(ll)
            {
                SetOutputterName(OS_TEXT("Console"));
                console_handle=GetStdHandle(STD_OUTPUT_HANDLE);

                DWORD mode;
                is_console=(GetConsoleMode(static_cast<HANDLE>(console_handle),&mode)!=0);

                if(is_console)
                    EnableVirtualTerminal(); // 启用虚拟终端模式
            }

            bool Create(const U16String &)
            {
                return(true);
            }

            ~LogWinConsole()
            {
                Close();
            }

            void Close() override
            {
                console_handle=nullptr;
            }

            void Write(const LogMessage *msg) override
            {
                if(!msg)
                    return;

                if(is_console)
                {
                    const U16String line=FormatLogLineUtf16(*msg);
                    if(line.Length()<=0)
                        return;

                    WriteToConsole(line.c_str(),line.Length(),msg->meta.level);
                }
                else
                {
                    WriteToPipe(msg);
                }
            }
        }; // class LogWinConsole

        Logger *CreateLoggerConsole(LogLevel ll)
        {
            return(new LogWinConsole(ll));
        }
    } // namespace logger
} // namespace hgl
