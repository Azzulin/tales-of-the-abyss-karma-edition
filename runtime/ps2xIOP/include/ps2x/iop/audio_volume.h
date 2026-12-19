#pragma once

// Per-class output volume (audio-vol-1214): gains on the host's mix only, never on guest data. Q16 amplitude
// (65536 = unity = the default): every stage skips its multiply at unity, so the default output is the same, sample
// for sample, as without this code.
//   Music   - CRI streams of the BGM files and the SPU2 voices of the resident sequenced-music bank
//   Effects - every other SPU2 voice (the sound driver's effects) and CRI streams of SE.AFS
//   Voice   - CRI streams of the other AFS files (event, skit, system and battle voices)
//   Movie   - the native movie player's audio
// toa.ini [Audio] MusicVolume / EffectsVolume / VoiceVolume / MovieVolume (0-100, default 100; src/main.cpp puts them
// in PS2X_AUDIO_VOL_MUSIC / _EFFECTS / _VOICE / _MOVIE, the env wins). Curve: amplitude = (percent / 100)^2.

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace ps2x::audio_volume
{
    enum Class : int
    {
        Music = 0,
        Effects = 1,
        Voice = 2,
        Movie = 3,
        kClassCount = 4
    };

    constexpr int32_t kUnity = 65536;

    // The resident sequenced-music bank (TOA_SFXBGM_MD00.BD, 842272 bytes) in SPU2 RAM, in halfwords: the game loads it
    // at boot at halfword 0x2820 and keeps it (finding 014; the Japanese disc has the same file at the same place). The sound driver's
    // effect banks (SE2 slots) sit above it (lowest seen 0x700A0). A voice that starts inside it is music.
    constexpr uint32_t kMusicBankStart = 0x02820u;
    constexpr uint32_t kMusicBankEnd = 0x02820u + 842272u / 2u;

    inline std::atomic<int32_t> g_gain[kClassCount] = {kUnity, kUnity, kUnity, kUnity};
    inline std::atomic<int> g_percent[kClassCount] = {100, 100, 100, 100};
    // TOA_CRI_AUDIO=cri: CRI's own IOP driver mixes music and voices into SPU2 core 0's ADMA input (no host split);
    // that input then follows Music.
    inline std::atomic<bool> g_criDriver{false};

    inline int32_t gain(Class c) noexcept { return g_gain[c].load(std::memory_order_relaxed); }

    // Music, Effects or Voice below 100 %: only then the mixers look at a stream's class at all.
    inline bool anyScaled() noexcept { return gain(Music) != kUnity || gain(Effects) != kUnity || gain(Voice) != kUnity; }

    inline int32_t gainFromPercent(int percent) noexcept
    {
        const int64_t p = std::clamp(percent, 0, 100);
        return static_cast<int32_t>((p * p * kUnity + 5000) / 10000); // 100 -> 65536 exactly, 50 -> 16384, 0 -> 0
    }

    inline void setPercent(Class c, int percent) noexcept
    {
        percent = std::clamp(percent, 0, 100);
        g_percent[c].store(percent, std::memory_order_relaxed);
        g_gain[c].store(gainFromPercent(percent), std::memory_order_relaxed);
    }

    // Callers skip this at unity (the byte-equal default).
    inline int32_t scale(int32_t sample, int32_t g) noexcept
    {
        return static_cast<int32_t>((static_cast<int64_t>(sample) * g + 0x8000) >> 16);
    }

    inline int16_t scale16(int16_t sample, int32_t g) noexcept
    {
        return static_cast<int16_t>(std::clamp<int32_t>(scale(sample, g), -32768, 32767));
    }

    // Once at start-up (PS2AudioBackend): reads the four env vars, prints one line.
    inline void loadFromEnv() noexcept
    {
        static const char *const kEnv[kClassCount] = {"PS2X_AUDIO_VOL_MUSIC", "PS2X_AUDIO_VOL_EFFECTS",
                                                      "PS2X_AUDIO_VOL_VOICE", "PS2X_AUDIO_VOL_MOVIE"};
        for (int c = 0; c < kClassCount; ++c)
        {
            const char *text = std::getenv(kEnv[c]);
            int percent = 100;
            if (text && *text)
            {
                char *end = nullptr;
                errno = 0;
                const long v = std::strtol(text, &end, 10);
                if (errno != 0 || end == text || *end != '\0' || v < 0 || v > 100)
                    std::fprintf(stderr, "[audio] %s=%s is not 0-100: 100 used\n", kEnv[c], text);
                else
                    percent = static_cast<int>(v);
            }
            setPercent(static_cast<Class>(c), percent);
        }
        std::fprintf(stderr, "[audio] volume music %d %%, effects %d %%, voice %d %%, movie %d %%\n",
                     g_percent[Music].load(), g_percent[Effects].load(), g_percent[Voice].load(), g_percent[Movie].load());
    }
}
