// The processor check of toa (cpu_check.h), run before anything else of the program: on Windows from the C runtime's
// initializer table at .CRT$XCB, which runs before every C++ static initializer (.CRT$XCU), including the runtime's,
// which is compiled with /arch:AVX; elsewhere as the first constructor (priority 101). A processor without a needed
// feature gets one clear message (a message box on Windows, stderr) and exit code toa::cpu::kExitCode instead of an
// illegal-instruction crash. Compiled without SSE3 and up (CMakeLists.txt), so the check itself runs on any x86-64.
// Not covered: libraries the program links directly (SDL3) start before it; they need SSE4.1 at most (the global
// -msse4.1), and a crash there still gets the launcher's text (0xC000001D / SIGILL with a failing check).
#include "cpu_check.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace
{
    // Not called off Windows and x86-64 (no initializer entry there, e.g. arm64 macOS).
    [[maybe_unused]] void cpuCheck()
    {
        const unsigned what = toa::cpu::check();
        if (what == toa::cpu::kNone)
            return;
        char text[400];
        toa::cpu::messageTo(what, text, sizeof(text));
        std::fputs("[cpu] ", stderr); // plain exported C library calls (no inline printf wrapper, see cpu_check.h)
        std::fputs(text, stderr);
        std::fputs("\n", stderr);
        std::fflush(stderr);
#if defined(_WIN32)
        // No box for a run without a desktop (a test harness sets PS2X_CPU_CHECK_TEST and reads stderr), except
        // PS2X_CPU_CHECK_TEST=no-avx-box (the box itself under test).
        const char *test = std::getenv("PS2X_CPU_CHECK_TEST");
        if (!test || std::strcmp(test, "no-avx-box") == 0)
            MessageBoxA(nullptr, text, "Tales of the Abyss Karma Edition", MB_OK | MB_ICONERROR | MB_SETFOREGROUND);
#endif
        std::_Exit(toa::cpu::kExitCode);
    }
} // namespace

#if defined(_WIN32)
using CpuCheckInit = void(__cdecl *)();
#pragma section(".CRT$XCB", read)
// An entry in the initializer table that nothing names: extern (a namespace-scope const is internal otherwise, and
// dropped) and /include keep it in the link.
extern "C" __declspec(allocate(".CRT$XCB")) const CpuCheckInit toaCpuCheckInit;
extern "C" __declspec(allocate(".CRT$XCB")) const CpuCheckInit toaCpuCheckInit = cpuCheck;
#pragma comment(linker, "/include:toaCpuCheckInit")
#elif defined(__x86_64__)
__attribute__((constructor(101))) static void toaCpuCheckInit()
{
    cpuCheck();
}
#endif
