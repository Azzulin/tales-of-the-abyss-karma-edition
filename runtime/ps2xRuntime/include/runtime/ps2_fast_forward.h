#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>

// Fast-forward (B3.3): while the key is held (Backspace, toa.ini [Input] FastForwardKey) the EE no longer waits for real
// time (no pacing sleep, no wait for the next vblank's host time), the GS presents at most about 60 images a second (the
// others are skipped; the emulation, the drawing included, still runs), the audio drops what the SPU2 makes. Released,
// the next vblank's host time is re-anchored to now and the audio queue refills to its prime. Never on by itself.
//
// Cutscene skip (cutscene-skip-1214) runs the same way through setSkip(): the game goes on at full speed until the
// event ends. While it runs the presents drop to about 10 a second (a covered screen), and the native GS may drop the
// draws (setDiscardDraws) since nothing drawn is shown.
namespace ps2x::ff
{
    inline std::atomic<bool> g_active{false};  // the fast-forward key is held
    inline std::atomic<bool> g_skip{false};    // a cutscene skip runs (src/cutscene_skip.cpp)
    inline std::atomic<bool> g_scene{false};   // a scene runs faster (src/dialogue_flow.cpp): kSceneSpeed times, not as fast as it can
    inline std::atomic<bool> g_discard{false}; // the threaded GS drops draw commands (cutscene skip, native only)

    inline bool active() noexcept
    {
        return g_active.load(std::memory_order_relaxed) || g_skip.load(std::memory_order_relaxed) || g_scene.load(std::memory_order_relaxed);
    }
    inline bool skipping() noexcept { return g_skip.load(std::memory_order_relaxed); }
    inline bool discardDraws() noexcept { return g_discard.load(std::memory_order_relaxed); }

    // Only the scene's: the scheduler still waits for real time, a kSceneSpeed-th of a field for each field.
    inline constexpr int kSceneSpeed = 3;
    inline bool sceneOnly() noexcept
    {
        return g_scene.load(std::memory_order_relaxed) && !g_active.load(std::memory_order_relaxed) && !g_skip.load(std::memory_order_relaxed);
    }
    inline void setScene(bool on) noexcept // EE thread
    {
        if (g_scene.exchange(on, std::memory_order_acq_rel) != on)
            std::fprintf(stderr, "[ff] scene %s\n", on ? "on" : "off");
    }

    // The shortest gap between two presents while fast (ms): 16 for the key, 100 for a skip (nothing new is shown).
    inline double presentGapMs() noexcept { return skipping() ? 100.0 : 16.0; }

    // EE thread (cutscene skip): the skip runs / stops. Logged like the key.
    inline void setSkip(bool on) noexcept
    {
        if (g_skip.exchange(on, std::memory_order_acq_rel) != on)
            std::fprintf(stderr, "[ff] skip %s\n", on ? "on" : "off");
    }
    inline void setDiscardDraws(bool on) noexcept { g_discard.store(on, std::memory_order_release); }

    // The host thread, once per input sample. `fields` is the game's field counter (for the log line).
    inline void update(bool held, uint64_t fields) noexcept
    {
        static std::chrono::steady_clock::time_point since;
        static uint64_t fieldsSince = 0u;
        if (held == g_active.load(std::memory_order_relaxed))
            return;
        const auto now = std::chrono::steady_clock::now();
        if (held)
        {
            since = now;
            fieldsSince = fields;
            std::fprintf(stderr, "[ff] on\n");
        }
        else
        {
            std::fprintf(stderr, "[ff] off %.1f %llu\n", std::chrono::duration<double>(now - since).count(),
                         static_cast<unsigned long long>(fields - fieldsSince));
        }
        g_active.store(held, std::memory_order_release);
    }
}
