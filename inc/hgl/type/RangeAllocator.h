#pragma once

#include <hgl/CoreType.h>
#include <hgl/type/ValueArray.h>

namespace hgl
{
    /**
     * 连续逻辑区间 [offset, offset + size)，单位由调用方解释（例如字节或元素）。
     */
    struct RangeSpan
    {
        uint64 offset = 0;
        uint64 size   = 0;
    };

    /**
     * 一次成功申请的身份句柄。
     *
     * 除区间位置外还携带分配器与代际身份：区间释放后在同一位置重新分配不会让旧句柄
     * 命中新占用；Reset 或 Init 也不会复活已失效句柄。句柄只证明分配归属，不表达
     * GPU 是否仍在使用，生命周期延迟由调用方自己的退休协调层负责。
     */
    class RangeAllocation
    {
        friend class RangeAllocator;

        uint64 offset_     = 0;
        uint64 size_       = 0;
        uint64 owner_      = 0;
        uint64 generation_ = 0;

    public:
        bool IsValid() const noexcept
        {
            return owner_ != 0 && generation_ != 0 && size_ != 0;
        }

        uint64 GetOffset() const noexcept { return offset_; }
        uint64 GetSize() const noexcept { return size_; }
    };

    struct RangeAllocatorStats
    {
        uint64 capacity      = 0;
        uint64 allocated     = 0;
        uint64 free_units    = 0;
        uint64 largest_free  = 0;
        uint32 active_ranges = 0;
        uint32 free_spans    = 0;
    };

    /**
     * 纯 CPU 的对齐连续逻辑区间分配器。
     *
     * 只处理 offset/size 的分配、对齐、切分、相邻空闲区合并与占用统计。单位是调用方
     * 约定的逻辑单位（BufferRangePool 用字节，顶点池用顶点/索引元素数），本类不解释
     * 单位。它不持有 GPU 资源，不包含用途证据或完成时钟语义。
     *
     * 原 (offset,size) 接口只表达位置，不防同址复用后的旧引用；需要身份校验的调用方
     * 必须使用 RangeAllocation 重载。RangeAllocator 不可复制/移动，句柄与实例绑定。
     */
    class RangeAllocator
    {
        uint64 capacity_ = 0;
        uint64 alignment_ = 1;
        uint64 allocated_ = 0;
        uint64 high_water_ = 0;

        ValueArray<RangeSpan> free_spans_;
        ValueArray<RangeAllocation> active_allocations_;

        uint64 owner_id_ = 0;
        uint64 next_generation_ = 0;

        bool EnsureFreeCapacity(const int required);
        bool EnsureActiveCapacity(const int required);
        void InsertFreeSpan(const uint64 offset, const uint64 size);

    public:
        RangeAllocator();
        ~RangeAllocator() = default;

        RangeAllocator(const RangeAllocator &) = delete;
        RangeAllocator &operator=(const RangeAllocator &) = delete;
        RangeAllocator(RangeAllocator &&) = delete;
        RangeAllocator &operator=(RangeAllocator &&) = delete;

        bool Init(const uint64 capacity, const uint64 alignment);
        void Reset();

        bool Acquire(const uint64 size,
                     RangeAllocation &out_allocation);
        bool Release(const RangeAllocation &allocation);

        bool Acquire(const uint64 size,
                     uint64 &out_offset,
                     uint64 &out_size);
        bool Release(const uint64 offset, const uint64 size);

        bool IsAllocated(const RangeAllocation &allocation) const;
        bool IsAllocated(const uint64 offset, const uint64 size) const;
        bool IsInitialized() const { return capacity_ != 0 && alignment_ != 0; }

        uint64 GetCapacity() const { return capacity_; }
        uint64 GetAlignment() const { return alignment_; }
        uint64 GetHighWaterMark() const { return high_water_; }
        RangeAllocatorStats GetStats() const;
    };
}//namespace hgl
