#include "battle_roster_ui.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include "battle_files.h"
#include "battle_roster.h"
#include "host_ui.h"
#include "imgui.h"
#include <SDL3/SDL.h>
#include "runtime/ps2_display_options.h"

namespace toa::battle_roster
{
namespace
{
constexpr ImU32 kCream = IM_COL32(222, 214, 165, 255), kCreamDark = IM_COL32(120, 100, 55, 255), kBrown = IM_COL32(92, 62, 28, 240);
constexpr ImU32 kGroove = IM_COL32(52, 34, 16, 255), kText = IM_COL32(248, 244, 222, 255), kShadow = IM_COL32(30, 20, 10, 220);
constexpr ImU32 kHpLow = IM_COL32(205, 66, 66, 255), kHpHigh = IM_COL32(228, 168, 52, 255), kTpLow = IM_COL32(92, 96, 176, 255),
                kTpHigh = IM_COL32(140, 168, 226, 255);

float g_shown = 0.0f; // 0 hidden .. 1 in place
View g_last;          // what the cards show while they leave
std::array<std::array<uint64_t, 2>, 8> g_faces{}; // [character][0 calm, 1 hurt]
bool g_facesRead = false;

// BTL_FACE0n.SLZ: per character a TIM2 of four 64x64 pictures with 256 colours (calm, shouting, hurt, glad). File 1 has Luke with
// short hair, file 2 Asch in Luke's place.
void readFaces()
{
    g_facesRead = true;
    auto picture = [](const std::vector<uint8_t> &d, uint32_t character, uint32_t wanted) -> uint64_t {
        auto u32 = [&](size_t a) {
            uint32_t v = 0u;
            if (a + 4u <= d.size())
                std::memcpy(&v, &d[a], 4u);
            return v;
        };
        size_t at = u32(4u * character) + 16u;
        for (uint32_t i = 0; i < wanted; ++i)
            at += u32(at);
        const uint32_t colours = u32(at + 4u), pixels = u32(at + 8u), header = u32(at + 12u) & 0xFFFFu;
        const size_t image = at + header, palette = image + pixels;
        if (colours != 0x400u || pixels != 0x1000u || palette + colours > d.size())
            return 0u;
        std::vector<uint8_t> rgba(0x4000u);
        for (uint32_t i = 0; i < 0x1000u; ++i)
        {
            const uint32_t c = d[image + i], e = (c & ~0x18u) | ((c & 8u) << 1) | ((c & 0x10u) >> 1); // the GS's palette order
            std::memcpy(&rgba[4u * i], &d[palette + 4u * e], 3u);
            rgba[4u * i + 3u] = static_cast<uint8_t>(std::min(255u, d[palette + 4u * e + 3u] * 2u));
        }
        return host_ui::image(64u, 64u, std::move(rgba));
    };
    for (uint32_t file = 1u; file < 3u; ++file)
    {
        std::vector<uint8_t> packed, data;
        if (!battle_files::read("BTL_FACE0" + std::to_string(file) + ".SLZ", packed) || !battle_files::unpack(packed, data))
            continue;
        for (uint32_t c = 1u; c <= (file == 1u ? 6u : 1u); ++c)
            for (uint32_t k = 0; k < 2u; ++k)
                g_faces[file == 1u ? c : 7u][k] = picture(data, c, k * 2u);
    }
}

void text(ImDrawList &list, float size, ImVec2 at, ImU32 colour, const char *what, float align = 0.0f)
{
    static ImFont *own = [] { // the port's font, next to the program; ImGui's own without it
        std::error_code error;
        const char *base = SDL_GetBasePath();
        const std::filesystem::path path = std::filesystem::path(base ? base : "") / "resources" / "fonts" / "Roboto-Regular.ttf";
        return std::filesystem::exists(path, error) ? ImGui::GetIO().Fonts->AddFontFromFileTTF(path.string().c_str()) : nullptr;
    }();
    ImFont *font = own ? own : ImGui::GetFont();
    if (align != 0.0f)
        at.x -= align * font->CalcTextSizeA(size, FLT_MAX, 0.0f, what).x;
    const float o = std::max(1.0f, size / 14.0f);
    list.AddText(font, size, ImVec2(at.x + o, at.y + o), kShadow, what);
    list.AddText(font, size, at, colour, what);
}

// The HUD's shape: a box leaning to the right.
struct Box
{
    float x, y, w, h, lean;
    ImVec2 at(float u, float v) const { return ImVec2(x + u * w + (1.0f - v) * lean, y + v * h); }
};
void quad(ImDrawList &list, const Box &b, float u0, float v0, float u1, float v1, ImU32 c)
{
    list.AddQuadFilled(b.at(u0, v0), b.at(u1, v0), b.at(u1, v1), b.at(u0, v1), c);
}

void gauge(ImDrawList &list, const Box &b, float v, float fill, ImU32 low, ImU32 high)
{
    quad(list, b, 0.07f, v, 0.60f, v + 0.10f, kGroove);
    constexpr int kSteps = 12;
    for (int i = 0; i < kSteps; ++i)
    {
        const float from = static_cast<float>(i) / kSteps, to = std::min(fill, static_cast<float>(i + 1) / kSteps);
        if (to <= from)
            break;
        const ImVec4 a = ImGui::ColorConvertU32ToFloat4(low), z = ImGui::ColorConvertU32ToFloat4(high);
        const ImVec4 c(a.x + (z.x - a.x) * from, a.y + (z.y - a.y) * from, a.z + (z.z - a.z) * from, 1.0f);
        quad(list, b, 0.07f + 0.53f * from, v, 0.07f + 0.53f * to, v + 0.10f, ImGui::ColorConvertFloat4ToU32(c));
    }
}

void card(ImDrawList &list, const Box &b, const Member &m, const View &v, int place)
{
    static const char *const names[] = {"", "Luke", "Tear", "Jade", "Anise", "Guy", "Natalia", "Asch"};
    const float px = b.h / 100.0f;
    quad(list, {b.x + 4.0f * px, b.y + 4.0f * px, b.w, b.h, b.lean}, 0.0f, 0.0f, 1.0f, 1.0f, IM_COL32(0, 0, 0, 90));
    quad(list, b, 0.0f, 0.0f, 1.0f, 1.0f, kCream);
    quad(list, b, 0.015f, 0.035f, 0.985f, 0.965f, kCreamDark);
    quad(list, b, 0.022f, 0.05f, 0.978f, 0.95f, kBrown);
    if (const uint64_t face = m.id < 8u ? g_faces[m.id][m.fallen ? 1 : 0] : 0u)
        list.AddImageQuad(static_cast<ImTextureID>(face), b.at(0.60f, 0.06f), b.at(0.97f, 0.06f), b.at(0.97f, 0.94f), b.at(0.60f, 0.94f), ImVec2(0.06f, 0.05f),
                          ImVec2(0.98f, 0.05f), ImVec2(0.90f, 0.92f), ImVec2(0.0f, 0.92f));
    char line[32];
    text(list, 25.0f * px, b.at(0.06f, 0.065f), kText, names[m.id & 7u]);
    gauge(list, b, 0.50f, m.hpMax ? static_cast<float>(m.hp) / m.hpMax : 0.0f, kHpLow, kHpHigh);
    gauge(list, b, 0.80f, m.tpMax ? static_cast<float>(m.tp) / m.tpMax : 0.0f, kTpLow, kTpHigh);
    std::snprintf(line, sizeof line, "HP");
    text(list, 20.0f * px, b.at(0.07f, 0.35f), kText, line);
    std::snprintf(line, sizeof line, "%u", m.hp);
    text(list, 24.0f * px, b.at(0.59f, 0.32f), kText, line, 1.0f);
    text(list, 20.0f * px, b.at(0.07f, 0.65f), kText, "TP");
    std::snprintf(line, sizeof line, "%u", m.tp);
    text(list, 24.0f * px, b.at(0.59f, 0.62f), kText, line, 1.0f);
    if (m.fallen)
        quad(list, b, 0.022f, 0.05f, 0.978f, 0.95f, IM_COL32(20, 10, 10, 150));
    else if (v.wait > 0u && v.waitFull > 0u) // the shade drains as the wait passes
        quad(list, b, 0.022f, 0.05f + 0.90f * (1.0f - std::min(1.0f, static_cast<float>(v.wait) / v.waitFull)), 0.978f, 0.95f, IM_COL32(10, 14, 30, 150));
    if (v.waitingPlace == place)
        quad(list, b, 0.0f, 0.0f, 1.0f, 1.0f, IM_COL32(255, 220, 110, 40 + static_cast<int>(50.0f * (1.0f + std::sin(static_cast<float>(ImGui::GetTime()) * 9.0f)))));
    if (v.refused > 0u && v.refusedPlace == place)
        quad(list, b, 0.0f, 0.0f, 1.0f, 1.0f, IM_COL32(200, 30, 30, std::min(130u, v.refused * 5u)));
    // The direction that calls them.
    const ImVec2 c(b.at(0.5f, 0.0f).x, b.y - 17.0f * px);
    const float r = 13.0f * px;
    list.AddCircleFilled(c, r * 1.25f, kGroove, 24);
    list.AddCircle(c, r * 1.25f, kCream, 24, 2.0f * px);
    const ImVec2 d = place == 0 ? ImVec2(-1.0f, 0.0f) : place == 1 ? ImVec2(1.0f, 0.0f) : ImVec2(0.0f, 1.0f), n(-d.y, d.x);
    list.AddTriangleFilled(ImVec2(c.x + d.x * r * 0.8f, c.y + d.y * r * 0.8f), ImVec2(c.x - d.x * r * 0.5f + n.x * r * 0.7f, c.y - d.y * r * 0.5f + n.y * r * 0.7f),
                           ImVec2(c.x - d.x * r * 0.5f - n.x * r * 0.7f, c.y - d.y * r * 0.5f - n.y * r * 0.7f), kText);
}

bool shows()
{
    const View v = view();
    const bool wanted = v.fight && (v.open || v.refused > 0u || v.waitingPlace >= 0);
    if (wanted)
        g_last = v;
    return wanted || g_shown > 0.0f;
}

void draw(ImDrawList &list, float width, float height)
{
    if (!g_facesRead)
        readFaces();
    const bool wanted = g_last.fight && [] { const View v = view(); return v.fight && (v.open || v.refused > 0u || v.waitingPlace >= 0); }();
    const float step = std::min(0.1f, ImGui::GetIO().DeltaTime) / 0.12f;
    g_shown = std::clamp(g_shown + (wanted ? step : -step), 0.0f, 1.0f);
    const float ease = g_shown * g_shown * (3.0f - 2.0f * g_shown);
    if (ease <= 0.0f)
        return;
    // The picture inside the window, then its 4:3 middle, where the battle's own boxes are.
    const float aspect = ps2_host_display::aspect();
    const float w = std::min(width, height * aspect), h = w / aspect, left = (width - w) * 0.5f, top = (height - h) * 0.5f;
    const float middle = std::min(w, h * 4.0f / 3.0f), x0 = left + (w - middle) * 0.5f;
    if (g_last.open) // the world stands still: a veil over it, the party's boxes stay bright
    {
        const ImU32 veil = IM_COL32(8, 10, 26, static_cast<int>(95.0f * ease)), none = IM_COL32(8, 10, 26, 0);
        list.AddRectFilled(ImVec2(left, top), ImVec2(left + w, top + h * 0.70f), veil);
        list.AddRectFilledMultiColor(ImVec2(left, top + h * 0.70f), ImVec2(left + w, top + h * 0.82f), veil, veil, none, none);
    }
    int count = 0;
    for (const Member &m : g_last.reserve)
        count += m.id != 0u;
    if (count == 0)
        return;
    const float cardH = h * 0.125f, cardW = cardH * 2.25f, gap = cardH * 0.25f;
    const bool third = g_last.reserve[2].id != 0u; // down: in the middle, when there is one
    const float across = third ? 3.0f : 2.0f;
    float x = left + (w - (cardW * across + gap * (across - 1.0f))) * 0.5f;
    const float y = top + h * 0.625f + (1.0f - ease) * h * 0.03f;
    for (int place : {0, 2, 1}) // as the d-pad lies: left, down, right
    {
        if (place == 2 && !third)
            continue;
        if (const Member &m = g_last.reserve[static_cast<size_t>(place)]; m.id != 0u)
            card(list, {x, y, cardW, cardH, cardH * 0.16f}, m, g_last, place);
        x += cardW + gap;
    }
    // Over the box of the member who leaves.
    if (g_last.members > 1u)
    {
        const float bx = x0 + middle * (0.115f + 0.2375f * static_cast<float>(g_last.slot) + 0.07f), by = top + h * 0.795f, s = h * 0.014f;
        list.AddTriangleFilled(ImVec2(bx - s * 1.2f, by - s * 1.4f), ImVec2(bx + s * 1.2f, by - s * 1.4f), ImVec2(bx, by), kShadow);
        list.AddTriangleFilled(ImVec2(bx - s, by - s * 1.3f), ImVec2(bx + s, by - s * 1.3f), ImVec2(bx, by - s * 0.15f), IM_COL32(255, 210, 70, 255));
    }
}
} // namespace

void installUi() { host_ui::addLayer({&shows, &draw}); }
} // namespace toa::battle_roster
