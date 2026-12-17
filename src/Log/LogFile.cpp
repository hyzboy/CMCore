#include<hgl/log/Logger.h>
#include<hgl/log/LogMessage.h>
#include<hgl/filesystem/FileSystem.h>
#include<hgl/io/FileOutputStream.h>
#include<hgl/io/DataOutputStream.h>
#include<hgl/io/TextOutputStream.h>
#include<hgl/time/Time.h>
#include<cstring>

namespace hgl
{
    using namespace filesystem;

    namespace logger
    {
        namespace
        {
            constexpr uint32 LOG_FILE_BUFFER_SIZE=64*1024;

        #if HGL_OS == HGL_OS_Windows
            constexpr char LOG_FILE_LINE_END[]="\r\n";
            constexpr uint32 LOG_FILE_LINE_END_SIZE=2;
        #else
            constexpr char LOG_FILE_LINE_END[]="\n";
            constexpr uint32 LOG_FILE_LINE_END_SIZE=1;
        #endif
        }

        class LogFile:public Logger
        {
            io::FileOutputStream fos;
            char *buffer=nullptr;
            uint32 buffer_used=0;

            void Flush()
            {
                if(buffer&&buffer_used>0)
                    fos.Write(buffer,static_cast<int64>(buffer_used));

                buffer_used=0;
            }

        public:

            LogFile(LogLevel ll):Logger(ll)
            {
                SetOutputterName(OS_TEXT("File"));
            }

            ~LogFile()
            {
                Close();
            }

            bool Create(const OSString &project_code)
            {
                OSString local_app_data_path;
                OSString cmgdk_path;
                OSString base_filename;

                if(!GetLocalAppdataPath(local_app_data_path))
                    return(false);

                cmgdk_path=filesystem::JoinPathWithFilename(local_app_data_path,OS_TEXT(".cmgdk"));

                if(!filesystem::MakePath(cmgdk_path))
                    return(false);

                base_filename=filesystem::JoinPathWithFilename(cmgdk_path,project_code);
                const OSString run_stamp=OSString::numberOf(GetTimeMs());

                for(uint i=0;i<=0xFFFF;i++)
                {
                    const OSString filename=base_filename+OS_TEXT(".")+run_stamp+
                                            OS_TEXT(".")+OSString::numberOf(i)+OS_TEXT(".log");

                    if(filesystem::FileExist(filename))
                        continue;

                    if(fos.Create(filename))
                    {
                        buffer=new char[LOG_FILE_BUFFER_SIZE];
                        buffer_used=0;

                        static const u8char bom[3]={0xEF,0xBB,0xBF};
                        fos.Write(bom,3);

                        return(true);
                    }

                    if(!filesystem::FileExist(filename))
                        return(false);
                }

                return(false);
            }

            void Close()
            {
                Flush();
                if(buffer)
                {
                    delete[] buffer;
                    buffer=nullptr;
                }
                fos.Close();
            }

            void Write(const LogMessage *msg)
            {
                if(!msg||!buffer)
                    return;

                const U8String line=FormatLogLineUtf8(*msg);
                const int line_length=line.Length();
                if(line_length<=0)
                    return;

                const uint32 total=static_cast<uint32>(line_length)+LOG_FILE_LINE_END_SIZE;
                if(total>LOG_FILE_BUFFER_SIZE)
                {
                    Flush();
                    fos.Write(line.c_str(),line_length);
                    fos.Write(LOG_FILE_LINE_END,LOG_FILE_LINE_END_SIZE);
                    return;
                }

                if(buffer_used+total>LOG_FILE_BUFFER_SIZE)
                    Flush();

                memcpy(buffer+buffer_used,line.c_str(),static_cast<size_t>(line_length));
                buffer_used+=static_cast<uint32>(line_length);
                memcpy(buffer+buffer_used,LOG_FILE_LINE_END,LOG_FILE_LINE_END_SIZE);
                buffer_used+=LOG_FILE_LINE_END_SIZE;

                // 关键级别不等待缓冲区，保证退出/崩溃前 Error/Fatal 已落盘
                if(static_cast<int>(msg->meta.level)>=static_cast<int>(LogLevel::Error))
                    Flush();
            }
        };//class LogFile

        Logger *CreateLoggerFile(const OSString &pc,LogLevel ll)
        {
            LogFile *lf=new LogFile(ll);

            if(lf->Create(pc))
                return lf;

            delete lf;
            return(nullptr);
        }
    }//namespace logger
}//namespace hgl
