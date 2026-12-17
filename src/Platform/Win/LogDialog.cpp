#include<hgl/log/Logger.h>
#include<hgl/log/LogMessage.h>
#include<hgl/Charset.h>
#include<windows.h>

namespace hgl
{
    namespace logger
    {
        class LogWinDialog:public Logger
        {
            U16String name;

        public:

            LogWinDialog(const OSString &n,LogLevel ll):Logger(ll)
            {
                SetOutputterName(OS_TEXT("Dialog"));
                name=n;
            }

            bool Create(const U16String &)
            {
                return(true);
            }

            void Close() override
            {
            }

            void Write(const LogMessage *msg) override
            {
                if(!msg)
                    return;

                const U16String line=FormatLogLineUtf16(*msg);
                if(line.Length()<=0)
                    return;

                MessageBoxW(nullptr,line.c_str(),name,MB_OK);
            }
        };//class LogWinDialog

        Logger *CreateLoggerDialog(const OSString &n,LogLevel ll)
        {
            return(new LogWinDialog(n,ll));
        }
    }//namespace logger
}//namespace hgl
