#include<hgl/platform/MemoryAffinity.h>
#include<hgl/log/Log.h>

#include<string.h>

using namespace hgl;

namespace
{
    bool CheckPattern(const void *ptr,size_t size,unsigned char seed)
    {
        const unsigned char *bytes=static_cast<const unsigned char *>(ptr);

        for(size_t i=0;i<size;++i)
            if(bytes[i]!=static_cast<unsigned char>(seed+static_cast<unsigned char>(i)))
                return(false);

        return(true);
    }

    int Fail(const char *name,int code)
    {
        GLogError(u8"MemoryMigrationTest failed: %s",name);
        return(code);
    }
}

int main()
{
    constexpr size_t size=4096;
    void *original=NumaAlloc(size,-1);

    if(!original)
        return(Fail("NumaAlloc default node",1));

    unsigned char *bytes=static_cast<unsigned char *>(original);

    for(size_t i=0;i<size;++i)
        bytes[i]=static_cast<unsigned char>(1+i);

    MemoryMigrationResult result{original,false};

    if(MigrateMemory(nullptr,size,0,&result)||result.ptr!=nullptr||result.node_verified)
        return(Fail("null source must fail",2));

    result.ptr=original;

    if(MigrateMemory(original,0,0,&result)||result.ptr!=original||!CheckPattern(original,size,1))
        return(Fail("zero size must preserve original",3));

    if(MigrateMemory(original,size,-1,&result)||result.ptr!=original||!CheckPattern(original,size,1))
        return(Fail("negative node must preserve original",4));

    if(MigrateMemory(original,size,0,nullptr)||!CheckPattern(original,size,1))
        return(Fail("null result must preserve original",5));

    if(MigrateMemory(original,size,100000,&result)||result.ptr!=original||!CheckPattern(original,size,1))
        return(Fail("invalid node must preserve original",6));

    // 节点 0 在 Windows 上应成功；Linux 没有 libnuma 时允许明确失败。
    const bool migrated=MigrateMemory(original,size,0,&result);

    if(migrated)
    {
        if(!result.ptr||!CheckPattern(result.ptr,size,1))
            return(Fail("successful migration must preserve bytes",7));

        if(result.node_verified)
        {
            const int node=GetMemoryNode(result.ptr);
            if(node!=0)
                return(Fail("verified node must match target",8));
        }

        // 成功后旧地址已失效，只释放返回的新地址。
        NumaFree(result.ptr,size);
    }
    else
    {
        if(result.ptr!=original||result.node_verified||!CheckPattern(original,size,1))
            return(Fail("failed migration must keep original",9));

        NumaFree(original,size);
    }

    return(0);
}
