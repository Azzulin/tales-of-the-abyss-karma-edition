#include "dialogue_flow.h"

#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

#include "../launcher/config.h"
#include "cutscene_skip.h"
#include "feature_switch.h"
#include "host_ui.h"
#include "ui_kit.h"

// The mark of automatic lines and of a scene that runs faster, in the picture's upper right corner. Main thread.
namespace toa::dialogue_flow
{
namespace
{
using namespace ui_kit;
using Clock = std::chrono::steady_clock;

std::filesystem::path g_ini;
unsigned g_seen = 0u;       // switches told and written so far
Clock::time_point g_told{}; // the last one
Show g_last = Show::None;   // what the mark says while it fades
float g_shown = 0.0f;

bool telling() { return g_told != Clock::time_point{} && Clock::now() - g_told < std::chrono::milliseconds(2500); }

void remember(bool on)
{
    std::string error;
    if (!toa::config::save(g_ini, {{"Game", "DialogueAuto", on ? "1" : "0"}}, error))
        std::fprintf(stderr, "[dialogue] toa.ini not saved: %s\n", error.c_str());
}

bool shows()
{
    const View v = view();
    if (v.toggles != g_seen)
    {
        g_seen = v.toggles;
        g_told = Clock::now();
        remember(v.on);
    }
    return v.show != Show::None || g_shown > 0.0f || telling();
}

void arrow(ImDrawList &list, float x, float y, float r, ImU32 colour)
{
    list.AddTriangleFilled(ImVec2(x, y - r), ImVec2(x + r * 1.5f, y), ImVec2(x, y + r), colour);
}

void draw(ImDrawList &list, float width, float height)
{
    const View v = view();
    const bool told = telling(), up = (v.show != Show::None || told) && cutscene_skip::ui().show == cutscene_skip::Show::None;
    const float by = std::min(0.1f, ImGui::GetIO().DeltaTime) / 0.15f;
    if (up)
        g_last = v.show == Show::Fast ? Show::Fast : Show::Auto;
    g_shown = std::clamp(g_shown + (up ? by : -by), 0.0f, 1.0f);
    if (g_shown <= 0.0f)
        return;
    const Picture p = picture(width, height);
    const float u = p.h / 1080.0f, size = 24.0f * u;
    const bool fast = g_last == Show::Fast;
    const std::string say = fast ? "x3" : told ? (v.on ? "Automatic lines: on" : "Automatic lines: off") : "Auto";
    const float a = g_shown * (told || fast ? 1.0f : 0.8f), marks = fast ? 34.0f * u : 20.0f * u;
    const float w = sizeOf(say, size).x + marks + 40.0f * u, h = 42.0f * u, x = p.x + p.w - w - 34.0f * u, y = p.y + 34.0f * u;
    list.AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + h), fade(IM_COL32(28, 18, 10, 190), a), h * 0.5f);
    list.AddRect(ImVec2(x, y), ImVec2(x + w, y + h), fade(kGoldDark, a), h * 0.5f, 0, 2.0f * u);
    const ImU32 gold = fade(v.on || fast ? kGold : kPaperDark, a);
    arrow(list, x + 18.0f * u, y + h * 0.5f, 8.0f * u, gold);
    if (fast)
        arrow(list, x + 32.0f * u, y + h * 0.5f, 8.0f * u, gold);
    text(list, size, ImVec2(x + 18.0f * u + marks, y + (h - size) * 0.5f), fade(kCream, a), say, false);
}
} // namespace

void installUi(const std::filesystem::path &ini)
{
    if (!switchedOn("TOA_DIALOGUE"))
        return;
    g_ini = ini;
    host_ui::addLayer({&shows, &draw});
}
} // namespace toa::dialogue_flow
