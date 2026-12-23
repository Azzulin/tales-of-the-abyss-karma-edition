#pragma once
#include <filesystem>

class PS2Runtime;

// Lines of talk that go on by themselves, and scenes that run faster (docs/fork/dialogue.md).
//  - SELECT in a scene or a talk turns automatic lines on or off; toa.ini remembers it ([Game] DialogueAuto). A line stays until its voice
//    has ended, one without a voice for as long as it takes to read. The game has a rule for this that nothing of its own turns on: with a
//    number other than 0 at 0x5D7C10 a finished page is turned, or the window closed, after that many fields. The port writes the number.
//  - R2 held in a scene or a talk: the game runs at three times its speed (ps2x::ff), without sound, and its lines do not wait.
// Answers are never chosen for the player. Skits and movies keep the game's way. [Game] Dialogue = 0 (TOA_DIALOGUE=0) leaves it out. USA release only.
namespace toa::dialogue_flow
{
void install(PS2Runtime &runtime); // after everything that hooks the game's frame (0x11A270) and after cutscene_skip

enum class Show : unsigned char { None, Auto, Fast };
struct View
{
    Show show = Show::None; // what holds in the scene now
    bool on = false;        // automatic lines
    unsigned toggles = 0u;  // how often the player switched them in this run
};
View view() noexcept; // any thread

void installUi(const std::filesystem::path &ini); // the mark in the picture's corner; writes the player's choice to toa.ini. Main thread
} // namespace toa::dialogue_flow
