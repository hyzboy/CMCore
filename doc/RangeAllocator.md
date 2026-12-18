# RangeAllocator 通用连续逻辑区间分配器

`inc/hgl/type/RangeAllocator.h` 提供不依赖 GPU API 的连续逻辑区间管理。
顶点/索引元素池、BufferRangePool 的字节块、BlockPool 的块号和 DeviceMemoryPool 的块子分配
都使用同一套容量、对齐、切分、相邻空闲段合并与统计实现。

## 契约

- 区间为半开区间 `[offset, offset + size)`；`offset`、`size` 的单位由调用方解释，核心不换算字节或元素。
- `Acquire` 只返回满足起点对齐的区间；请求大小按调用方给的原值计入占用，不隐含向上取整。
- `RangeAllocation` 携带分配器身份与代际；重复归还、跨分配器归还、`Reset`/`Init` 后或同址复用后的旧句柄均被拒绝。
- `IsValid` 只说明句柄结构完整；当前是否仍活跃必须用 `IsAllocated` 查询。
- 仅提供位置与大小的旧重载用于无身份需求的历史调用方，不防同址复用后的旧引用误释放；新消费者应使用句柄重载。
- 核心不持有缓冲、不判断 GPU 完成，也不实现延迟退休。借用、用途证据和完成水位由上层协调，确认可归还后再调用 `Release`。
- 失败申请和失败释放在改变占用或活跃表之前完成校验与元数据容量预留；无逻辑变更时不会扣减占用或制造重叠区间。

## 资源与复杂度

空闲段表按起点有序，活跃表保存句柄。`Acquire` 查找最佳适配段（等价浪费最小的可用段），
切分并维护左/右空闲段；`Release` 删除活跃项并与相邻空闲段合并。元数据随活跃项和空闲段数量按需增长，
不随容量（元素数/字节数）预分配；失败前先校验并预留元数据容量，不在半更新状态上返回失败。

## 迁移与兼容说明

- 旧 `hgl::BlockAllocator` 已移除，仓库内调用方迁移到 `hgl::RangeAllocator`；外部源码与二进制需重新迁移/编译，不提供旧类适配层。
- Vulkan 层的 `RangeAllocator.h` 兼容别名已移除；调用方直接包含 `<hgl/type/RangeAllocator.h>` 并使用 `hgl::RangeAllocator` / `hgl::RangeAllocation`，原 Vulkan 符号不再提供。
- 旧的 `(offset,size)` 重载暂时保留，但只用于无身份需求的历史调用方，不防同址复用后的旧引用误释放。
- 迁移保持容量、对齐、归还安全与生命周期契约，不保证相同请求序列的偏移与旧实现逐个一致。
- `BlockPool` 公开的 `uint32` 块号仍不带世代；`BufferRangePool` 的 control token 与用途证据、`GeometryBufferPool` 的退休队列、`DeviceMemoryPool` 的设备对齐与映射策略继续留在各自上层。
