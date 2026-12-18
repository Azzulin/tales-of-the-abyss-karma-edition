#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

#include "guide.h"
#include "host_ui.h"
#include "imgui.h"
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

ImU32 fade(ImU32 c, float a) { return (c & ~IM_COL32_A_MASK) | (static_cast<ImU32>(static_cast<float>(c >> IM_COL32_A_SHIFT) * std::clamp(a, 0.0f, 1.0f)) << IM_COL32_A_SHIFT); }

ImFont *font()
{
    static ImFont *own = [] { // the port's font, next to the program; ImGui's own without it
        std::error_code error;
        const char *base = SDL_GetBasePath();
        const std::filesystem::path path = std::filesystem::path(base ? base : "") / "resources" / "fonts" / "Roboto-Regular.ttf";
        return std::filesystem::exists(path, error) ? ImGui::GetIO().Fonts->AddFontFromFileTTF(path.string().c_str()) : nullptr;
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
struct Journal
{
    bool open = false;
    size_t row = 0u; // 0: what is next; then the chapters, the newest first
    int scroll = 0, scrollMost = 0;
    uint32_t held = 0u;
    Clock::time_point repeat{};
} g_journal; // the main loop's thread only
hb::PanelTick g_inner = nullptr;
float g_shown = 0.0f, g_markShown = 0.0f;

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

hb::PanelResult tick(const hb::PanelInput &in, bool fpsVisible)
{
    const bool wanted = g_openJournal.exchange(false, std::memory_order_acq_rel);
    if (!g_journal.open)
    {
        const hb::PanelResult inner = g_inner ? g_inner(in, fpsVisible) : hb::PanelResult{};
        if (!wanted || inner.open || !view().story)
            return inner;
        g_journal = {};
        g_journal.open = true;
        hb::request(true);
    }
    else
    {
        const size_t rows = [] { const View v = view(); return 1u + (v.story ? v.story->chapters.size() : 0u); }();
        if (in.pressed & (hb::kBack | hb::kOther | hb::kStart))
        {
            g_journal.open = false;
            hb::request(false);
            return {};
        }
        if (step(in, hb::kDown) && g_journal.row + 1u < rows)
            ++g_journal.row, g_journal.scroll = 0;
        if (step(in, hb::kUp) && g_journal.row > 0u)
            --g_journal.row, g_journal.scroll = 0;
        if (step(in, hb::kRight | hb::kAccept))
            g_journal.scroll = std::min(g_journal.scroll + 1, g_journal.scrollMost);
        if (step(in, hb::kLeft))
            g_journal.scroll = std::max(g_journal.scroll - 1, 0);
    }
    if (hb::held()) // no field comes while the game stands: the last picture again, with the journal as it is now
        if (static Clock::time_point next{}; Clock::now() >= next)
            overlay::showHeldPicture(), next = Clock::now() + std::chrono::milliseconds(16);
    hb::PanelResult result;
    result.open = true;
    return result;
}

void drawJournal(ImDrawList &list, const Picture &p, const Story &story)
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
    const size_t rows = 1u + story.chapters.size(), visible = static_cast<size_t>((bottom - top) / rowH);
    const size_t row = std::min(g_journal.row, rows - 1u);
    const size_t first = row < visible / 2u || rows <= visible ? 0u : std::min(row - visible / 2u, rows - visible);
    for (size_t i = first; i < rows && i < first + visible; ++i)
    {
        const float ry = top + static_cast<float>(i - first) * rowH;
        const bool on = i == row;
        if (on)
            list.AddRectFilled(ImVec2(x + 30.0f * u, ry), ImVec2(split - 14.0f * u, ry + rowH - 4.0f * u), fade(i == 0u ? kGreen : kFrame, a), 5.0f * u);
        std::string name = i == 0u ? "What is next" : story.chapters[story.chapters.size() - i].title;
        float size = 27.0f * u;
        while (size > 18.0f * u && sizeOf(name, size).x > split - x - 92.0f * u)
            size -= 1.0f * u;
        if (i == 0u)
            list.AddNgonFilled(ImVec2(x + 48.0f * u, ry + rowH * 0.46f), 8.0f * u, fade(on ? kGold : kGoldDark, a), 4);
        text(list, size, ImVec2(x + (i == 0u ? 66.0f : 46.0f) * u, ry + (rowH - 4.0f * u - size) * 0.5f), fade(on ? kCream : i == 0u ? kGreen : kInk, a), name, false);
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
    std::string body, heading;
    if (row == 0u)
    {
        const std::string objective = !story.objective.empty() ? story.objective : story.known ? "The story goes on by itself" : "Reading the story's scripts...";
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
            heading = story.chapters.back().title, body = story.chapters.back().parts.back();
    }
    else
    {
        const Chapter &c = story.chapters[story.chapters.size() - row];
        heading = c.title;
        for (const std::string &part : c.parts)
            body += (body.empty() ? "" : "\n\n") + part;
    }
    text(list, 32.0f * u, ImVec2(tx, ty), fade(kInk, a), heading, false, tw);
    ty += sizeOf(heading, 32.0f * u, tw).y + 12.0f * u;
    const float size = 25.0f * u, page = bottom - ty, whole = sizeOf(body, size, tw).y, stepBy = page * 0.5f;
    g_journal.scrollMost = whole > page ? static_cast<int>(std::ceil((whole - page) / stepBy)) : 0;
    const float offset = std::min(static_cast<float>(g_journal.scroll) * stepBy, std::max(0.0f, whole - page));
    list.PushClipRect(ImVec2(tx, ty), ImVec2(tx + tw + 4.0f * u, bottom), true);
    text(list, size, ImVec2(tx, ty - offset), fade(kInk, a), body, false, tw);
    list.PopClipRect();
    if (g_journal.scroll < g_journal.scrollMost)
        list.AddTriangleFilled(ImVec2(hi.x - 34.0f * u, bottom - 16.0f * u), ImVec2(hi.x - 18.0f * u, bottom - 16.0f * u), ImVec2(hi.x - 26.0f * u, bottom - 4.0f * u),
                               fade(kGoldDark, a));
    text(list, 22.0f * u, ImVec2(x + 40.0f * u, hi.y - 50.0f * u), fade(kInkSoft, a), "Up / Down: chapter     Left / Right: turn the page     Circle: close", false);
}

// ---- The marker, and the line that tells a new goal.
struct Told
{
    std::string objective, here;
    double since = -100.0;
} g_told;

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

void drawTold(ImDrawList &list, const Picture &p, const Story &story, bool roaming)
{
    const double now = ImGui::GetTime();
    if (roaming && !story.objective.empty() && (story.objective != g_told.objective || story.here != g_told.here))
    {
        if (story.objective != g_told.objective || now - g_told.since > 20.0)
            g_told.since = now;
        g_told.objective = story.objective, g_told.here = story.here;
    }
    const float t = static_cast<float>(now - g_told.since);
    if (!roaming || t < 0.0f || t > 7.0f || g_told.objective.empty())
        return;
    const float a = std::min({1.0f, t / 0.35f, (7.0f - t) / 0.6f}), u = p.h / 1080.0f;
    const float size = 30.0f * u, tw = sizeOf(g_told.objective, size).x, w = tw + 110.0f * u, h = 58.0f * u;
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
    text(list, size, ImVec2(x + 66.0f * u, y + (h - size) * 0.5f), fade(kCream, a), g_told.objective, true);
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
    const float by = std::min(0.1f, ImGui::GetIO().DeltaTime) / 0.15f;
    g_shown = std::clamp(g_shown + (g_journal.open ? by : -by), 0.0f, 1.0f);
    static View last; // what the marker shows while it fades
    const bool marked = g_now.roaming && g_now.mark != Mark::None && !g_journal.open;
    if (marked)
        last = g_now;
    g_markShown = std::clamp(g_markShown + (marked ? by * 0.6f : -by), 0.0f, 1.0f);
    if (g_markShown > 0.0f)
        drawMark(list, p, last);
    if (!g_journal.open)
        drawTold(list, p, *g_now.story, g_now.roaming);
    if (g_shown > 0.0f)
        drawJournal(list, p, *g_now.story);
}
} // namespace

void installUi()
{
    g_inner = hb::panelTick();
    hb::setPanelTick(&tick);
    host_ui::addLayer({&shows, &draw});
}
} // namespace toa::guide
