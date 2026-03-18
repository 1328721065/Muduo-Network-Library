#pragma once

#include <unistd.h>
#include <sys/syscall.h>

namespace CurrentThread
{
    // __thread 是 GCC/Clang 的关键字。
    // 它表示：这个变量不是全局共享的，而是“每一个线程都独立拥有一份专属的 t_cachedTid”
    extern __thread int t_cachedTid;

    void cacheTid();
    inline int tid()
    {
        // 没有任何逻辑上的作用,只是表明只有第一次进门才需要去内核查 ID，之后全都有缓存了！
        // 只需要顺着不成立的那条路去全速运行，绝对错不了
        if (__builtin_expect(t_cachedTid == 0, 0))
        {
            cacheTid();
        }
        return t_cachedTid;
    }
}