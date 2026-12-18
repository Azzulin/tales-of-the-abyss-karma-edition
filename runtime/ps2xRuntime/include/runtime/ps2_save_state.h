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

    // The running executable's digest (40 lower-case hex, es-core-1214), written into every saved state as an
    // optional footer after its END section ("ELFC" + the digest + "2XFT"): older builds stop at END and ignore it,
    // and a state without it loads here as before. Empty: no footer.
    void setElfDigest(std::string sha1Hex);

    void setQuickSlotPath(std::filesystem::path path);
    [[nodiscard]] std::filesystem::path quickSlotPath();
    void requestSave(std::filesystem::path path);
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
