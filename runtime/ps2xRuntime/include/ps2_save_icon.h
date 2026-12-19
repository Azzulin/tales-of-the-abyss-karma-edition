#pragma once
// The save icon: while a state file is written (ps2x::savestate::saveIconVisible), a small ring of
// twelve dots in the window's bottom-right corner, the bright dot going round once a second. One layout for every
// renderer (native, PCSX2 GS, built-in): layout() turns the window size and the time into filled squares, each with
// its colour and opacity; the renderers only fill rectangles. Header only, no dependencies (the PCSX2 GS library
// includes it too).

#include <atomic>
#include <cmath>
#include <cstdint>

namespace ps2_save_icon
{
    inline constexpr int kDots = 12;
    inline constexpr uint32_t kDotRgb = 0xFFFFFFu;
    inline constexpr uint32_t kShadowRgb = 0x000000u;

    // The ring alone, centred at cx / cy, sized from unit (the smaller window side): also the boot notice's ring
    // (src/overlay/panel_raster.cpp), so both turn the same way. emit(x0, y0, x1, y1, rgb, alpha 0..1): first the
    // shadows, then the dots.
    template <typename Emit>
    void ring(double cx, double cy, int unit, double seconds, Emit &&emit)
    {
        const double radius = std::round(unit * 0.022);                 // 24 px at 1080
        const long dotRaw = std::lround(unit * 0.0056);
        const int dot = dotRaw < 2 ? 2 : static_cast<int>(dotRaw);
        const double turn = seconds - std::floor(seconds);              // 0..1, one turn a second
        const int head = static_cast<int>(turn * kDots) % kDots;
        const int shadow = dot / 3 < 1 ? 1 : dot / 3;
        constexpr double kPi = 3.14159265358979323846;
        for (int pass = 0; pass < 2; ++pass)
        {
            for (int i = 0; i < kDots; ++i)
            {
                const double angle = 2.0 * kPi * i / kDots - kPi / 2.0; // dot 0 at the top, clockwise
                const int x = static_cast<int>(std::lround(cx + radius * std::cos(angle))) - dot / 2;
                const int y = static_cast<int>(std::lround(cy + radius * std::sin(angle))) - dot / 2;
                const int behind = (head - i + kDots) % kDots;          // 0 = the bright dot, then its tail
                const float alpha = behind < 6 ? 1.0f - 0.13f * static_cast<float>(behind) : 0.25f;
                if (pass == 0)
                    emit(x + shadow, y + shadow, x + dot + shadow, y + dot + shadow, kShadowRgb, 0.5f * alpha);
                else
                    emit(x, y, x + dot, y + dot, kDotRgb, alpha);
            }
        }
    }

    // A box in the bottom-right corner the icon keeps clear of (the cutscene skip plate), in window pixels; right = 0:
    // none. While the icon's place overlaps it, the icon sits just above it instead, right edges aligned.
    struct Clear
    {
        int top = 0, right = 0;
    };

    // The save icon in the window's bottom-right corner. seconds: any clock in seconds.
    template <typename Emit>
    void layout(int width, int height, double seconds, Emit &&emit, Clear clear = {})
    {
        if (width < 64 || height < 64)
            return;
        const int unit = height < width ? height : width;
        const double radius = std::round(unit * 0.022);
        const int margin = static_cast<int>(std::lround(unit * 0.045)); // clear of the edge and of TV overscan
        double cx = width - margin - radius, cy = height - margin - radius;
        if (clear.right > 0 && clear.right <= width && clear.top > 0 && clear.top < height)
        {
            const long dotRaw = std::lround(unit * 0.0056);
            const int dot = dotRaw < 2 ? 2 : static_cast<int>(dotRaw);
            const double reach = radius + dot - dot / 2 + (dot / 3 < 1 ? 1 : dot / 3); // centre to the outer edge, shadow included
            const double gap = std::round(height * (12.0 / 1080.0));
            if (cy + reach > clear.top && cx - reach < clear.right && clear.top - gap - 2 * reach >= 0)
            {
                cx = clear.right - reach;
                cy = clear.top - gap - reach;
            }
        }
        ring(cx, cy, unit, seconds, emit);
    }

    // The native renderer's box to keep clear of (the overlay writes it, the present reads it; same process): top,
    // right, and the area they belong to, 16 bits each; 0 = none. A box of another area size is ignored.
    inline std::atomic<uint64_t> g_nativeClear{0};
    inline void setNativeClear(uint32_t top, uint32_t right, uint32_t areaWidth, uint32_t areaHeight)
    {
        const bool ok = right && top && areaWidth <= 0xFFFFu && areaHeight <= 0xFFFFu && top <= 0xFFFFu && right <= 0xFFFFu;
        g_nativeClear.store(ok ? (uint64_t(top) << 48u) | (uint64_t(right) << 32u) | (uint64_t(areaWidth) << 16u) | areaHeight : 0u,
                            std::memory_order_relaxed);
    }
    inline Clear nativeClear(uint32_t areaWidth, uint32_t areaHeight)
    {
        const uint64_t v = g_nativeClear.load(std::memory_order_relaxed);
        if (!v || ((v >> 16u) & 0xFFFFu) != areaWidth || (v & 0xFFFFu) != areaHeight)
            return {};
        return {static_cast<int>(v >> 48u), static_cast<int>((v >> 32u) & 0xFFFFu)};
    }
}
