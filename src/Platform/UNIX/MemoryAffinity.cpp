#include<hgl/platform/MemoryAffinity.h>
#include<stdlib.h>
#include<string.h>
#include<sys/mman.h>

// NUMA support is enabled explicitly by the platform build when libnuma is available.
#ifdef HGL_PLATFORM_HAVE_NUMA
#include<numa.h>
#include<numaif.h>
#endif

namespace hgl
{
    namespace
    {
#ifdef HGL_PLATFORM_HAVE_NUMA
        bool NumaNodeAvailable(int numa_node)
        {
            return numa_available() == 0 && numa_node >= 0 &&
                   numa_node_size64(numa_node, nullptr) > 0;
        }
#endif
    }

    void* NumaAlloc(size_t size, int numa_node)
    {
        if (size == 0) return nullptr;

#ifdef HGL_PLATFORM_HAVE_NUMA
        if (numa_available() == 0)
        {
            if (numa_node < 0)
            {
                // 使用默认策略
                return numa_alloc(size);
            }
            else
            {
                if (!NumaNodeAvailable(numa_node))
                    return nullptr;

                // 在指定节点上分配
                return numa_alloc_onnode(size, numa_node);
            }
        }
#endif

        // 无法使用 libnuma 时，只能提供默认节点分配。
        // 指定了目标节点却没有可保证放置的后端时返回失败，避免把本地内存冒充为远程节点内存。
        if (numa_node >= 0)
            return nullptr;

        // 回退到标准分配
        // 使用mmap以支持大页面和更好的控制
        void* ptr = mmap(nullptr, size, PROT_READ | PROT_WRITE,
                        MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);

        if (ptr == MAP_FAILED)
            return nullptr;

        return ptr;
    }

    void NumaFree(void* ptr, size_t size)
    {
        if (!ptr) return;

#ifdef HGL_PLATFORM_HAVE_NUMA
        if (numa_available() == 0)
        {
            numa_free(ptr, size);
            return;
        }
#endif

        // 使用munmap释放
        munmap(ptr, size);
    }

    bool SetMemoryPolicy(int numa_node)
    {
#ifdef HGL_PLATFORM_HAVE_NUMA
        if (!NumaNodeAvailable(numa_node)) return false;

        struct bitmask *nodemask = numa_allocate_nodemask();
        if (!nodemask) return false;

        numa_bitmask_clearall(nodemask);
        numa_bitmask_setbit(nodemask, numa_node);
        numa_set_membind(nodemask);
        numa_free_nodemask(nodemask);

        // numa_set_membind 没有返回值，查询实际策略确认调用生效。
        int mode = MPOL_DEFAULT;
        unsigned long actual_mask[16] = {};
        constexpr unsigned long mask_bits = sizeof(actual_mask) * 8;

        if (get_mempolicy(&mode, actual_mask, mask_bits, nullptr, 0) != 0)
            return false;

        if (mode != MPOL_BIND)
            return false;

        const unsigned int word = static_cast<unsigned int>(numa_node) / (sizeof(unsigned long) * 8);
        if (word >= sizeof(actual_mask) / sizeof(actual_mask[0]))
            return false;

        for (unsigned int i = 0; i < sizeof(actual_mask) / sizeof(actual_mask[0]); ++i)
        {
            const unsigned long expected = i == word
                ? (1UL << (static_cast<unsigned int>(numa_node) % (sizeof(unsigned long) * 8)))
                : 0UL;
            if (actual_mask[i] != expected)
                return false;
        }

        return true;
#else
        (void)numa_node;
        return false;
#endif
    }

    bool ResetMemoryPolicy()
    {
#ifdef HGL_PLATFORM_HAVE_NUMA
        if (numa_available() != 0)
            return false;

        numa_set_localalloc();

        int mode = MPOL_DEFAULT;
        if (get_mempolicy(&mode, nullptr, 0, nullptr, 0) != 0)
            return false;

        return mode == MPOL_DEFAULT;
#else
        return false;
#endif
    }

    int GetMemoryNode(void* ptr)
    {
        if (!ptr) return -1;

#ifdef HGL_PLATFORM_HAVE_NUMA
        if (numa_available() == 0)
        {
            int node = -1;
            if (get_mempolicy(&node, nullptr, 0, ptr, MPOL_F_NODE | MPOL_F_ADDR) == 0)
            {
                return node;
            }
        }
#endif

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

#ifdef HGL_PLATFORM_HAVE_NUMA
        if (!NumaNodeAvailable(numa_node))
            return false;

        // 使用新分配重定位字节块；不调用进程级 numa_migrate_pages。
        void *new_ptr = numa_alloc_onnode(size, numa_node);
        if (!new_ptr)
            return false;

        memcpy(new_ptr, ptr, size);

        const int actual_node = GetMemoryNode(new_ptr);

        if (actual_node != numa_node)
        {
            numa_free(new_ptr, size);
            return false;
        }

        // 确认新地址已位于目标节点后再释放旧分配，失败时旧分配保持不变。
        NumaFree(ptr, size);
        result->ptr = new_ptr;
        result->node_verified = true;
        return true;
#else
        // 没有 libnuma 时无法保证指定节点放置，明确失败并保留原分配。
        return false;
#endif
    }
}//namespace hgl
