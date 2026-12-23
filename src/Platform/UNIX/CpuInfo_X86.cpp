#include<hgl/platform/CpuInfo.h>
#include<string.h>
#include<stdio.h>
#include<stdlib.h>
#include<ctype.h>
#include<unistd.h>

namespace hgl
{
    namespace
    {
#if defined(__x86_64__) || defined(__i386__) || defined(_M_AMD64) || defined(_M_X64) || defined(_M_IX86)
        const char *SkipSpace(const char *p)
        {
            while(*p && isspace((unsigned char)*p))++p;
            return p;
        }

        void TrimRight(char *p)
        {
            char *end=p+strlen(p);
            while(end>p && isspace((unsigned char)end[-1]))--end;
            *end=0;
        }

        bool SplitKeyValue(char *line,char *&key,char *&value)
        {
            char *colon=strchr(line,':');
            if(!colon)return(false);
            *colon=0;
            key=(char *)SkipSpace(line);
            TrimRight(key);
            value=(char *)SkipSpace(colon+1);
            TrimRight(value);
            return(true);
        }

        bool HasFlag(const char *flags,const char *flag)
        {
            const size_t len=strlen(flag);
            const char *p=flags;
            while(*p)
            {
                while(*p && isspace((unsigned char)*p))++p;
                const char *start=p;
                while(*p && !isspace((unsigned char)*p))++p;
                if(size_t(p-start)==len && strncmp(start,flag,len)==0)
                    return(true);
            }
            return(false);
        }

        void ParseX86Features(CpuInfo *ci)
        {
            FILE *fp=fopen("/proc/cpuinfo","r");
            if(!fp)return;

            char line[1024];
            CpuFeatures &f=ci->features;
            bool has_vendor=false;
            bool has_brand=false;
            int processor_count=0;
            int package_ids[256];
            int package_count=0;
            int core_pkg[4096];
            int core_id[4096];
            int core_count=0;
            int current_pkg=0;

            while(fgets(line,sizeof(line),fp))
            {
                char *key;
                char *value;
                if(!SplitKeyValue(line,key,value))continue;

                if(strcmp(key,"processor")==0)
                {
                    ++processor_count;
                    current_pkg=0;
                }
                else if(strcmp(key,"physical id")==0)
                {
                    const int id=atoi(value);
                    current_pkg=id;
                    bool found=false;
                    for(int i=0;i<package_count;++i)
                        if(package_ids[i]==id){found=true;break;}
                    if(!found && package_count<256)
                        package_ids[package_count++]=id;
                }
                else if(strcmp(key,"core id")==0)
                {
                    const int cid=atoi(value);
                    const int pkg=current_pkg;
                    {
                        bool found=false;
                        for(int i=0;i<core_count;++i)
                            if(core_pkg[i]==pkg && core_id[i]==cid){found=true;break;}
                        if(!found && core_count<4096)
                        {
                            core_pkg[core_count]=pkg;
                            core_id[core_count]=cid;
                            ++core_count;
                        }
                    }
                }
                else if(strcmp(key,"vendor_id")==0 && !has_vendor)
                {
                    strncpy(f.vendor,value,sizeof(f.vendor)-1);
                    f.vendor[sizeof(f.vendor)-1]=0;
                    has_vendor=true;
                }
                else if(strcmp(key,"model name")==0 && !has_brand)
                {
                    strncpy(f.brand,value,sizeof(f.brand)-1);
                    f.brand[sizeof(f.brand)-1]=0;
                    has_brand=true;
                }
                else if(strcmp(key,"cpu family")==0)
                {
                    f.family=(uint32)atoi(value);
                }
                else if(strcmp(key,"model")==0)
                {
                    f.model=(uint32)atoi(value);
                }
                else if(strcmp(key,"stepping")==0)
                {
                    f.stepping=(uint32)atoi(value);
                }
                else if(strcmp(key,"flags")==0)
                {
                    f.has_mmx       = HasFlag(value,"mmx");
                    f.has_sse       = HasFlag(value,"sse");
                    f.has_sse2      = HasFlag(value,"sse2");
                    f.has_sse3      = HasFlag(value,"pni") || HasFlag(value,"sse3");
                    f.has_ssse3     = HasFlag(value,"ssse3");
                    f.has_sse4_1    = HasFlag(value,"sse4_1");
                    f.has_sse4_2    = HasFlag(value,"sse4_2");
                    f.has_avx       = HasFlag(value,"avx");
                    f.has_avx2      = HasFlag(value,"avx2");
                    f.has_avx512_f  = HasFlag(value,"avx512f");
                    f.has_avx512_dq = HasFlag(value,"avx512dq");
                    f.has_avx512_ifma=HasFlag(value,"avx512ifma");
                    f.has_avx512_pf = HasFlag(value,"avx512pf");
                    f.has_avx512_er = HasFlag(value,"avx512er");
                    f.has_avx512_cd = HasFlag(value,"avx512cd");
                    f.has_avx512_bw = HasFlag(value,"avx512bw");
                    f.has_avx512_vl = HasFlag(value,"avx512vl");
                    f.has_fma3      = HasFlag(value,"fma");
                    f.has_fma4      = HasFlag(value,"fma4");
                    f.has_aes       = HasFlag(value,"aes");
                    f.has_sha       = HasFlag(value,"sha_ni");
                    f.has_pclmulqdq = HasFlag(value,"pclmulqdq");
                    f.has_rdrand    = HasFlag(value,"rdrand");
                    f.has_rdseed    = HasFlag(value,"rdseed");
                    f.has_popcnt    = HasFlag(value,"popcnt");
                    f.has_lzcnt     = HasFlag(value,"lzcnt") || HasFlag(value,"abm");
                    f.has_prefetchw = HasFlag(value,"prefetchw") || HasFlag(value,"3dnowprefetch");
                }
            }

            fclose(fp);

            ci->logical_core_count=(uint)processor_count;
            ci->core_count=(uint)core_count;
            ci->cpu_count=(uint)(package_count>0?package_count:1);
        }
#endif
    }//namespace

    bool GetCpuInfo(CpuInfo *ci)
    {
        if(!ci)return(false);

        memset(ci,0,sizeof(CpuInfo));

        const long online=sysconf(_SC_NPROCESSORS_ONLN);
        if(online>0)
            ci->logical_core_count=(uint)online;

        ci->core_count=ci->logical_core_count;
        ci->cpu_count=1;

#if defined(__x86_64__) || defined(__i386__) || defined(_M_AMD64) || defined(_M_X64) || defined(_M_IX86)
        ci->arch=CpuArch::x86_64;
        ParseX86Features(ci);
#elif defined(__aarch64__) || defined(__arm__)
        ci->arch=CpuArch::ARMv8;
#else
        ci->arch=CpuArch::x86_64;
#endif

        if(ci->cpu_count==0)ci->cpu_count=1;
        if(ci->core_count==0)ci->core_count=ci->logical_core_count;
        if(ci->core_count==0)ci->core_count=1;

        return(true);
    }
}//namespace hgl
