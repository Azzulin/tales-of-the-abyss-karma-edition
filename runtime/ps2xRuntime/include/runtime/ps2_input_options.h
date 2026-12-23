#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace ps2_host_input
{
    constexpr uint32_t kInvertRightX = 1u;
    constexpr uint32_t kInvertRightY = 2u;

    struct MouseCameraInput
    {
        float x = 0.0f;
        float y = 0.0f;
        bool active = false;
    };

    void setRightStickInvertDefault(uint32_t axes);
    void setMouseCameraEnabled(bool enabled);
    void setMouseStickEnabled(bool enabled);
    [[nodiscard]] MouseCameraInput consumeMouseCameraInput();

    // Controller pad (0-based) settings when controls.ini has no [Pad<pad+1>] section: PCSX2's [PadN] keys in file
    // order, a key repeated once per binding. urban.exe writes controls.ini with them.
    [[nodiscard]] std::vector<std::pair<std::string, std::string>> defaultPadSettings(uint32_t pad);

    // A game module's own presses on player 1's pad (the game's SkipIntro): called on every poll of that pad, from
    // the IOP's thread, with the field counter; returns PadButton bits to add (0: none). Not called while the in-game
    // menu has the input.
    using ButtonSource = uint16_t (*)(uint64_t fieldTick);
    void setButtonSource(ButtonSource source);

    // Player 1's buttons as the game will get them (cutscene-skip-1214): called on every poll of that pad, from the IOP's
    // thread, after every other source, with the PadButton bits the player presses now (keyboard, pads, the pad script,
    // the ButtonSource); returns the bits the game gets. Called while the in-game menu has the input too (with what the
    // game gets then), so a filter sees every poll. nullptr = none.
    using ButtonFilter = uint16_t (*)(uint16_t buttons);
    void setButtonFilter(ButtonFilter filter);
}
