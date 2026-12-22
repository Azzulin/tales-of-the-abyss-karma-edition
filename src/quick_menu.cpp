#include "quick_menu.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "achievements.h"
#include "feature_switch.h"
#include "guide.h"
#include "host_ui.h"
#include "overlay/port_overlay.h"
#include "runtime/ps2_hold.h"
#include "runtime/ps2_save_state.h"
#include "ui_kit.h"

namespace toa::quick_menu
{
namespace
{
using namespace ui_kit;
namespace hb = ps2x::hold;
namespace ra = toa::achievements;
using Clock = std::chrono::steady_clock;

enum class Row : uint8_t { Achievements, Journal, Music, Save, Load, Settings };
bool g_on = false, g_inside = false; // the menu is part of this run; another screen behind it is up
hb::PanelTick g_inner = nullptr;
struct Menu
{
    bool open = false, list = false; // list: the pad moves in the achievements
    size_t row = 0u, entry = 0u;
    bool sure = false; // the row was chosen once: save and load ask again
    std::vector<Row> rows;
} g_menu;
std::shared_ptr<const ra::View> g_view;
Clock::time_point g_viewed{}, g_comboSince{}, g_repeat{};
bool g_comboUsed = false, g_story = false, g_state = false;
float g_shown = 0.0f, g_offset = 0.0f;

bool step(const hb::PanelInput &in, uint32_t bit) // pressed, or held long enough to repeat
{
    const Clock::time_point now = Clock::now();
    if (in.pressed & bit)
    {
        g_repeat = now + std::chrono::milliseconds(380);
        return true;
    }
    if ((in.down & bit) && now >= g_repeat)
    {
        g_repeat = now + std::chrono::milliseconds(70);
        return true;
    }
    return false;
}

void open()
{
    g_menu = {};
    g_menu.open = true;
    g_menu.rows = {Row::Achievements};
    if (switchedOn("TOA_JOURNAL"))
    {
        g_menu.rows.push_back(Row::Journal);
        if (switchedOn("TOA_MUSIC"))
            g_menu.rows.push_back(Row::Music);
    }
    g_menu.rows.insert(g_menu.rows.end(), {Row::Save, Row::Load, Row::Settings});
    g_story = guide::view().story != nullptr;
    std::error_code error;
    g_state = std::filesystem::exists(ps2x::savestate::quickSlotPath(), error);
    g_view = nullptr;
    g_offset = 0.0f;
    hb::request(true);
    std::fprintf(stderr, "[menu] opened\n");
}

hb::PanelResult closed()
{
    g_menu.open = false;
    hb::request(false);
    std::fprintf(stderr, "[menu] closed\n");
    return {};
}

// The screen behind takes over in the same frame, so the game stands still from one to the other.
hb::PanelResult pass(const hb::PanelInput &in, bool fpsVisible)
{
    g_menu.open = false;
    const hb::PanelResult result = g_inner ? g_inner(in, fpsVisible) : hb::PanelResult{};
    g_inside = result.open;
    if (!result.open)
        hb::request(false);
    return result;
}

bool usable(Row row) { return row == Row::Journal || row == Row::Music ? g_story : row != Row::Load || g_state; }

hb::PanelResult tick(const hb::PanelInput &in, bool fpsVisible)
{
    if (hb::held())
        ra::idle();
    if (!g_on || g_inside)
    {
        const hb::PanelResult result = g_inner ? g_inner(in, fpsVisible) : hb::PanelResult{};
        g_inside = result.open;
        return result;
    }
    if (!g_menu.open)
    {
        constexpr uint32_t both = hb::kSelect | hb::kStart;
        const Clock::time_point now = Clock::now();
        if (!(in.down & both))
            g_comboUsed = false;
        if ((in.down & both) != both || (in.down & ~both) != 0u)
            g_comboSince = {};
        else if (g_comboSince == Clock::time_point{})
            g_comboSince = now;
        const bool combo = g_comboSince != Clock::time_point{} && !g_comboUsed && now - g_comboSince >= std::chrono::seconds(1);
        if (!(in.pressed & hb::kKey) && !combo)
        {
            hb::PanelInput rest = in; // the settings panel's own way in is this menu now
            rest.down &= ~(hb::kKey | hb::kStart), rest.pressed &= ~(hb::kKey | hb::kStart);
            const hb::PanelResult result = g_inner ? g_inner(rest, fpsVisible) : hb::PanelResult{};
            g_inside = result.open;
            return result;
        }
        g_comboUsed = combo, g_comboSince = {};
        open();
    }
    else if (g_menu.list)
    {
        const size_t count = g_view ? g_view->entries.size() : 0u;
        if (in.pressed & (hb::kKey | hb::kStart))
            return closed();
        if ((in.pressed & (hb::kBack | hb::kLeft)) || count == 0u)
            g_menu.list = false;
        else if (step(in, hb::kDown))
            g_menu.entry = (g_menu.entry + 1u) % count;
        else if (step(in, hb::kUp))
            g_menu.entry = (g_menu.entry + count - 1u) % count;
    }
    else
    {
        if (in.pressed & (hb::kBack | hb::kKey | hb::kStart))
            return closed();
        const size_t rows = g_menu.rows.size();
        if (step(in, hb::kDown))
            g_menu.row = (g_menu.row + 1u) % rows, g_menu.sure = false;
        if (step(in, hb::kUp))
            g_menu.row = (g_menu.row + rows - 1u) % rows, g_menu.sure = false;
        const Row row = g_menu.rows[g_menu.row];
        if ((in.pressed & (hb::kAccept | hb::kRight)) && row == Row::Achievements)
            g_menu.list = g_view && !g_view->entries.empty();
        else if ((in.pressed & hb::kAccept) && usable(row))
        {
            const hb::PanelInput none{};
            switch (row)
            {
            case Row::Journal:
            case Row::Music: guide::openJournal(row == Row::Music); return pass(none, fpsVisible);
            case Row::Settings:
            {
                hb::PanelInput key{};
                key.down = key.pressed = hb::kKey;
                return pass(key, fpsVisible);
            }
            default:
                if (!g_menu.sure && (row == Row::Load || g_state))
                {
                    g_menu.sure = true;
                    break;
                }
                row == Row::Save ? ps2x::savestate::requestQuickSave() : ps2x::savestate::requestQuickLoad();
                return closed();
            }
        }
    }
    const Clock::time_point now = Clock::now();
    if (!g_view || now - g_viewed > std::chrono::milliseconds(500))
    {
        g_view = ra::view(), g_viewed = now;
        g_menu.entry = std::min(g_menu.entry, g_view->entries.empty() ? size_t(0) : g_view->entries.size() - 1u);
    }
    if (hb::held()) // no field comes while the game stands: the last picture again, with the menu as it is now
        if (static Clock::time_point next{}; now >= next)
            overlay::showHeldPicture(), next = now + std::chrono::milliseconds(16);
    hb::PanelResult result;
    result.open = true;
    return result;
}

const char *nameOf(Row row)
{
    switch (row)
    {
    case Row::Achievements: return "Achievements";
    case Row::Journal: return "Journal";
    case Row::Music: return "Music";
    case Row::Save: return "Save state";
    case Row::Load: return "Load state";
    default: return "Settings";
    }
}

std::string about(Row row)
{
    const bool sure = g_menu.sure;
    switch (row)
    {
    case Row::Journal: return g_story ? "Where the story goes on, the side quests and the story so far." : "The journal opens once a story runs.";
    case Row::Music: return g_story ? "Your own music for exploring, the world map and battles." : "The music page opens once a story runs.";
    case Row::Save:
        return sure ? "This replaces the state that is kept. Press again to save." : "Keeps this very moment, in the one quick state (F5). The game's own saves are not touched.";
    case Row::Load:
        return !g_state ? "No state is kept yet." : sure ? "What was played since is lost. Press again to load." : "Goes back to the moment kept last (F9).";
    default: return "Picture, frame rate and what Karma Edition adds.";
    }
}

std::string statusText(const ra::View &v)
{
    switch (v.status)
    {
    case ra::Status::SignedOut: return "Sign in to RetroAchievements in the launcher, under Settings. An account is free, at retroachievements.org.";
    case ra::Status::Waiting: return v.message.empty() ? "Waiting for RetroAchievements..." : v.message;
    case ra::Status::Aside: return "Resting while you play a side story. Achievements go on after it.";
    case ra::Status::On: return "";
    default: return v.message;
    }
}

void drawAchievements(ImDrawList &list, float x, float y, float w, float bottom, float u, float a)
{
    if (!g_view)
        return;
    const ra::View &v = *g_view;
    if (v.count != 0u)
    {
        const std::string head = std::to_string(v.unlocked) + " of " + std::to_string(v.count) + " unlocked", points = std::to_string(v.points) + " of " + std::to_string(v.allPoints) + " points";
        text(list, 30.0f * u, ImVec2(x, y), fade(kGreen, a), head, false);
        text(list, 24.0f * u, ImVec2(x + w - sizeOf(points, 24.0f * u).x, y + 5.0f * u), fade(kGoldDark, a), points, false);
        y += 40.0f * u;
        list.AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + 8.0f * u), fade(kPaperDark, a), 4.0f * u);
        list.AddRectFilled(ImVec2(x, y), ImVec2(x + w * static_cast<float>(v.unlocked) / static_cast<float>(v.count), y + 8.0f * u), fade(kGreen, a), 4.0f * u);
        y += 20.0f * u;
    }
    if (const std::string status = statusText(v); !status.empty())
    {
        text(list, 25.0f * u, ImVec2(x, y), fade(kInk, a), status, false, w);
        y += sizeOf(status, 25.0f * u, w).y + 14.0f * u;
    }
    if (v.entries.empty())
        return;
    const float rowH = 74.0f * u, whole = rowH * static_cast<float>(v.entries.size()), room = bottom - y;
    const float target = g_menu.list ? std::clamp((static_cast<float>(g_menu.entry) + 0.5f) * rowH - room * 0.5f, 0.0f, std::max(0.0f, whole - room)) : 0.0f;
    g_offset += (target - g_offset) * std::min(1.0f, ImGui::GetIO().DeltaTime * 16.0f);
    list.PushClipRect(ImVec2(x - 8.0f * u, y), ImVec2(x + w + 4.0f * u, bottom), true);
    for (size_t i = static_cast<size_t>(std::max(0.0f, g_offset / rowH)); i < v.entries.size(); ++i)
    {
        const float ry = y + static_cast<float>(i) * rowH - g_offset;
        if (ry > bottom)
            break;
        const ra::Entry &e = v.entries[i];
        const bool on = g_menu.list && i == g_menu.entry;
        if (on)
            list.AddRectFilled(ImVec2(x - 6.0f * u, ry), ImVec2(x + w, ry + rowH - 4.0f * u), fade(kFrame, a), 6.0f * u);
        const ImVec2 c(x + 18.0f * u, ry + 24.0f * u);
        if (e.unlocked)
            diamond(list, c, 9.0f * u, a);
        else
            list.AddNgon(c, 10.0f * u, fade(on ? kCream : kInkSoft, a), 4, 2.0f * u);
        const std::string right = (e.progress.empty() || e.unlocked ? "" : e.progress + "    ") + std::to_string(e.points);
        const float rw = sizeOf(right, 23.0f * u).x, tx = x + 44.0f * u;
        text(list, 26.0f * u, ImVec2(tx, ry + 6.0f * u), fade(on ? kCream : kInk, a), shortened(e.title, 26.0f * u, w - 74.0f * u - rw), false);
        text(list, 23.0f * u, ImVec2(x + w - 12.0f * u - rw, ry + 8.0f * u), fade(on ? kGold : kGoldDark, a), right, false);
        const std::string what = (e.missable && !e.unlocked ? "Can be missed. " : "") + e.description;
        text(list, 21.0f * u, ImVec2(tx, ry + 37.0f * u), fade(on ? kPaperDark : kInkSoft, a), shortened(what, 21.0f * u, w - 56.0f * u), false);
    }
    list.PopClipRect();
    if (whole > room)
        list.AddRectFilled(ImVec2(x + w + 8.0f * u, y + room * g_offset / whole), ImVec2(x + w + 12.0f * u, y + room * std::min(1.0f, (g_offset + room) / whole)), fade(kPaperDark, a), 2.0f * u);
}

bool shows() { return g_menu.open || g_shown > 0.0f; }
void draw(ImDrawList &list, float width, float height)
{
    const Picture p = picture(width, height);
    const float by = std::min(0.1f, ImGui::GetIO().DeltaTime) / 0.15f;
    g_shown = std::clamp(g_shown + (g_menu.open ? by : -by), 0.0f, 1.0f);
    if (g_shown <= 0.0f || g_menu.rows.empty())
        return;
    const float a = g_shown * g_shown * (3.0f - 2.0f * g_shown), u = p.h / 1080.0f;
    list.AddRectFilled(ImVec2(p.x, p.y), ImVec2(p.x + p.w, p.y + p.h), fade(IM_COL32(12, 8, 16, 150), a));
    const float w = std::min(p.w * 0.9f, 1400.0f * u), h = 780.0f * u, x = p.x + (p.w - w) * 0.5f, y = p.y + (p.h - h) * 0.5f + (1.0f - a) * 24.0f * u;
    const ImVec2 lo(x, y), hi(x + w, y + h);
    list.AddRectFilled(ImVec2(lo.x + 10.0f * u, lo.y + 12.0f * u), ImVec2(hi.x + 10.0f * u, hi.y + 12.0f * u), fade(IM_COL32(0, 0, 0, 110), a), 10.0f * u);
    list.AddRectFilled(lo, hi, fade(kFrame, a), 10.0f * u);
    list.AddRectFilled(ImVec2(lo.x + 5.0f * u, lo.y + 5.0f * u), ImVec2(hi.x - 5.0f * u, hi.y - 5.0f * u), fade(kPaper, a), 7.0f * u);
    list.AddRect(ImVec2(lo.x + 13.0f * u, lo.y + 13.0f * u), ImVec2(hi.x - 13.0f * u, hi.y - 13.0f * u), fade(kPaperDark, a), 5.0f * u, 0, 2.0f * u);
    const float top = y + 44.0f * u, bottom = hi.y - 78.0f * u, split = x + w * 0.3f, rowH = 62.0f * u;
    for (size_t i = 0; i < g_menu.rows.size(); ++i)
    {
        const Row row = g_menu.rows[i];
        const float ry = top + static_cast<float>(i) * rowH;
        const bool on = i == g_menu.row;
        if (on)
            list.AddRectFilled(ImVec2(x + 30.0f * u, ry), ImVec2(split - 14.0f * u, ry + rowH - 8.0f * u), fade(g_menu.list ? kInkSoft : kFrame, a), 6.0f * u);
        text(list, 31.0f * u, ImVec2(x + 50.0f * u, ry + 11.0f * u), fade(on ? kCream : kInk, a * (usable(row) ? 1.0f : 0.45f)), nameOf(row), false);
    }
    list.AddLine(ImVec2(split + 4.0f * u, top), ImVec2(split + 4.0f * u, bottom), fade(kPaperDark, a), 2.0f * u);
    const float tx = split + 34.0f * u, tw = hi.x - 48.0f * u - tx;
    const Row row = g_menu.rows[g_menu.row];
    if (row == Row::Achievements)
        drawAchievements(list, tx, top, tw, bottom, u, a);
    else
    {
        text(list, 36.0f * u, ImVec2(tx, top), fade(kGreen, a), nameOf(row), false);
        text(list, 27.0f * u, ImVec2(tx, top + 56.0f * u), fade(g_menu.sure ? kRed : kInk, a), about(row), false, tw);
    }
    const std::string foot = g_menu.list ? "Up, down: look through      Circle / Esc: back" : "Cross / Enter: choose      Circle / Esc: back to the game";
    text(list, 22.0f * u, ImVec2(x + (w - sizeOf(foot, 22.0f * u).x) * 0.5f, hi.y - 54.0f * u), fade(kInkSoft, a), foot, false);
}

// ---- The notes: one at a time, in the upper right corner, away from the guide's lines and what the game writes below.
ra::Note g_note;
double g_noteSince = -100.0;
double seconds() { return std::chrono::duration<double>(Clock::now().time_since_epoch()).count(); }
double lasts() { return g_note.unlock ? 7.0 : 5.0; }
bool noteShows() { return seconds() - g_noteSince < lasts() || (ra::takeNote(g_note) && (g_noteSince = seconds(), true)); }
void drawNote(ImDrawList &list, float width, float height)
{
    const Picture p = picture(width, height);
    const float t = static_cast<float>(seconds() - g_noteSince), end = static_cast<float>(lasts());
    if (t < 0.0f || t > end)
        return;
    const float a = std::min({1.0f, t / 0.35f, (end - t) / 0.6f}), u = p.h / 1080.0f, most = 560.0f * u;
    const std::string head = g_note.unlock ? "Achievement unlocked" + (g_note.points ? "  (" + std::to_string(g_note.points) + ")" : std::string()) : "";
    const std::string title = shortened(g_note.title, 28.0f * u, most);
    const ImVec2 said = sizeOf(g_note.text, 22.0f * u, most);
    const float inner = std::max({sizeOf(head, 20.0f * u).x, sizeOf(title, 28.0f * u).x, said.x}), w = inner + 104.0f * u;
    const float h = (head.empty() ? 0.0f : 26.0f * u) + 34.0f * u + said.y + 32.0f * u;
    const float x = p.x + p.w - w - 34.0f * u + (1.0f - std::min(1.0f, t / 0.35f)) * 40.0f * u, y = p.y + 40.0f * u;
    list.AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + h), fade(IM_COL32(28, 18, 10, 225), a), 8.0f * u);
    list.AddRect(ImVec2(x, y), ImVec2(x + w, y + h), fade(g_note.unlock ? kGold : kGoldDark, a), 8.0f * u, 0, 2.0f * u);
    diamond(list, ImVec2(x + 40.0f * u, y + h * 0.5f), (g_note.unlock ? 15.0f + 2.0f * std::sin(t * 5.0f) : 11.0f) * u, a);
    float ty = y + 14.0f * u;
    if (!head.empty())
        text(list, 20.0f * u, ImVec2(x + 78.0f * u, ty), fade(kGold, a), head, false), ty += 26.0f * u;
    text(list, 28.0f * u, ImVec2(x + 78.0f * u, ty), fade(kCream, a), title, false);
    text(list, 22.0f * u, ImVec2(x + 78.0f * u, ty + 34.0f * u), fade(kPaperDark, a), g_note.text, false, most);
}
} // namespace

void installUi(bool nativeRenderer)
{
    g_on = nativeRenderer && switchedOn("TOA_QUICK_MENU");
    g_inner = hb::panelTick();
    hb::setPanelTick(&tick);
    host_ui::addLayer({&shows, &draw});
    host_ui::addLayer({&noteShows, &drawNote});
}
} // namespace toa::quick_menu
