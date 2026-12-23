#pragma once

#include<stdint.h>
#include<stddef.h>
#include<type_traits>

namespace hgl
{
    /**
     * 在指定NUMA节点上分配内存
     * @param size 要分配的内存大小(字节)
     * @param numa_node NUMA节点ID，-1表示使用默认节点
     * @return 分配的内存指针，失败返回nullptr
     */
    void* NumaAlloc(size_t size, int numa_node = -1);

    /**
     * 释放NUMA内存
     * @param ptr 要释放的内存指针
     * @param size 内存大小(字节)
     */
    void NumaFree(void* ptr, size_t size);

    /**
     * 在指定NUMA节点上分配对象
     * @tparam T 对象类型
     * @tparam Args 构造函数参数类型
     * @param numa_node NUMA节点ID，-1表示使用默认节点
     * @param args 构造函数参数
     * @return 分配的对象指针，失败返回nullptr
     */
    template<typename T, typename... Args>
    T* NumaNew(int numa_node, Args&&... args)
    {
        void* ptr = NumaAlloc(sizeof(T), numa_node);
        if (!ptr) return nullptr;

        return new (ptr) T(static_cast<Args&&>(args)...);
    }

    /**
     * 释放NUMA对象
     * @tparam T 对象类型
     * @param ptr 要释放的对象指针
     */
    template<typename T>
    void NumaDelete(T* ptr)
    {
        if (!ptr) return;

        ptr->~T();
        NumaFree(ptr, sizeof(T));
    }

    /**
     * 在指定NUMA节点上分配数组
     * @tparam T 数组元素类型
     * @param count 数组元素数量
     * @param numa_node NUMA节点ID，-1表示使用默认节点
     * @return 分配的数组指针，失败返回nullptr
     */
    template<typename T>
    T* NumaNewArray(size_t count, int numa_node = -1)
    {
        if (count == 0) return nullptr;

        size_t total_size = sizeof(T) * count;
        void* ptr = NumaAlloc(total_size, numa_node);
        if (!ptr) return nullptr;

        T* array = static_cast<T*>(ptr);

        // 对于非平凡类型，需要调用构造函数
        if (!std::is_trivially_constructible<T>::value)
        {
            for (size_t i = 0; i < count; ++i)
            {
                new (&array[i]) T();
            }
        }

        return array;
    }

    /**
     * 释放NUMA数组
     * @tparam T 数组元素类型
     * @param ptr 要释放的数组指针
     * @param count 数组元素数量
     */
    template<typename T>
    void NumaDeleteArray(T* ptr, size_t count)
    {
        if (!ptr || count == 0) return;

        // 对于非平凡类型，需要调用析构函数
        if (!std::is_trivially_destructible<T>::value)
        {
            for (size_t i = 0; i < count; ++i)
            {
                ptr[i].~T();
            }
        }

        NumaFree(ptr, sizeof(T) * count);
    }

    /**
     * 设置内存策略，将内存优先分配到指定的NUMA节点
     * @param numa_node NUMA节点ID
     * @return 是否设置成功
     */
    bool SetMemoryPolicy(int numa_node);

    /**
     * 恢复默认内存策略
     * @return 是否恢复成功
     */
    bool ResetMemoryPolicy();

    /**
     * 获取指定内存地址所在的NUMA节点
     * @param ptr 内存地址
     * @return NUMA节点ID，失败返回-1
     */
    int GetMemoryNode(void* ptr);

    /**
     * 一次内存迁移调用的结果。
     * 成功时 ptr 为新分配地址；失败时 ptr 保持为原始地址，调用方仍拥有并使用原分配。
     */
    struct MemoryMigrationResult
    {
        void *ptr;
        bool node_verified;     ///< 后端是否实际查询并确认了目标节点；无法查询时为 false
    };

    /**
     * 将 NumaAlloc 分配的原始字节块重定位到指定 NUMA 节点。
     *
     * 只适用于调用方独占所有权、没有内部指针或外部指针指向其内部的字节块；
     * 含指针、自引用或需要构造/析构对象的非平凡类型不能直接迁移。
     * 成功时旧地址及所有别名立即失效，调用方必须使用 result->ptr，并以相同的
     * size 调用 NumaFree(result->ptr, size) 释放。失败时原始分配及内容保持不变，
     * result->ptr 仍等于传入的 ptr。
     *
     * @param ptr 由 NumaAlloc 分配的地址
     * @param size 原始分配大小（字节）
     * @param numa_node 目标 NUMA 节点 ID，必须 >= 0
     * @param result 必填，返回迁移后的有效地址和节点验证状态
     * @return 是否完成重定位；不支持目标节点或平台无法保证放置时返回 false
     */
    bool MigrateMemory(void* ptr, size_t size, int numa_node, MemoryMigrationResult *result);
}//namespace hgl
