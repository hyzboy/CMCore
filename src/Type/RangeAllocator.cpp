#include <hgl/type/RangeAllocator.h>
#include <hgl/sync/Atomic.h>
#include <limits>

namespace hgl
{
    namespace
    {
        atom<uint64> g_next_range_allocator_id{0};

        uint64 NextRangeAllocatorId()
        {
            const uint64 id = g_next_range_allocator_id.fetch_add(1) + 1;
            return id != 0 ? id : 1;
        }

        bool AlignUp(const uint64 value,
                     const uint64 alignment,
                     uint64 &out)
        {
            if (alignment == 0)
                return false;

            const uint64 rem = value % alignment;
            if (rem == 0)
            {
                out = value;
                return true;
            }

            const uint64 add = alignment - rem;
            if (value > (std::numeric_limits<uint64>::max)() - add)
                return false;

            out = value + add;
            return true;
        }
    }

    RangeAllocator::RangeAllocator():owner_id_(NextRangeAllocatorId()){}

    bool RangeAllocator::EnsureFreeCapacity(const int required)
    {
        if (required < 0)
            return false;
        if (required <= free_spans_.GetAllocCount())
            return true;

        try
        {
            free_spans_.Reserve(required);
        }
        catch (...)
        {
            return false;
        }

        return required <= free_spans_.GetAllocCount();
    }

    bool RangeAllocator::EnsureActiveCapacity(const int required)
    {
        if (required < 0)
            return false;
        if (required <= active_allocations_.GetAllocCount())
            return true;

        try
        {
            active_allocations_.Reserve(required);
        }
        catch (...)
        {
            return false;
        }

        return required <= active_allocations_.GetAllocCount();
    }

    bool RangeAllocator::Init(const uint64 capacity, const uint64 alignment)
    {
        if (capacity == 0 || alignment == 0)
            return false;

        // 先保证元数据容量，再改变逻辑状态；分配失败时原状态保持不变。
        if (!EnsureFreeCapacity(1) || !EnsureActiveCapacity(1))
            return false;

        capacity_ = capacity;
        alignment_ = alignment;
        allocated_ = 0;
        high_water_ = 0;
        free_spans_.Clear();
        active_allocations_.Clear();

        RangeSpan all;
        all.offset = 0;
        all.size = capacity;
        free_spans_.Add(all);
        return true;
    }

    void RangeAllocator::Reset()
    {
        capacity_ = 0;
        alignment_ = 1;
        allocated_ = 0;
        high_water_ = 0;
        free_spans_.Clear();
        active_allocations_.Clear();
    }

    // 前置条件：offset/size 是容量内一段与现有空闲段不重叠的区间，且空闲表容量
    // 已足以容纳新增项。该函数不分配内存，不返回逻辑失败。
    void RangeAllocator::InsertFreeSpan(const uint64 offset, const uint64 size)
    {
        if (size == 0)
            return;

        const uint64 end = offset + size;
        int pos = 0;
        while (pos < free_spans_.GetCount() && free_spans_[pos].offset < offset)
            ++pos;

        const bool merge_prev = pos > 0
                             && free_spans_[pos - 1].offset + free_spans_[pos - 1].size == offset;
        const bool merge_next = pos < free_spans_.GetCount()
                             && end == free_spans_[pos].offset;

        if (merge_prev)
        {
            free_spans_[pos - 1].size += size;
            if (merge_next)
            {
                free_spans_[pos - 1].size += free_spans_[pos].size;
                free_spans_.Delete(pos, 1);
            }
            return;
        }

        if (merge_next)
        {
            free_spans_[pos].offset = offset;
            free_spans_[pos].size += size;
            return;
        }

        RangeSpan span;
        span.offset = offset;
        span.size = size;
        free_spans_.Insert(pos, span);
    }

    bool RangeAllocator::Acquire(const uint64 size,
                                 RangeAllocation &out_allocation)
    {
        out_allocation = RangeAllocation();

        if (!IsInitialized() || size == 0 || size > capacity_)
            return false;

        int best = -1;
        uint64 best_aligned = 0;
        uint64 best_waste = (std::numeric_limits<uint64>::max)();

        for (int i = 0; i < free_spans_.GetCount(); ++i)
        {
            const RangeSpan &span = free_spans_[i];
            const uint64 span_end = span.offset + span.size;
            if (span_end < span.offset)
                continue;

            uint64 aligned = 0;
            if (!AlignUp(span.offset, alignment_, aligned))
                continue;
            if (aligned < span.offset || aligned > span_end)
                continue;

            const uint64 avail = span_end - aligned;
            if (avail < size)
                continue;

            const uint64 waste = avail - size;
            if (waste < best_waste)
            {
                best_waste = waste;
                best = i;
                best_aligned = aligned;
            }
        }

        if (best < 0)
            return false;

        // 预先保证元数据容量：切分后最多比原来多一个空闲段，活跃项多一个。
        // 此处失败不改变任何逻辑状态。
        if (!EnsureFreeCapacity(free_spans_.GetCount() + 1)
         || !EnsureActiveCapacity(active_allocations_.GetCount() + 1))
            return false;

        const RangeSpan chosen = free_spans_[best];
        const uint64 chosen_end = chosen.offset + chosen.size;
        if (!free_spans_.Delete(best, 1))
            return false;

        RangeAllocation allocation;
        allocation.offset_ = best_aligned;
        allocation.size_ = size;
        allocation.owner_ = owner_id_;
        allocation.generation_ = ++next_generation_;
        if (allocation.generation_ == 0)
            allocation.generation_ = ++next_generation_;

        // 以下步骤只操作已预留容量的存储，不再有可返回失败的分配或校验。
        active_allocations_.Add(allocation);

        if (best_aligned > chosen.offset)
            InsertFreeSpan(chosen.offset, best_aligned - chosen.offset);

        const uint64 tail_offset = best_aligned + size;
        if (tail_offset < chosen_end)
            InsertFreeSpan(tail_offset, chosen_end - tail_offset);

        allocated_ += size;
        if (best_aligned + size > high_water_)
            high_water_ = best_aligned + size;

        out_allocation = allocation;
        return true;
    }

    bool RangeAllocator::Acquire(const uint64 size,
                                 uint64 &out_offset,
                                 uint64 &out_size)
    {
        RangeAllocation allocation;
        if (!Acquire(size, allocation))
        {
            out_offset = 0;
            out_size = 0;
            return false;
        }

        out_offset = allocation.GetOffset();
        out_size = allocation.GetSize();
        return true;
    }

    bool RangeAllocator::Release(const RangeAllocation &allocation)
    {
        if (!IsInitialized() || !allocation.IsValid() || allocation.owner_ != owner_id_)
            return false;

        const RangeAllocation target = allocation;
        int active_index = -1;

        for (int i = 0; i < active_allocations_.GetCount(); ++i)
        {
            const RangeAllocation &active = active_allocations_[i];
            if (active.generation_ == target.generation_
             && active.offset_ == target.offset_
             && active.size_ == target.size_)
            {
                active_index = i;
                break;
            }
        }

        if (active_index < 0)
            return false;

        // 归还可能需要新增空闲段；先确认元数据容量，失败不删除活跃项。
        if (!EnsureFreeCapacity(free_spans_.GetCount() + 1))
            return false;

        active_allocations_.Delete(active_index, 1);
        InsertFreeSpan(target.offset_, target.size_);

        if (allocated_ >= target.size_)
            allocated_ -= target.size_;
        else
            allocated_ = 0;
        return true;
    }

    bool RangeAllocator::Release(const uint64 offset, const uint64 size)
    {
        if (!IsInitialized() || size == 0)
            return false;

        for (int i = 0; i < active_allocations_.GetCount(); ++i)
        {
            const RangeAllocation active = active_allocations_[i];
            if (active.offset_ == offset && active.size_ == size)
                return Release(active);
        }
        return false;
    }

    bool RangeAllocator::IsAllocated(const RangeAllocation &allocation) const
    {
        if (!allocation.IsValid() || allocation.owner_ != owner_id_)
            return false;

        for (int i = 0; i < active_allocations_.GetCount(); ++i)
        {
            const RangeAllocation &active = active_allocations_[i];
            if (active.generation_ == allocation.generation_
             && active.offset_ == allocation.offset_
             && active.size_ == allocation.size_)
                return true;
        }
        return false;
    }

    bool RangeAllocator::IsAllocated(const uint64 offset, const uint64 size) const
    {
        for (int i = 0; i < active_allocations_.GetCount(); ++i)
        {
            const RangeAllocation &active = active_allocations_[i];
            if (active.offset_ == offset && active.size_ == size)
                return true;
        }
        return false;
    }

    RangeAllocatorStats RangeAllocator::GetStats() const
    {
        RangeAllocatorStats stats;
        stats.capacity = capacity_;
        stats.allocated = allocated_;
        stats.free_units = (capacity_ >= allocated_) ? (capacity_ - allocated_) : 0;
        stats.active_ranges = static_cast<uint32>(active_allocations_.GetCount());
        stats.free_spans = static_cast<uint32>(free_spans_.GetCount());

        for (int i = 0; i < free_spans_.GetCount(); ++i)
        {
            if (free_spans_[i].size > stats.largest_free)
                stats.largest_free = free_spans_[i].size;
        }
        return stats;
    }
}//namespace hgl
