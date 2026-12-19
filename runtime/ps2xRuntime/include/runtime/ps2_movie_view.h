#pragma once

// The game's movies on screen. Every movie frame is 512x448 and stands for a 4:3 picture; the anime and story movies
// carry black bars above and below the picture inside that frame. While one plays, the movie player (src/fmv) names
// the rows that hold the picture, and the renderer's present shows only those, in the picture's own shape, whatever
// [Display] Aspect / Widescreen says for the game. Its own header so that changing it does not rebuild the generated code.

#include <atomic>
#include <cstdint>

namespace ps2_movie_view
{
    constexpr uint32_t kFrameRows = 448;

    struct Rows
    {
        uint32_t top = 0;
        uint32_t count = 0; // 0: no movie on screen; kFrameRows: the whole frame is picture
    };

    inline std::atomic<uint32_t> g_rows{0};  // top << 16 | count
    inline std::atomic<uint32_t> g_touch{0}; // counts the game's calls for a frame

    inline void set(uint32_t top, uint32_t count) { g_rows.store(top << 16 | count, std::memory_order_relaxed); }
    inline void clear() { g_rows.store(0, std::memory_order_relaxed); }
    inline void touch() { g_touch.fetch_add(1, std::memory_order_relaxed); }

    // The presenting side's view (one thread; tick: about 60 a second). A movie the game no longer asks for frames of
    // (a save state loaded over it, which may set the tick back) is off after a second.
    class Reader
    {
    public:
        Rows read(uint64_t tick)
        {
            const uint32_t rows = g_rows.load(std::memory_order_relaxed);
            const uint32_t touch = g_touch.load(std::memory_order_relaxed);
            if (touch != m_touch)
            {
                m_touch = touch;
                m_since = tick;
            }
            if (!rows || (tick > m_since ? tick - m_since : m_since - tick) > 60u)
                return {};
            return {rows >> 16, rows & 0xFFFFu};
        }

    private:
        uint32_t m_touch = 0;
        uint64_t m_since = 0;
    };

    // Width / height of `count` rows of a movie frame.
    inline float aspect(uint32_t count) { return count ? 4.0f / 3.0f * static_cast<float>(kFrameRows) / static_cast<float>(count) : 0.0f; }
}
