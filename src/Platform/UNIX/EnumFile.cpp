#include<hgl/filesystem/EnumFile.h>
#include<hgl/platform/PlatformLog.h>
#include<unistd.h>
#include<dirent.h>
#include<sys/types.h>
#include<sys/stat.h>
#include<string.h>

namespace hgl
{
    namespace filesystem
    {
        int EnumFile::Enum(EnumFileConfig *config)
        {
            if(!config)PLATFORM_RETURN_ERROR(-1);
            if(config->folder_name.IsEmpty())PLATFORM_RETURN_ERROR(-4);

            DIR *dir=opendir(config->folder_name.c_str());
            if(!dir)PLATFORM_RETURN_ERROR(-2);

            int count=0;
            struct dirent *entry=nullptr;

            while((entry=readdir(dir))!=nullptr)
            {
                if(strcmp(entry->d_name,".")==0 || strcmp(entry->d_name,"..")==0)
                    continue;

                const OSString name(entry->d_name);
                const OSString full=(config->folder_name.IsEmpty()?name:JoinPathWithFilename(config->folder_name,name));

                struct stat statbuf;
                if(lstat(full.c_str(),&statbuf)==-1)
                    continue;

                const bool is_directory=S_ISDIR(statbuf.st_mode);
                const bool is_link=S_ISLNK(statbuf.st_mode);

                if(is_directory)
                {
                    if(!config->proc_folder)continue;
                }
                else
                {
                    if(!config->proc_file)continue;
                    ++count;
                }

                FileInfo fi;
                memset(&fi,0,sizeof(FileInfo));

                strcpy(fi.name,HGL_MAX_FILENAME,name);
                strcpy(fi.fullname,HGL_MAX_PATH,full);

                fi.size=uint64(statbuf.st_size);
                fi.is_file=!is_directory;
                fi.is_directory=is_directory;
                fi.is_link=is_link;
                fi.is_hidden=(entry->d_name[0]=='.');
                fi.can_read=(access(full.c_str(),R_OK)==0);
                fi.can_write=(access(full.c_str(),W_OK)==0);
                fi.mtime=uint64(statbuf.st_mtime);

                if(is_directory)
                {
                    if(config->sub_folder)
                    {
                        EnumFileConfig *sub_efc=CreateSubConfig(config,fi);

                        if(sub_efc)
                        {
                            ProcFolderBegin(config,sub_efc,fi);

                            const int sub_count=Enum(sub_efc);
                            if(sub_count>0)count+=sub_count;

                            ProcFolderEnd(config,sub_efc,fi);

                            delete sub_efc;
                        }
                    }
                }
                else
                {
                    ProcFile(config,fi);
                }
            }

            closedir(dir);
            return(count);
        }
    }//namespace filesystem
}//namespace hgl
