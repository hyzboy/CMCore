#pragma once

/**
 * 当前线程的进程内标识。
 *
 * 只用于「拥有者线程」归属校验与诊断输出：
 *   · 同一进程内，同一线程的返回值稳定且唯一；
 *   · 不保证跨进程可比，不得持久化、不得用作身份 ID；
 *   · 线程结束后该值可能被复用，不能用来判断「某个线程是否还活着」。
 *
 * 实现在 CMCore 的平台线程源文件中，避免把平台头文件带进广泛包含的组件头。
 */

#include <hgl/type/DataType.h>

namespace hgl
{
    uint64 CurrentThreadID() noexcept;
}//namespace hgl