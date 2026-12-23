#pragma once

#include "ps2x/state_io.h"

#include <cstddef>
#include <cstdint>
#include <atomic>
#include <filesystem>
#include <functional>
#include <string>

namespace ps2x::savestate
{
    using SaveFn = std::function<void(ps2x::state::Writer &)>;
    using LoadFn = std::function<void(ps2x::state::Reader &)>;

    void registerExtension(std::string name, SaveFn save, LoadFn load);

    // A check run before a state is loaded, while nothing of the machine has changed yet (internal hook, one slot; toa:
    // the disc image check, src/state_image.cpp). stateRdram / liveRdram: the state's and the running session's EE RAM,
    // PS2_RETAIL_RAM_SIZE bytes each. stateElfSha1 / liveElfSha1: the executable digest the state was saved with (its ELFC
    // footer) and this session's (setElfDigest); nullptr when absent (a state from an older build, or none set). The
    // check writes a log text (NUL-terminated) into reason when it has one.
    // Allow: load as usual (a reason is logged as a warning). Refuse: the load is not done, the game goes on untouched,
    // the reason is logged and refusedMessage (static text) is shown for 6 s.
    enum class LoadCheck
    {
        Allow,
        Refuse,
    };
    using LoadCheckFn = LoadCheck (*)(const uint8_t *stateRdram, const uint8_t *liveRdram, const char *stateElfSha1,
                                      const char *liveElfSha1, char *reason, size_t reasonSize, const char **refusedMessage);
    void registerLoadCheck(LoadCheckFn check);

    // Asked before a state is written (internal hook, one slot; EE thread, between two runs of guest code). nullptr: save
    // now. A static text: the machine is in the middle of something the file cannot hold; the save waits for the next
    // safe point, as with the runtime's own blockers. Not asked for loads and holds.
    using SaveCheckFn = const char *(*)();
    void registerSaveCheck(SaveCheckFn check);

    // The running executable's digest (40 lower-case hex, es-core-1214), written into every saved state as an
    // optional footer after its END section ("ELFC" + the digest + "2XFT"): older builds stop at END and ignore it,
    // and a state without it loads here as before. Empty: no footer.
    void setElfDigest(std::string sha1Hex);

    void setQuickSlotPath(std::filesystem::path path);
    [[nodiscard]] std::filesystem::path quickSlotPath();
    void requestSave(std::filesystem::path path);
    // How a save is written. The state is built on the EE thread at a safe point (as always) and written
    // by one writer thread (file.tmp, then renamed over the file), so the game goes on while the file is written.
    // quiet: no "State saved" line. done: called on the writer thread once the file is in place (ok) or the write
    // failed (also when a newer request replaced this one before it ran).
    struct SaveOptions
    {
        bool quiet = false;
        std::function<void(bool ok, const std::string &error)> done;
    };
    void requestSave(std::filesystem::path path, SaveOptions options);
    // A state file is being written, or the last write started less than kSaveIconMinSeconds ago (the save icon).
    inline constexpr double kSaveIconMinSeconds = 1.0;
    [[nodiscard]] bool saveIconVisible();
    // One more source of the save icon (toa: the autosave's card write, src/autosave.cpp): while it returns true, and for
    // at least kSaveIconMinSeconds from when it turned true. Any thread may call it; set once at start.
    void setIconSource(bool (*source)());
    // Waits until the state file being written (if any) is in place; for shutdown. Safe from any thread but the writer.
    void flushWrites();
    // One function called on the EE thread once per field, before the field's save / load request is
    // looked at (toa: src/autosave.cpp). It may read guest memory and post requests; it must not write guest memory.
    using FieldHookFn = void (*)(uint64_t field, const uint8_t *rdram);
    void registerFieldHook(FieldHookFn hook);
    // A reason why the present moment cannot go into a state file (nullptr: none), EE thread. The save waits for a later
    // field. For work whose host side a state does not hold (toa: the autosave at an event's start).
    void setSaveBlocker(const char *(*reason)());
    void requestLoad(std::filesystem::path path);
    void requestQuickSave();
    void requestQuickLoad();
    // A 32-bit write into EE RAM (pad FIFO "!poke ADDRESS VALUE", for debugging and warping), done on the EE thread
    // before it next runs guest code.
    void requestPoke(uint32_t address, uint32_t value);
    // The same for one byte (pad FIFO "!poke8 ADDRESS VALUE").
    void requestPoke8(uint32_t address, uint8_t value);
    // All of EE RAM written to a file (pad FIFO "!dump PATH"), on the EE thread before it next runs guest code.
    void requestDump(std::filesystem::path path);
    // Pad FIFO "!shot": the native renderer saves the next field it presents in PS2X_SCREENSHOT_DIR (cleared when saved).
    extern std::atomic<int> g_shotRequested; // fields still to save ("!shots N")
    // Pad FIFO "!cmd TEXT": a line for the game's own hooks (src/), taken in order on the EE thread.
    void pushHostCommand(std::string text);
    [[nodiscard]] bool takeHostCommand(std::string &text);
    // States loaded so far (it changes right after a load, before the game runs again).
    [[nodiscard]] uint32_t loadCount();

    [[nodiscard]] bool overlayMessage(std::string &text, float &alpha);
}
