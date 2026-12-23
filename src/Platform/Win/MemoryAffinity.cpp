#include<hgl/platform/MemoryAffinity.h>
#include<windows.h>
#include<Psapi.h>
#include<memory.h>

namespace hgl
{
    void* NumaAlloc(size_t size, int numa_node)
    {
        if (size == 0) return nullptr;

        if (numa_node < 0)
        {
            // 使用默认分配
            return VirtualAlloc(nullptr, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        }

        // 在指定NUMA节点上分配内存
        return VirtualAllocExNuma(
            GetCurrentProcess(),
            nullptr,
            size,
            MEM_COMMIT | MEM_RESERVE,
            PAGE_READWRITE,
            numa_node
        );
    }

    void NumaFree(void* ptr, size_t size)
    {
        if (!ptr) return;

        VirtualFree(ptr, 0, MEM_RELEASE);
    }

    bool SetMemoryPolicy(int numa_node)
    {
        // Windows 没有与该接口对应的进程级内存策略；不虚报成功。
        (void)numa_node;
        return false;
    }

    bool ResetMemoryPolicy()
    {
        return false;
    }

    int GetMemoryNode(void* ptr)
    {
        if (!ptr) return -1;

        PSAPI_WORKING_SET_EX_INFORMATION info;
        info.VirtualAddress = ptr;

        if (!QueryWorkingSetEx(GetCurrentProcess(), &info, sizeof(info)))
            return -1;

        // Windows API不直接提供内存页面所在的NUMA节点信息
        // 返回-1表示无法确定
        return -1;
    }

    bool MigrateMemory(void* ptr, size_t size, int numa_node, MemoryMigrationResult *result)
    {
        if (result)
        {
            result->ptr = ptr;
            result->node_verified = false;
        }

        if (!result || !ptr || size == 0 || numa_node < 0)
            return false;

        ULONG highest_node = 0;

        if (!GetNumaHighestNodeNumber(&highest_node) || static_cast<ULONG>(numa_node) > highest_node)
            return false;

        ULONGLONG available = 0;

        if (!GetNumaAvailableMemoryNodeEx(static_cast<USHORT>(numa_node), &available) || available == 0)
            return false;

        // VirtualAllocExNuma 的节点放置由系统调用保证；Windows 没有查询该地址
        // 所属节点的对应接口，因此 node_verified 保持 false，不声称已独立确认。
        void* new_ptr = NumaAlloc(size, numa_node);

        if (!new_ptr)
            return false;

        memcpy(new_ptr, ptr, size);

        // 所有成功条件都满足后才释放旧分配；失败路径不改动原分配。
        NumaFree(ptr, size);
        result->ptr = new_ptr;
        return true;
    }
}//namespace hgl
