#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include "feature_switch.h"
#include "guide.h"
#include "host_ui.h"
#include "imgui.h"
#include "music_player.h"
#include "overlay/port_overlay.h"
#include <SDL3/SDL.h>
#include "runtime/ps2_display_options.h"
#include "runtime/ps2_hold.h"

namespace toa::guide
{
extern std::atomic<bool> g_openJournal;
namespace
{
namespace hb = ps2x::hold;
using Clock = std::chrono::steady_clock;
constexpr ImU32 kGold = IM_COL32(255, 208, 84, 255), kGoldDark = IM_COL32(150, 92, 20, 255), kInk = IM_COL32(64, 42, 22, 255), kInkSoft = IM_COL32(112, 82, 50, 255);
constexpr ImU32 kCream = IM_COL32(252, 246, 224, 255), kPaper = IM_COL32(238, 225, 188, 252), kPaperDark = IM_COL32(214, 194, 146, 255),
                kFrame = IM_COL32(98, 64, 28, 255), kShadow = IM_COL32(24, 14, 6, 200), kGreen = IM_COL32(52, 96, 58, 255);
constexpr ImU32 kTeal = IM_COL32(96, 206, 198, 255), kTealDark = IM_COL32(18, 84, 92, 255), kRed = IM_COL32(150, 40, 30, 255);

ImU32 fade(ImU32 c, float a) { return (c & ~IM_COL32_A_MASK) | (static_cast<ImU32>(static_cast<float>(c >> IM_COL32_A_SHIFT) * std::clamp(a, 0.0f, 1.0f)) << IM_COL32_A_SHIFT); }

ImFont *font()
{
    static ImFont *own = [] { // the port's font, next to the program; ImGui's own without it
        std::error_code error;
        const char *base = SDL_GetBasePath();
        const std::filesystem::path path = std::filesystem::path(base ? base : "") / "resources" / "fonts" / "Roboto-Regular.ttf";
        ImFontAtlas *atlas = ImGui::GetIO().Fonts;
        ImFont *made = std::filesystem::exists(path, error) ? atlas->AddFontFromFileTTF(path.string().c_str()) : nullptr;
#if defined(_WIN32)
        if (made) // letters Roboto lacks, in the names of the player's music: Windows' own (Japanese, then the rest)
            for (const char *more : {"C:/Windows/Fonts/YuGothM.ttc", "C:/Windows/Fonts/msgothic.ttc", "C:/Windows/Fonts/segoeui.ttf", "C:/Windows/Fonts/malgun.ttf"})
                if (std::filesystem::exists(more, error))
                {
                    ImFontConfig config;
                    config.MergeMode = true;
                    atlas->AddFontFromFileTTF(more, 0.0f, &config);
                }
#endif
        return made;
    }();
    return own ? own : ImGui::GetFont();
}
ImVec2 sizeOf(const std::string &s, float size, float wrap = 0.0f) { return font()->CalcTextSizeA(size, FLT_MAX, wrap, s.c_str()); }
void text(ImDrawList &list, float size, ImVec2 at, ImU32 colour, const std::string &s, bool shadow, float wrap = 0.0f)
{
    if (shadow)
    {
        const float o = std::max(1.0f, size / 14.0f);
        list.AddText(font(), size, ImVec2(at.x + o, at.y + o), fade(kShadow, static_cast<float>(colour >> IM_COL32_A_SHIFT) / 255.0f), s.c_str(), nullptr, wrap);
    }
    list.AddText(font(), size, at, colour, s.c_str(), nullptr, wrap);
}

// The picture inside the window.
struct Picture
{
    float x, y, w, h;
};
Picture picture(float width, float height)
{
    const float aspect = ps2_host_display::aspect();
    const float w = std::min(width, height * aspect), h = w / aspect;
    return {(width - w) * 0.5f, (height - h) * 0.5f, w, h};
}

// ---- The journal: the game stands still behind it (ps2_hold.h), as behind the settings panel.
bool withMusic() // the page is not there when the player's own music is left out (feature_switch.h)
{
    static const bool on = switchedOn("TOA_MUSIC");
    return on;
}
size_t pageCount() { return withMusic() ? 5u : 4u; } // before the chapters
size_t musicPage() { return withMusic() ? 4u : ~size_t(0); }
struct Journal
{
    bool open = false;
    size_t row = 0u; // 0: what is next; 1 to 3: the side quests; 4: the music; then the chapters, the newest first
    int scroll = 0, scrollMost = 0;
    uint32_t held = 0u;
    Clock::time_point repeat{};
} g_journal; // the main loop's thread only
hb::PanelTick g_inner = nullptr;
float g_shown = 0.0f, g_markShown = 0.0f;

// ---- The music page: a list for each moment (music_player.h). Its rows: the order, the volume, the game's own music, the tracks.
struct MusicPage
{
    bool inside = false; // the pad moves on the page, not in the list on the left
    music_player::Moment moment = music_player::Explore;
    size_t row = 0u;
    Clock::time_point since{}; // on this row
    bool heard = false;
} g_music;
constexpr size_t kMusicOptions = 4u; // the order, the volume, the game's own music, the folder

bool step(const hb::PanelInput &in, uint32_t bit) // pressed, or held long enough to repeat
{
    const Clock::time_point now = Clock::now();
    if (in.pressed & bit)
    {
        g_journal.repeat = now + std::chrono::milliseconds(380);
        return true;
    }
    if ((in.down & bit) && now >= g_journal.repeat)
    {
        g_journal.repeat = now + std::chrono::milliseconds(90);
        return true;
    }
    return false;
}

void leaveMusic()
{
    g_music.inside = false;
    music_player::preview(0u);
}

// The pad on the music page; false: not for it.
bool musicTick(const hb::PanelInput &in)
{
    using namespace music_player;
    if (g_journal.row != musicPage())
        return false;
    if (!g_music.inside)
    {
        if (!(in.pressed & (hb::kRight | hb::kAccept)))
            return false;
        look(); // what was put into the folder meanwhile
        g_music = {};
        g_music.inside = true;
        g_music.since = Clock::now();
        return true;
    }
    const Tracks all = tracks();
    const size_t rows = kMusicOptions + all->size();
    const size_t before = g_music.row = std::min(g_music.row, rows - 1u);
    const Moment moment = g_music.moment;
    if (in.pressed & hb::kBack)
        return leaveMusic(), true;
    if (in.pressed & (hb::kStart | hb::kOther))
        return leaveMusic(), false; // the journal closes
    if (step(in, hb::kDown))
        g_music.row = (g_music.row + 1u) % rows;
    if (step(in, hb::kUp))
        g_music.row = (g_music.row + rows - 1u) % rows;
    if (in.pressed & hb::kRight)
        g_music.moment = static_cast<Moment>((g_music.moment + 1u) % kMoments);
    if (in.pressed & hb::kLeft)
        g_music.moment = static_cast<Moment>((g_music.moment + kMoments - 1u) % kMoments);
    if (in.pressed & hb::kAccept)
    {
        const List &l = list(moment);
        if (g_music.row == 0u)
            setShuffle(moment, !l.shuffle);
        else if (g_music.row == 1u)
            setVolume(moment, l.volume >= 140 ? 40 : l.volume + 20);
        else if (g_music.row == 2u)
            clear(moment);
        else if (g_music.row == 3u)
        {
            const std::u8string path = folder().generic_u8string();
            SDL_OpenURL(("file:///" + std::string(path.begin(), path.end())).c_str());
        }
        else
            toggle(moment, (*all)[g_music.row - kMusicOptions].id);
    }
    if (g_music.row != before)
        g_music.since = Clock::now(), g_music.heard = false;
    if (g_music.row < kMusicOptions)
        preview(0u);
    else if (!g_music.heard && Clock::now() - g_music.since > std::chrono::milliseconds(350)) // not each one passed over
        g_music.heard = true, preview((*all)[g_music.row - kMusicOptions].id);
    return true;
}

hb::PanelResult tick(const hb::PanelInput &in, bool fpsVisible)
{
    const bool wanted = g_openJournal.exchange(false, std::memory_order_acq_rel);
    if (!g_journal.open)
    {
        const hb::PanelResult inner = g_inner ? g_inner(in, fpsVisible) : hb::PanelResult{};
        if (!wanted || inner.open || !view().story)
            return inner;
        g_journal = {};
        g_music = {};
        g_journal.open = true;
        hb::request(true);
    }
    else
    {
        const size_t rows = [] { const View v = view(); return pageCount() + (v.story ? v.story->chapters.size() : 0u); }();
        const hb::PanelInput none{};
        const bool onPage = musicTick(in);
        const hb::PanelInput &rest = onPage ? none : in;
        if (rest.pressed & (hb::kBack | hb::kOther | hb::kStart))
        {
            g_journal.open = false;
            hb::request(false);
            return {};
        }
        if (step(rest, hb::kDown) && g_journal.row + 1u < rows)
            ++g_journal.row, g_journal.scroll = 0;
        if (step(rest, hb::kUp) && g_journal.row > 0u)
            --g_journal.row, g_journal.scroll = 0;
        if (step(rest, hb::kRight | hb::kAccept))
            g_journal.scroll = std::min(g_journal.scroll + 1, g_journal.scrollMost);
        if (step(rest, hb::kLeft))
            g_journal.scroll = std::max(g_journal.scroll - 1, 0);
    }
    if (hb::held()) // no field comes while the game stands: the last picture again, with the journal as it is now
        if (static Clock::time_point next{}; Clock::now() >= next)
            overlay::showHeldPicture(), next = Clock::now() + std::chrono::milliseconds(16);
    hb::PanelResult result;
    result.open = true;
    return result;
}

struct Block // of a page
{
    std::string text;
    float size;
    ImU32 colour;
    float indent = 0.0f, after = 0.0f;
};

std::string places(const side_quests::Quest &q)
{
    std::string out;
    std::set<std::string> said;
    for (const side_quests::Where &w : q.where)
        if (std::string n = placeName(w.map); !n.empty() && said.size() < 3u && said.insert(n).second)
            out += (out.empty() ? "" : ",  or ") + n;
    return out;
}

// page 1: what can be done now; 2: what something else has to open first; 3: done and missed.
std::vector<Block> sidePage(size_t page, const side_quests::List *sides)
{
    using side_quests::Status;
    std::vector<Block> out;
    if (!sides)
        return {{"Looking through the side quests...", 25.0f, kInkSoft}};
    auto add = [&](const side_quests::Quest &q) {
        out.push_back({q.text->title, 28.0f, kInk, 0.0f, 1.0f});
        out.push_back({q.text->reward, 22.0f, kGoldDark, 0.0f, 2.0f});
        if (q.text->about)
            out.push_back({q.text->about, 23.0f, kInk, 0.0f, 3.0f});
        if (q.status == Status::Open || q.status == Status::Unready)
        {
            const std::string where = places(q);
            if (q.status == Status::Open && q.last)
                out.push_back({(where.empty() ? "" : where + ".  ") + std::string(q.text->hint), 23.0f, kInk, 18.0f, 2.0f});
            else if (q.status == Status::Open)
            {
                const uint8_t how = q.where.empty() ? 0u : q.where.front().trigger;
                static const bool markers = switchedOn("TOA_MARKERS"); // else nothing is marked
                out.push_back({"First: " + where + (!markers ? (how == 1u ? ".  Speak with someone there." : how == 2u ? ".  Examine something there." : ".  Go there.") : how == 1u ? ".  Speak with the one marked there." : how == 2u ? ".  Examine what is marked there." : how == 3u ? ".  Go to the marked spot." : ".  Go there."),
                               23.0f, kGreen, 18.0f, 2.0f});
            }
            else
                out.push_back({(where.empty() ? "" : where + ".  ") + std::string("Something else comes first.  ") + q.text->hint, 23.0f, kInkSoft, 18.0f, 2.0f});
            if (q.until != 0u)
                out.push_back({q.soon ? "Last chance: over within the next events of the story!"
                                      : "Can be missed: " + std::to_string(q.left) + " events of the story left.", 22.0f, q.soon ? kRed : kInkSoft, 18.0f, 2.0f});
        }
        out.back().after = 15.0f;
    };
    auto all = [&](Status status, int pass) { // pass 0: those that end soon, 1: the others, 2: all
        for (const side_quests::Quest &q : *sides)
            if (q.status == status && (pass == 2 || q.soon == (pass == 0)))
                add(q);
    };
    if (page == 1u)
        all(Status::Open, 0), all(Status::Open, 1);
    else if (page == 2u)
        all(Status::Unready, 0), all(Status::Unready, 1);
    else
    {
        out.push_back({"Done", 32.0f, kGreen, 0.0f, 8.0f});
        all(Status::Done, 2);
        out.push_back({"Missed in this game", 32.0f, kRed, 0.0f, 8.0f});
        all(Status::Missed, 2);
    }
    if (out.empty())
        out.push_back({"Nothing here for now.", 25.0f, kInkSoft});
    return out;
}

std::string countOf(const side_quests::List *sides, side_quests::Status status)
{
    if (!sides) // still being counted
        return "...";
    return std::to_string(std::count_if(sides->begin(), sides->end(), [&](const side_quests::Quest &q) { return q.status == status; }));
}

// Cut at a letter's end, with dots, to fit.
std::string shortened(const std::string &s, float size, float space)
{
    if (sizeOf(s, size).x <= space)
        return s;
    size_t n = s.size();
    while (n > 0u && sizeOf(s.substr(0u, n) + "...", size).x > space)
        for (--n; n > 0u && (static_cast<unsigned char>(s[n]) & 0xC0u) == 0x80u; --n)
        {
        }
    return s.substr(0u, n) + "...";
}

void drawMusic(ImDrawList &list, float x, float y, float w, float bottom, float u, float a)
{
    using namespace music_player;
    static constexpr const char *kNames[kMoments] = {"Exploring", "World map", "Battles"};
    const bool inside = g_music.inside;
    const float tab = w / kMoments;
    for (uint32_t m = 0; m < kMoments; ++m)
    {
        const bool on = m == g_music.moment;
        const float tx = x + tab * static_cast<float>(m);
        const size_t n = music_player::list(static_cast<Moment>(m)).tracks.size();
        list.AddRectFilled(ImVec2(tx, y), ImVec2(tx + tab - 8.0f * u, y + 46.0f * u), fade(on ? kTealDark : kPaperDark, a * (on ? 1.0f : 0.55f)), 5.0f * u);
        const std::string name = std::string(kNames[m]) + (n != 0u ? "  (" + std::to_string(n) + ")" : "");
        const ImVec2 s = sizeOf(name, 26.0f * u);
        text(list, 26.0f * u, ImVec2(tx + (tab - 8.0f * u - s.x) * 0.5f, y + 9.0f * u), fade(on ? kCream : kInk, a), name, false);
    }
    y += 58.0f * u;
    const List &l = music_player::list(g_music.moment);
    const std::string about = l.tracks.empty()                  ? "The game's own music plays here. Choose tracks below to hear yours instead."
                              : g_music.moment == Battle ? "Your tracks play in ordinary battles. Bosses and battles of the story keep their own."
                                                         : "Your tracks play here. Scenes keep their own music, and yours goes on after them.";
    text(list, 22.0f * u, ImVec2(x, y), fade(kInkSoft, a), about, false, w);
    y += 38.0f * u;

    struct Line { std::string name, value; const char *heading; bool chosen; };
    std::vector<Line> lines = {{"Order", l.shuffle ? "Shuffled" : "As in the list", nullptr, false},
                               {"Volume", std::to_string(l.volume) + " %", nullptr, false},
                               {"The game's own music", l.tracks.empty() ? "Playing" : "Empty this list", nullptr, false},
                               {"Your own files (MP3, OGG, FLAC, WAV)", "Open the folder", nullptr, false}};
    const Tracks all = tracks();
    std::string group;
    for (const Track &t : *all)
    {
        lines.push_back({t.name, "", group != t.group ? t.group.c_str() : nullptr, std::find(l.tracks.begin(), l.tracks.end(), t.id) != l.tracks.end()});
        group = t.group;
    }
    const float rowH = 38.0f * u, headH = 46.0f * u;
    std::vector<float> at;
    float whole = 0.0f;
    for (const Line &line : lines)
        whole += line.heading ? headH : 0.0f, at.push_back(whole), whole += rowH;
    const float room = bottom - y, middle = at[std::min(g_music.row, at.size() - 1u)] - room * 0.5f;
    const float target = inside ? std::clamp(middle, 0.0f, std::max(0.0f, whole - room)) : 0.0f;
    static float offset = 0.0f;
    offset += (target - offset) * std::min(1.0f, ImGui::GetIO().DeltaTime * 16.0f);
    list.PushClipRect(ImVec2(x - 6.0f * u, y), ImVec2(x + w + 4.0f * u, bottom), true);
    for (size_t i = 0; i < lines.size(); ++i)
    {
        const float ry = y + at[i] - offset;
        if (ry > bottom || ry + rowH < y - headH)
            continue;
        const Line &line = lines[i];
        if (line.heading)
            text(list, 24.0f * u, ImVec2(x, ry - headH + 14.0f * u), fade(kGoldDark, a), line.heading, false);
        const bool on = inside && i == g_music.row;
        if (on)
            list.AddRectFilled(ImVec2(x - 4.0f * u, ry), ImVec2(x + w, ry + rowH - 2.0f * u), fade(kFrame, a), 5.0f * u);
        const ImU32 ink = fade(on ? kCream : kInk, a);
        float nx = x + 8.0f * u;
        if (i >= kMusicOptions)
        {
            const ImVec2 lo(x + 8.0f * u, ry + 8.0f * u), hi(lo.x + 20.0f * u, lo.y + 20.0f * u);
            if (line.chosen)
                list.AddRectFilled(lo, hi, fade(on ? kTeal : kTealDark, a), 3.0f * u);
            list.AddRect(lo, hi, fade(on ? kCream : line.chosen ? kTealDark : kInkSoft, a), 3.0f * u, 0, 2.0f * u);
            if (line.chosen)
                list.AddLine(ImVec2(lo.x + 4.0f * u, lo.y + 10.0f * u), ImVec2(lo.x + 8.5f * u, hi.y - 5.0f * u), fade(kCream, a), 2.5f * u),
                    list.AddLine(ImVec2(lo.x + 8.5f * u, hi.y - 5.0f * u), ImVec2(hi.x - 4.0f * u, lo.y + 5.0f * u), fade(kCream, a), 2.5f * u);
            nx = hi.x + 14.0f * u;
        }
        std::string value = line.value;
        if (on && i >= kMusicOptions && g_music.heard)
            value = "listening";
        const float space = x + w - 24.0f * u - nx - (value.empty() ? 0.0f : sizeOf(value, 24.0f * u).x + 16.0f * u);
        text(list, 26.0f * u, ImVec2(nx, ry + 4.0f * u), ink, shortened(line.name, 26.0f * u, space), false);
        if (!value.empty())
        {
            const ImVec2 s = sizeOf(value, 24.0f * u);
            text(list, 24.0f * u, ImVec2(x + w - 12.0f * u - s.x, ry + 6.0f * u), fade(on ? kGold : kGreen, a), value, false);
        }
    }
    list.PopClipRect();
    if (whole > room)
    {
        const float t = offset / whole, b = (offset + room) / whole;
        list.AddRectFilled(ImVec2(x + w + 8.0f * u, y + room * t), ImVec2(x + w + 12.0f * u, y + room * b), fade(kPaperDark, a), 2.0f * u);
    }
}

void drawJournal(ImDrawList &list, const Picture &p, const Story &story, const side_quests::List *sides)
{
    const float a = g_shown * g_shown * (3.0f - 2.0f * g_shown), u = p.h / 1080.0f;
    list.AddRectFilled(ImVec2(p.x, p.y), ImVec2(p.x + p.w, p.y + p.h), fade(IM_COL32(12, 8, 16, 150), a));
    const float w = std::min(p.w * 0.92f, 1560.0f * u), h = 900.0f * u, x = p.x + (p.w - w) * 0.5f, y = p.y + (p.h - h) * 0.5f + (1.0f - a) * 24.0f * u;
    const ImVec2 lo(x, y), hi(x + w, y + h);
    list.AddRectFilled(ImVec2(lo.x + 10.0f * u, lo.y + 12.0f * u), ImVec2(hi.x + 10.0f * u, hi.y + 12.0f * u), fade(IM_COL32(0, 0, 0, 110), a), 10.0f * u);
    list.AddRectFilled(lo, hi, fade(kFrame, a), 10.0f * u);
    list.AddRectFilled(ImVec2(lo.x + 5.0f * u, lo.y + 5.0f * u), ImVec2(hi.x - 5.0f * u, hi.y - 5.0f * u), fade(kPaper, a), 7.0f * u);
    list.AddRect(ImVec2(lo.x + 13.0f * u, lo.y + 13.0f * u), ImVec2(hi.x - 13.0f * u, hi.y - 13.0f * u), fade(kPaperDark, a), 5.0f * u, 0, 2.0f * u);
    text(list, 46.0f * u, ImVec2(x + 40.0f * u, y + 26.0f * u), fade(kInk, a), "Journal", false);
    const ImVec2 here = sizeOf(story.here, 28.0f * u);
    text(list, 28.0f * u, ImVec2(hi.x - 40.0f * u - here.x, y + 40.0f * u), fade(kInkSoft, a), story.here, false);
    list.AddLine(ImVec2(x + 36.0f * u, y + 88.0f * u), ImVec2(hi.x - 36.0f * u, y + 88.0f * u), fade(kFrame, a), 2.0f * u);

    // Left: what is next and the chapters, the newest first.
    const float top = y + 108.0f * u, bottom = hi.y - 70.0f * u, split = x + w * 0.345f, rowH = 46.0f * u;
    const size_t rows = pageCount() + story.chapters.size(), visible = static_cast<size_t>((bottom - top) / rowH);
    const size_t row = std::min(g_journal.row, rows - 1u);
    const size_t first = row < visible / 2u || rows <= visible ? 0u : std::min(row - visible / 2u, rows - visible);
    for (size_t i = first; i < rows && i < first + visible; ++i)
    {
        const float ry = top + static_cast<float>(i - first) * rowH;
        const bool on = i == row;
        const bool special = i < pageCount();
        const ImU32 tint = i == 0u ? kGreen : i == musicPage() ? kGoldDark : kTealDark;
        if (on)
            list.AddRectFilled(ImVec2(x + 30.0f * u, ry), ImVec2(split - 14.0f * u, ry + rowH - 4.0f * u), fade(special ? tint : kFrame, a), 5.0f * u);
        using side_quests::Status;
        std::string name = i == 0u   ? "What is next"
                           : i == 1u ? "Side quests: open  (" + countOf(sides, Status::Open) + ")"
                           : i == 2u ? "Side quests: not ready  (" + countOf(sides, Status::Unready) + ")"
                           : i == 3u ? "Side quests: done, missed  (" + countOf(sides, Status::Done) + ", " + countOf(sides, Status::Missed) + ")"
                           : i == musicPage() ? "Music"
                                     : story.chapters[story.chapters.size() + pageCount() - 1u - i].title;
        float size = 27.0f * u;
        while (size > 18.0f * u && sizeOf(name, size).x > split - x - 92.0f * u)
            size -= 1.0f * u;
        if (special)
            list.AddNgonFilled(ImVec2(x + 48.0f * u, ry + rowH * 0.46f), 8.0f * u, fade(i == 0u || i == musicPage() ? (on ? kGold : kGoldDark) : on ? kTeal : kTealDark, a), 4);
        text(list, size, ImVec2(x + (special ? 66.0f : 46.0f) * u, ry + (rowH - 4.0f * u - size) * 0.5f), fade(on ? kCream : special ? tint : kInk, a), name, false);
        if (i + 1u == pageCount())
            list.AddLine(ImVec2(x + 34.0f * u, ry + rowH - 2.0f * u), ImVec2(split - 18.0f * u, ry + rowH - 2.0f * u), fade(kPaperDark, a), 2.0f * u);
    }
    if (rows > visible) // where in the list
    {
        const float t = static_cast<float>(first) / static_cast<float>(rows), b = static_cast<float>(first + visible) / static_cast<float>(rows);
        list.AddRectFilled(ImVec2(split - 8.0f * u, top + (bottom - top) * t), ImVec2(split - 4.0f * u, top + (bottom - top) * b), fade(kPaperDark, a), 2.0f * u);
    }
    list.AddLine(ImVec2(split + 4.0f * u, top), ImVec2(split + 4.0f * u, bottom), fade(kPaperDark, a), 2.0f * u);

    // Right: the page.
    const float tx = split + 34.0f * u, tw = hi.x - 44.0f * u - tx;
    float ty = top + 4.0f * u;
    std::vector<Block> page;
    if (row == 0u)
    {
        const std::string objective = !story.objective.empty() ? story.objective : story.known ? "The story goes on by itself" : "Reading the story's scripts. Close the journal and open it again in a few seconds.";
        const ImVec2 s = sizeOf(objective, 38.0f * u, tw);
        text(list, 38.0f * u, ImVec2(tx, ty), fade(kGreen, a), objective, false, tw);
        ty += s.y + 14.0f * u;
        if (!story.route.empty())
        {
            std::string way = "From here";
            for (const std::string &stop : story.route)
                way += "  >  " + stop;
            const ImVec2 r = sizeOf(way, 25.0f * u, tw);
            text(list, 25.0f * u, ImVec2(tx, ty), fade(kInkSoft, a), way, false, tw);
            ty += r.y + 10.0f * u;
        }
        ty += 8.0f * u;
        list.AddLine(ImVec2(tx, ty), ImVec2(tx + tw, ty), fade(kPaperDark, a), 2.0f * u);
        ty += 16.0f * u;
        if (!story.chapters.empty())
            page = {{story.chapters.back().title, 32.0f, kInk, 0.0f, 12.0f}, {story.chapters.back().parts.back(), 25.0f, kInk}};
    }
    else if (row == musicPage())
        drawMusic(list, tx, ty, tw, bottom, u, a);
    else if (row < pageCount())
        page = sidePage(row, sides);
    else
    {
        const Chapter &c = story.chapters[story.chapters.size() + pageCount() - 1u - row];
        page.push_back({c.title, 32.0f, kInk, 0.0f, 12.0f});
        for (const std::string &part : c.parts)
            page.push_back({part, 25.0f, kInk, 0.0f, 22.0f});
    }
    const float room = bottom - ty, stepBy = room * 0.5f;
    float whole = 0.0f;
    std::vector<float> heights;
    for (const Block &b : page)
        heights.push_back(sizeOf(b.text, b.size * u, tw - b.indent * u).y + b.after * u), whole += heights.back();
    g_journal.scrollMost = whole > room ? static_cast<int>(std::ceil((whole - room) / stepBy)) : 0;
    const float offset = std::min(static_cast<float>(g_journal.scroll) * stepBy, std::max(0.0f, whole - room));
    list.PushClipRect(ImVec2(tx, ty), ImVec2(tx + tw + 4.0f * u, bottom), true);
    float by = ty - offset;
    for (size_t i = 0; i < page.size(); by += heights[i], ++i)
        if (by + heights[i] > ty && by < bottom)
            text(list, page[i].size * u, ImVec2(tx + page[i].indent * u, by), fade(page[i].colour, a), page[i].text, false, tw - page[i].indent * u);
    list.PopClipRect();
    if (g_journal.scroll < g_journal.scrollMost)
        list.AddTriangleFilled(ImVec2(hi.x - 34.0f * u, bottom - 16.0f * u), ImVec2(hi.x - 18.0f * u, bottom - 16.0f * u), ImVec2(hi.x - 26.0f * u, bottom - 4.0f * u),
                               fade(kGoldDark, a));
    text(list, 22.0f * u, ImVec2(x + 40.0f * u, hi.y - 50.0f * u), fade(kInkSoft, a),
         row != musicPage()  ? "Up / Down: choose     Left / Right: turn the page     Circle / Esc: close"
         : g_music.inside ? "Up / Down: choose     Cross: put in the list, take out, change     Left / Right: exploring, world map, battles     Circle: back"
                          : "Up / Down: choose     Right: to the music     Circle / Esc: close",
         false);
}

// ---- The marker, and the line that tells a new goal.
struct Told
{
    std::string objective, here;
    double since = -100.0;
} g_told;
std::vector<std::string> g_warnings; // to be told, one after another

void diamond(ImDrawList &list, ImVec2 c, float r, float a)
{
    list.AddNgonFilled(ImVec2(c.x + r * 0.12f, c.y + r * 0.16f), r * 1.28f, fade(IM_COL32(0, 0, 0, 120), a), 4);
    list.AddNgonFilled(c, r * 1.25f, fade(kFrame, a), 4);
    list.AddNgonFilled(c, r, fade(kGold, a), 4);
    list.AddNgonFilled(c, r * 0.5f, fade(kCream, a), 4);
}

void drawMark(ImDrawList &list, const Picture &p, const View &v)
{
    const float u = p.h / 1080.0f, a = g_markShown, time = static_cast<float>(ImGui::GetTime());
    const float *m = v.camera;
    const float z = v.at[0] * m[2] + v.at[1] * m[6] + v.at[2] * m[10] + m[14];
    float sx = (v.at[0] * m[0] + v.at[1] * m[4] + v.at[2] * m[8] + m[12]) / (std::abs(z) < 1e-3f ? 1e-3f : z);
    float sy = (v.at[0] * m[1] + v.at[1] * m[5] + v.at[2] * m[9] + m[13]) / (std::abs(z) < 1e-3f ? 1e-3f : z);
    const bool seen = z > 0.0f && sx > 0.04f && sx < 0.96f && sy > 0.07f && sy < 0.86f;
    char far[32];
    if (v.world)
        std::snprintf(far, sizeof far, "%.1f km", v.distance / 10000.0f);
    else
        std::snprintf(far, sizeof far, "%d m", std::max(1, static_cast<int>(v.distance / 100.0f + 0.5f)));
    if (seen)
    {
        const ImVec2 c(p.x + sx * p.w, p.y + sy * p.h - (6.0f + 5.0f * std::sin(time * 3.2f)) * u);
        const float r = 13.0f * u;
        list.AddTriangleFilled(ImVec2(c.x - r * 0.7f, c.y + r * 1.5f), ImVec2(c.x + r * 0.7f, c.y + r * 1.5f), ImVec2(c.x, c.y + r * 2.5f), fade(kFrame, a));
        list.AddTriangleFilled(ImVec2(c.x - r * 0.45f, c.y + r * 1.6f), ImVec2(c.x + r * 0.45f, c.y + r * 1.6f), ImVec2(c.x, c.y + r * 2.3f), fade(kGold, a));
        diamond(list, c, r, a);
        float ty = c.y - r * 1.6f - 22.0f * u;
        const float fs = 21.0f * u;
        text(list, fs, ImVec2(c.x - sizeOf(far, fs).x * 0.5f, ty), fade(kCream, a), far, true);
        if (!v.label.empty())
            ty -= 27.0f * u, text(list, 24.0f * u, ImVec2(c.x - sizeOf(v.label, 24.0f * u).x * 0.5f, ty), fade(kCream, a), v.label, true);
        return;
    }
    // Out of sight: at the picture's edge, pointing there.
    float dx = sx - 0.5f, dy = sy - 0.5f;
    if (z <= 0.0f)
        dx = -dx, dy = std::abs(dy) + 0.2f; // behind the camera: towards the player
    dx *= p.w / p.h;
    const float n = std::max(1e-4f, std::hypot(dx, dy));
    dx /= n, dy /= n;
    const float ex = p.w * 0.43f, ey = p.h * 0.36f, t = std::min(ex / std::max(1e-4f, std::abs(dx)), ey / std::max(1e-4f, std::abs(dy)));
    const ImVec2 c(p.x + p.w * 0.5f + dx * t, p.y + p.h * 0.47f + dy * t);
    const float r = 13.0f * u, pulse = 3.0f * std::sin(time * 4.0f) * u;
    const ImVec2 tip(c.x + dx * (r * 2.7f + pulse), c.y + dy * (r * 2.7f + pulse)), base(c.x + dx * (r * 1.6f + pulse), c.y + dy * (r * 1.6f + pulse));
    list.AddTriangleFilled(ImVec2(base.x - dy * r * 0.9f, base.y + dx * r * 0.9f), ImVec2(base.x + dy * r * 0.9f, base.y - dx * r * 0.9f), tip, fade(kFrame, a));
    list.AddTriangleFilled(ImVec2(base.x - dy * r * 0.6f, base.y + dx * r * 0.6f), ImVec2(base.x + dy * r * 0.6f, base.y - dx * r * 0.6f),
                           ImVec2(tip.x - dx * r * 0.25f, tip.y - dy * r * 0.25f), fade(kGold, a));
    diamond(list, c, r, a);
    const bool above = dy > 0.5f; // the words on the side away from the edge
    const float fs = 20.0f * u, ls = 22.0f * u, lw = sizeOf(v.label, ls).x;
    const float ty = above ? c.y - r * 2.0f - fs : c.y + r * 1.7f;
    text(list, fs, ImVec2(c.x - sizeOf(far, fs).x * 0.5f, ty), fade(kCream, a), far, true);
    if (!v.label.empty())
        text(list, ls, ImVec2(std::clamp(c.x - lw * 0.5f, p.x + 14.0f * u, p.x + p.w - lw - 14.0f * u), above ? ty - ls - 4.0f * u : ty + fs + 3.0f * u),
             fade(kCream, a), v.label, true);
}

// The side quests' places on this map: smaller, without an arrow when out of sight.
void drawSides(ImDrawList &list, const Picture &p, const View &v, float a)
{
    const float u = p.h / 1080.0f, *m = v.camera;
    std::vector<const View::Side *> order;
    for (const View::Side &s : v.sidesHere)
        order.push_back(&s);
    std::sort(order.begin(), order.end(), [](const View::Side *x, const View::Side *y) { return x->distance < y->distance; });
    std::set<uint16_t> said;
    size_t drawn = 0u;
    for (const View::Side *s : order)
    {
        const float z = s->at[0] * m[2] + s->at[1] * m[6] + s->at[2] * m[10] + m[14];
        if (z <= 0.0f || drawn >= 6u || s->quest >= v.sides->size())
            continue;
        const float sx = (s->at[0] * m[0] + s->at[1] * m[4] + s->at[2] * m[8] + m[12]) / z, sy = (s->at[0] * m[1] + s->at[1] * m[5] + s->at[2] * m[9] + m[13]) / z;
        if (sx < 0.02f || sx > 0.98f || sy < 0.04f || sy > 0.9f)
            continue;
        ++drawn;
        const ImVec2 c(p.x + sx * p.w, p.y + sy * p.h);
        const float r = 9.0f * u, size = 20.0f * u;
        list.AddNgonFilled(c, r * 1.35f, fade(IM_COL32(14, 40, 46, 255), a), 4);
        list.AddNgonFilled(c, r, fade(kTeal, a), 4);
        if (said.insert(s->quest).second)
        {
            const std::string title = (*v.sides)[s->quest].text->title;
            text(list, size, ImVec2(c.x - sizeOf(title, size).x * 0.5f, c.y - r * 1.6f - size), fade(kCream, a * 0.95f), title, true);
        }
    }
}

// On the game's own maps of the world: where the story goes, and the places with something open for a side quest. The
// round map ends at its rim: the story's place stays on it, as a direction.
void drawMap(ImDrawList &list, const Picture &p, const View &v, const View::Map &m, bool round, float a)
{
    if (m.alpha <= 0.0f || a <= 0.0f)
        return;
    constexpr float kWorldSize = 108800.0f, kRim = 46.0f; // of 512; the rim's inside
    const float u = p.h / 1080.0f, unitY = p.h / 448.0f, unitX = p.h * (4.0f / 3.0f) / 512.0f; // the game's 4:3, in the middle
    a *= m.alpha;
    auto at = [&](float x, float z, bool keep, ImVec2 &c) {
        float dx = x - m.worldX, dz = z - m.worldZ;
        if (round)
            dx -= kWorldSize * std::round(dx / kWorldSize), dz -= kWorldSize * std::round(dz / kWorldSize);
        float sx = dx * m.perX * unitX, sy = dz * m.perY * unitY;
        const float rim = kRim * unitX, d = std::hypot(sx, sy);
        if (round && d > rim)
        {
            if (!keep)
                return false;
            sx *= rim / d, sy *= rim / d;
        }
        c = ImVec2(p.x + p.w * 0.5f + (m.x - 256.0f) * unitX + sx, p.y + m.y * unitY + sy);
        return true;
    };
    ImVec2 c;
    auto side = [&](float x, float z) {
        if (!at(x, z, false, c))
            return;
        const float r = 7.5f * u;
        list.AddNgonFilled(c, r * 1.45f, fade(IM_COL32(14, 40, 46, 255), a), 4);
        list.AddNgonFilled(c, r, fade(kTeal, a), 4);
    };
    for (const View::Town &t : v.towns)
        side(t.x, t.z);
    for (const View::Side &s : v.sidesHere)
        side(s.at[0], s.at[2]);
    if (v.mark != Mark::None && at(v.at[0], v.at[2], true, c))
    {
        const float wave = static_cast<float>(std::fmod(ImGui::GetTime(), 1.8) / 1.8);
        list.AddCircle(c, (8.0f + 18.0f * wave) * u, fade(kGold, a * (1.0f - wave)), 0, 2.5f * u);
        diamond(list, c, 9.0f * u, a);
    }
}

// A side quest the next events of the story will close: told once.
void warn(const View &v)
{
    static std::set<const side_quests::Text *> warned;
    static std::shared_ptr<const side_quests::List> seen;
    if (!v.roaming || !v.sides || v.sides == seen)
        return;
    seen = v.sides;
    for (const side_quests::Quest &q : *v.sides)
        if (q.status == side_quests::Status::Open && q.soon && warned.insert(q.text).second)
            g_warnings.push_back(std::string("Last chance: ") + q.text->title + "  (" + places(q) + ")");
}

void drawTold(ImDrawList &list, const Picture &p, const Story &story, bool roaming)
{
    const double now = ImGui::GetTime();
    if (roaming && !story.objective.empty() && (story.objective != g_told.objective || story.here != g_told.here))
    {
        if (story.objective != g_told.objective || now - g_told.since > 20.0)
            g_told.since = now;
        g_told.objective = story.objective, g_told.here = story.here;
    }
    float t = static_cast<float>(now - g_told.since);
    static std::string line;
    static double warnedAt = -100.0;
    const bool goal = t >= 0.0f && t <= 7.0f;
    if (roaming && !goal && now - warnedAt > 7.5 && !g_warnings.empty())
        line = g_warnings.front(), g_warnings.erase(g_warnings.begin()), warnedAt = now;
    if (!goal)
        t = static_cast<float>(now - warnedAt);
    const std::string &told = goal ? g_told.objective : line;
    if (!roaming || t < 0.0f || t > 7.0f || told.empty())
        return;
    const float a = std::min({1.0f, t / 0.35f, (7.0f - t) / 0.6f}), u = p.h / 1080.0f;
    const float size = 30.0f * u, tw = sizeOf(told, size).x, w = tw + 110.0f * u, h = 58.0f * u;
    const float x = p.x + (p.w - w) * 0.5f, y = p.y + 34.0f * u - (1.0f - std::min(1.0f, t / 0.35f)) * 20.0f * u;
    list.AddRectFilledMultiColor(ImVec2(x, y), ImVec2(x + w * 0.5f, y + h), fade(IM_COL32(28, 18, 10, 0), a), fade(IM_COL32(28, 18, 10, 215), a), fade(IM_COL32(28, 18, 10, 215), a),
                                 fade(IM_COL32(28, 18, 10, 0), a));
    list.AddRectFilledMultiColor(ImVec2(x + w * 0.5f, y), ImVec2(x + w, y + h), fade(IM_COL32(28, 18, 10, 215), a), fade(IM_COL32(28, 18, 10, 0), a),
                                 fade(IM_COL32(28, 18, 10, 0), a), fade(IM_COL32(28, 18, 10, 215), a));
    for (float ly : {y, y + h})
    {
        list.AddRectFilledMultiColor(ImVec2(x, ly), ImVec2(x + w * 0.5f, ly + 2.0f * u), fade(IM_COL32(255, 208, 84, 0), a), fade(kGold, a), fade(kGold, a),
                                     fade(IM_COL32(255, 208, 84, 0), a));
        list.AddRectFilledMultiColor(ImVec2(x + w * 0.5f, ly), ImVec2(x + w, ly + 2.0f * u), fade(kGold, a), fade(IM_COL32(255, 208, 84, 0), a),
                                     fade(IM_COL32(255, 208, 84, 0), a), fade(kGold, a));
    }
    diamond(list, ImVec2(x + 40.0f * u, y + h * 0.5f), 9.0f * u, a);
    text(list, size, ImVec2(x + 66.0f * u, y + (h - size) * 0.5f), fade(kCream, a), told, true);
}

// The name of a track of the player's, as it begins.
uint32_t g_trackCount = 0u;
double g_trackSince = -100.0;
double seconds() { return std::chrono::duration<double>(Clock::now().time_since_epoch()).count(); } // asked before ImGui is there
bool trackShows() { return music_player::playing().count != g_trackCount || seconds() - g_trackSince < 5.0; }
void drawTrack(ImDrawList &list, float width, float height)
{
    const Picture p = picture(width, height);
    static std::string name;
    const double now = seconds();
    if (const music_player::Playing begun = music_player::playing(); begun.count != g_trackCount)
    {
        g_trackCount = begun.count, g_trackSince = now;
        if (const music_player::Tracks all = music_player::tracks())
            for (const music_player::Track &t : *all)
                if (t.id == begun.track)
                    name = shortened(t.name, 26.0f * p.h / 1080.0f, p.w * 0.42f);
    }
    const float t = static_cast<float>(now - g_trackSince);
    if (t < 0.0f || t > 5.0f || g_journal.open)
        return;
    const float a = std::min({1.0f, t / 0.4f, (5.0f - t) / 0.8f}), u = p.h / 1080.0f, size = 26.0f * u, w = sizeOf(name, size).x + 74.0f * u;
    const float x = p.x + 40.0f * u - (1.0f - std::min(1.0f, t / 0.4f)) * 24.0f * u, y = p.y + 150.0f * u;
    list.AddRectFilledMultiColor(ImVec2(x, y), ImVec2(x + w + 60.0f * u, y + 44.0f * u), fade(IM_COL32(28, 18, 10, 200), a), fade(IM_COL32(28, 18, 10, 0), a), fade(IM_COL32(28, 18, 10, 0), a),
                                 fade(IM_COL32(28, 18, 10, 200), a));
    const ImVec2 n(x + 24.0f * u, y + 29.0f * u); // a note
    list.AddCircleFilled(n, 6.5f * u, fade(kGold, a));
    list.AddLine(ImVec2(n.x + 5.5f * u, n.y), ImVec2(n.x + 5.5f * u, n.y - 19.0f * u), fade(kGold, a), 2.5f * u);
    list.AddLine(ImVec2(n.x + 5.5f * u, n.y - 19.0f * u), ImVec2(n.x + 14.0f * u, n.y - 13.0f * u), fade(kGold, a), 3.0f * u);
    text(list, size, ImVec2(x + 52.0f * u, y + 8.0f * u), fade(kCream, a), name, true);
}

View g_now;

bool shows()
{
    g_now = view();
    return g_now.story && (g_now.roaming || g_journal.open || g_shown > 0.0f || g_markShown > 0.0f);
}

void draw(ImDrawList &list, float width, float height)
{
    const Picture p = picture(width, height);
    static const bool markers = switchedOn("TOA_MARKERS");
    const float by = std::min(0.1f, ImGui::GetIO().DeltaTime) / 0.15f;
    g_shown = std::clamp(g_shown + (g_journal.open ? by : -by), 0.0f, 1.0f);
    static View last; // what the marker shows while it fades
    const bool marked = markers && g_now.roaming && g_now.mark != Mark::None && !g_journal.open;
    if (marked)
        last = g_now;
    g_markShown = std::clamp(g_markShown + (marked ? by * 0.6f : -by), 0.0f, 1.0f);
    static float sidesShown = 0.0f;
    const bool sides = markers && g_now.roaming && g_now.sides && !g_journal.open;
    sidesShown = std::clamp(sidesShown + (sides ? by * 0.6f : -by), 0.0f, 1.0f);
    if (sides)
        drawSides(list, p, g_now, sidesShown);
    if (markers && g_now.world && !g_journal.open)
        drawMap(list, p, g_now, g_now.round, true, 1.0f), drawMap(list, p, g_now, g_now.whole, false, 1.0f);
    if (markers)
        warn(g_now);
    if (g_markShown > 0.0f)
        drawMark(list, p, last);
    if (markers && !g_journal.open)
        drawTold(list, p, *g_now.story, g_now.roaming);
    if (g_shown > 0.0f)
    {
        const std::shared_ptr<const side_quests::List> newest = side_quests::get(); // the view stands still with the game: not its own
        drawJournal(list, p, *g_now.story, newest.get());
    }
}
} // namespace

void installUi()
{
    g_inner = hb::panelTick();
    hb::setPanelTick(&tick);
    host_ui::addLayer({&shows, &draw});
    host_ui::addLayer({&trackShows, &drawTrack});
}
} // namespace toa::guide
