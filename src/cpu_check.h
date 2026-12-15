// The processor features toa needs, read once at start-up by toa (src/cpu_check.cpp, before any other code of the
// program runs) and by the launcher (before Play, and to explain toa's exit code 3). Header-only, shared.
//
// What is needed (the build's own flags): the recompiled game code uses SSE4.1 everywhere (-msse4.1); on Windows the
// runtime is compiled with /arch:AVX (runtime/ps2xRuntime/cmake/ReleaseMode.cmake), so AVX too, and Windows must save
// the AVX registers (OSXSAVE + XCR0). AVX2 is never needed: its few paths check the CPU themselves. Other systems: x86-64
// Linux SSE4.1 only; arm64 (macOS) nothing.
//
// Test knob (tests only, never a toa.ini setting: toa reads it before main(), before toa.ini): the environment variable
// PS2X_CPU_CHECK_TEST=no-avx | no-sse41 makes the check report that feature missing on any processor (stderr only, no box);
// no-avx-box: no-avx with the Windows box shown.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>

#if (defined(__x86_64__) || defined(_M_X64)) && !defined(_M_ARM64EC)
#define TOA_CPU_CHECK_X86 1
#if defined(_MSC_VER)
#include <intrin.h>
#else
#include <cpuid.h>
#endif
#endif

namespace toa::cpu
{
    enum Missing : unsigned
    {
        kNone = 0u,
        kSse41 = 1u,
        kAvx = 2u, // AVX itself, or Windows does not save its registers
    };

#if defined(TOA_CPU_CHECK_NEED_AVX) // the unit test: Windows' rule on any host
    constexpr bool kNeedAvx = TOA_CPU_CHECK_NEED_AVX != 0;
#elif defined(_WIN32)
    constexpr bool kNeedAvx = true; // ReleaseMode.cmake: /arch:AVX
#else
    constexpr bool kNeedAvx = false; // -msse4.1 only
#endif

    // The decision on CPUID values: leaf 1 ECX, whether XGETBV could be read, XCR0 (the OS-saved register state).
    inline unsigned missing(uint32_t leaf1Ecx, bool haveXcr0, uint64_t xcr0, bool needAvx)
    {
        unsigned out = kNone;
        if (!(leaf1Ecx & (1u << 19)))
            out |= kSse41;
        if (needAvx)
        {
            const bool avx = (leaf1Ecx & (1u << 28)) != 0u;
            const bool osxsave = (leaf1Ecx & (1u << 27)) != 0u;
            if (!avx || !osxsave || !haveXcr0 || (xcr0 & 6u) != 6u) // XCR0 bit 1 SSE, bit 2 AVX (YMM) state
                out |= kAvx;
        }
        return out;
    }

    // The test knob: PS2X_CPU_CHECK_TEST=no-avx | no-sse41 | no-avx-box (see the head of this file). -1: not set or
    // another value. no-avx-box is no-avx with the player's box shown on Windows (a test of the box on a desktop).
    inline int testOverride()
    {
        const char *value = std::getenv("PS2X_CPU_CHECK_TEST");
        if (!value)
            return -1;
        if (std::strcmp(value, "no-avx") == 0 || std::strcmp(value, "no-avx-box") == 0)
            return static_cast<int>(kAvx);
        if (std::strcmp(value, "no-sse41") == 0)
            return static_cast<int>(kSse41);
        return -1;
    }

    // This processor: what is missing (kNone on a processor that has everything, and on arm64).
    inline unsigned check()
    {
        const int forced = testOverride();
        if (forced >= 0)
            return static_cast<unsigned>(forced);
#if defined(TOA_CPU_CHECK_X86)
#if defined(_MSC_VER)
        int regs[4] = {0, 0, 0, 0};
        __cpuid(regs, 1);
        const uint32_t ecx = static_cast<uint32_t>(regs[2]);
#else
        uint32_t eax = 0u, ebx = 0u, ecx = 0u, edx = 0u;
        if (!__get_cpuid(1u, &eax, &ebx, &ecx, &edx))
            return kSse41 | (kNeedAvx ? kAvx : kNone);
#endif
        // XGETBV only where the CPU says the OS enabled it (OSXSAVE): else it is itself an illegal instruction.
        const bool haveXcr0 = (ecx & (1u << 27)) != 0u;
        uint64_t xcr0 = 0u;
        if (haveXcr0)
        {
#if defined(_MSC_VER)
            xcr0 = _xgetbv(0);
#else
            uint32_t lo = 0u, hi = 0u;
            __asm__ volatile("xgetbv" : "=a"(lo), "=d"(hi) : "c"(0u)); // no -mxsave needed
            xcr0 = (static_cast<uint64_t>(hi) << 32) | lo;
#endif
        }
        return missing(ecx, haveXcr0, xcr0, kNeedAvx);
#else
        return kNone;
#endif
    }

    // The player's text for what is missing (empty when nothing is), into a fixed buffer, with no C library call: toa
    // writes it before its own start, and a C library function could come from another object built for AVX.
    inline void messageTo(unsigned what, char *out, std::size_t size)
    {
        if (!size)
            return;
        std::size_t n = 0;
        const auto put = [&](const char *text)
        {
            for (; *text && n + 1 < size; ++text)
                out[n++] = *text;
        };
        if (what != kNone)
        {
            put("Tales of the Abyss cannot run on this computer: its processor (CPU) does not support ");
            put((what & kAvx) && (what & kSse41) ? "AVX and SSE4.1, instruction sets" : (what & kAvx) ? "AVX, an instruction set"
                                                                                                    : "SSE4.1, an instruction set");
            put(" the game needs. It needs an Intel or AMD processor with ");
            put(kNeedAvx || (what & kAvx) ? "AVX (most Intel Core and AMD processors from 2011 on)."
                                          : "SSE4.1 (most Intel processors from 2008 on and AMD processors from 2011 on).");
        }
        out[n] = '\0';
    }

    inline std::string message(unsigned what)
    {
        char text[400];
        messageTo(what, text, sizeof(text));
        return text;
    }

    // toa's exit code when the check stops it (the launcher maps it to message(check())). Its own number: 1 and 2 are
    // toa's errors, 3 the PCSX2 GS fatal path (gs_pcsx2_backend.cpp).
    constexpr int kExitCode = 76;
} // namespace toa::cpu
