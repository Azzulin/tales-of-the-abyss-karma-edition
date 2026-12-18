#pragma once
// A host hook that changes guest memory around a guest function (src/widescreen.h: the 2D's vertices) must see that
// function end before it puts the memory back. A checkpoint inside (a thread switch, an interrupt) makes the function return
// half way and the scheduler later resumes the original, not the hook: the second half then works on the memory already put
// back. While an EeHold lives, the checkpoints only add their cycles, as inside their budget; what is due comes at the first
// one after it. At most kMaxCycles (1 ms of the EE): a function that waits for an interrupt is let go, as without a hold.
// EE thread only. PS2X_EE_HOLD=0 turns it off.
#include <cstdint>

extern uint64_t g_ps2xEeDeferred;
extern uint64_t g_ps2xEeHoldUntil; // 0: no hold; else checkpoints defer while g_ps2xEeDeferred stays below it

namespace ps2x
{
    class EeHold
    {
    public:
        static constexpr uint64_t kMaxCycles = 300000u;
        EeHold() noexcept : m_before(g_ps2xEeHoldUntil)
        {
            if (m_before == 0u && enabled())
                g_ps2xEeHoldUntil = g_ps2xEeDeferred + kMaxCycles;
        }
        ~EeHold() { g_ps2xEeHoldUntil = m_before; }
        EeHold(const EeHold &) = delete;
        EeHold &operator=(const EeHold &) = delete;

    private:
        static bool enabled() noexcept;
        uint64_t m_before;
    };
} // namespace ps2x
