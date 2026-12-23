#include "save_commit.h"

#include "region/region.h"

#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"
#include "runtime/ee_scheduler.h"
#include "runtime/ps2_save_state.h"
#include "ps2x/iop/toasave.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

// The card manager (object 0x615300): +0x180 card open, +0x20C the job, polled once a frame by sub_002E0860. A save
// is job 0x18 (the slot's files), then 0x19 (the system data); it ends as 0x1A (saved) or 0x1B / 0x1C (failed), and the
// Save screen reads that byte in its own update, after the poll. So:
//   before the poll: the job is 0x18 / 0x19 -> hold the card's commits; the save's first command is not out yet
//   after the poll:  the job is another one, or the card was closed -> write everything now, in the same call. When that
//                    fails, 0x1A becomes 0x1B (save failed); the changes stay in memory and every later card command
//                    and the exit try again, as before.
// A save that hangs: after 30 s of game time the hold ends and the files are written as they are, as before (an autosave
// is given up instead: the hold stays until its job ends, and that end writes nothing of it; autosave_card.cpp). TOA_AUTOSAVE_TEST_GIVE_UP=<frames> sets that time, for tests only.
// A save state loaded during a save: the runtime drops the half save (ps2_save_state.cpp), the files stay as they were.
namespace ps2x::iop::detail // runtime iop_memcard.cpp
{
    bool holdCardSave();
    bool cardSaveHeld();
    bool finishCardSave(bool jobEndedWell);
    void cardSlotIsSaved(uint32_t slot); // the game has saved this slot: its file follows the card again
}

namespace toa::save_commit
{
namespace
{
    constexpr uint32_t kCardPoll = TOA_A(0x2E0860u);
    constexpr uint32_t kJob = TOA_A(0x61550Cu);
    constexpr uint32_t kCardOpen = kJob - 0x20Cu + 0x180u, kSlot = kJob - 0x20Cu + 0x238u;
    constexpr uint8_t kSaveSlot = 0x18u, kSaveSystem = 0x19u, kSaved = 0x1Au, kSaveFailed = 0x1Bu;
    uint64_t giveUpTicks()
    {
        static const uint64_t ticks = [] {
            const char *v = std::getenv("TOA_AUTOSAVE_TEST_GIVE_UP");
            const unsigned long long n = v ? std::strtoull(v, nullptr, 10) : 0ull;
            return n > 0ull ? uint64_t(n) : uint64_t{30u * 60u};
        }();
        return ticks;
    }

    PS2Runtime::RecompiledFunction g_poll = nullptr;
    uint64_t g_heldSince = 0u;
    bool g_bound = false;
    bool (*g_handOver)(bool ended) = nullptr;
    bool g_gaveUp = false; // this save hangs: no new hold until its job ends (also: no hold possible)
    bool g_abandoned = false; // the background save gave this job up: its end writes nothing of it

    bool saveRuns(const uint8_t *rdram)
    {
        const uint8_t job = rdram[kJob & 0x1FFFFFFFu];
        uint32_t open = 0u;
        std::memcpy(&open, rdram + (kCardOpen & 0x1FFFFFFFu), sizeof(open));
        return open != 0u && (job == kSaveSlot || job == kSaveSystem);
    }

    void cardPoll(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        // A save state loaded meanwhile: its save (if one runs) is another job; the runtime has dropped the hold.
        static uint32_t loads = 0u;
        if (const uint32_t now = ps2x::savestate::loadCount(); now != loads)
        {
            loads = now;
            g_gaveUp = g_abandoned = false;
        }
        if (!saveRuns(rdram))
            g_gaveUp = g_abandoned = false;
        else if (!g_gaveUp && !ps2x::iop::detail::cardSaveHeld())
        {
            g_heldSince = runtime->eeScheduler().currentVSyncTick();
            g_gaveUp = !ps2x::iop::detail::holdCardSave(); // the disk refused earlier changes: command by command, as before
        }
        const bool ran = saveRuns(rdram);
        g_poll(rdram, ctx, runtime);
        if (ran && rdram[kJob & 0x1FFFFFFFu] == kSaved && !g_abandoned)
        {
            uint32_t slot = 0u;
            std::memcpy(&slot, rdram + (kSlot & 0x1FFFFFFFu), sizeof(slot));
            ps2x::iop::detail::cardSlotIsSaved(slot);
        }
        if (!ps2x::iop::detail::cardSaveHeld())
            return;
        if (saveRuns(rdram))
        {
            const uint64_t now = runtime->eeScheduler().currentVSyncTick();
            if (now < g_heldSince) // a save state moved the clock back
                g_heldSince = now;
            if (g_abandoned || now - g_heldSince < giveUpTicks())
                return; // given up in the background: the hold stays until the job ends, which drops all it wrote
            g_gaveUp = true; // no new hold until this job has ended
            if (g_handOver && g_handOver(false)) // the background save gave the job up: nothing is written
            {
                g_abandoned = true;
                return;
            }
            std::fprintf(stderr, "[save-commit] the save has not ended after 30 s: its files are written as they are\n");
        }
        if (!g_gaveUp && g_handOver && g_handOver(true))
            return;
        uint8_t &job = rdram[kJob & 0x1FFFFFFFu];
        if (ps2x::iop::detail::finishCardSave(job == kSaved))
            return;
        if (job == kSaved)
            job = kSaveFailed;
    }
}

bool active() { return g_bound; }
void setBackground(bool (*handOver)(bool ended)) { g_handOver = handOver; }

void install(PS2Runtime &runtime)
{
    const char *knob = std::getenv("TOA_SAVE_ONE_STEP");
    if (knob && std::strcmp(knob, "0") == 0)
    {
        std::fprintf(stderr, "[save-commit] off (TOA_SAVE_ONE_STEP=0)\n");
        return;
    }
    if (!ps2x::toasave::enabled())
    {
        std::fprintf(stderr, "[save-commit] off: SaveFormat=card keeps all saves in one memory card file\n");
        return;
    }
    g_poll = runtime.lookupFunction(kCardPoll);
    if (!g_poll || !runtime.replaceFunction(kCardPoll, &cardPoll))
    {
        std::fprintf(stderr, "[save-commit] could not bind the card poll: saves are written command by command\n");
        return;
    }
    g_bound = true;
    std::fprintf(stderr, "[save-commit] on: a save's files are written once, complete, when the game has finished it\n");
}
}
