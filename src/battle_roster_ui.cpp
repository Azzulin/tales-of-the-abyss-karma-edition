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

// ---- "Mirror Resonance": two waves of light, one warm and one cold, cross the field through Luke out of tune with each other. As they
// come into tune they grow and meet; when they are one wave there is a flash, and rings run out from where Asch now stands.
Resonance g_tune;          // the change as last seen, kept while its light fades
float g_light = 0.0f;      // 1 while it is shown, then down to 0
float g_turn = 0.0f;       // the waves' own clock, in seconds
constexpr float kPi = 3.14159265f;

float smooth(float t) { t = std::clamp(t, 0.0f, 1.0f); return t * t * (3.0f - 2.0f * t); }
ImU32 tone(float r, float g, float b, float a) { return ImGui::ColorConvertFloat4ToU32(ImVec4(r, g, b, std::clamp(a, 0.0f, 1.0f))); }

// Soft to its edge: rings whose colours the GPU blends, so no step shows.
void glow(ImDrawList &list, ImVec2 c, float radius, float r, float g, float b, float alpha)
{
    if (radius < 1.0f || alpha <= 0.004f)
        return;
    constexpr int kRings = 10, kSides = 48;
    const ImVec2 uv = ImGui::GetFontTexUvWhitePixel();
    list.PrimReserve(kRings * kSides * 6, (kRings + 1) * (kSides + 1));
    const unsigned first = list._VtxCurrentIdx;
    for (int i = 0; i <= kRings; ++i)
    {
        const float t = static_cast<float>(i) / kRings, fall = (1.0f - t * t) * (1.0f - t * t);
        const ImU32 colour = tone(r, g, b, alpha * fall);
        for (int k = 0; k <= kSides; ++k)
        {
            const float angle = 2.0f * kPi * static_cast<float>(k) / kSides;
            list.PrimWriteVtx(ImVec2(c.x + std::cos(angle) * radius * t, c.y + std::sin(angle) * radius * t), uv, colour);
        }
    }
    for (unsigned i = 0; i < kRings; ++i)
        for (unsigned k = 0; k < kSides; ++k)
        {
            const unsigned a = first + i * (kSides + 1) + k, d = a + kSides + 1;
            for (unsigned v : {a, a + 1, d + 1, a, d + 1, d})
                list.PrimWriteIdx(static_cast<ImDrawIdx>(v));
        }
}

// Thin beams out of the middle, fading along their length.
void beams(ImDrawList &list, ImVec2 c, float reach, float turn, float alpha)
{
    const ImVec2 uv = ImGui::GetFontTexUvWhitePixel();
    for (int i = 0; i < 18 && alpha > 0.004f; ++i)
    {
        const float seed = std::fmod(static_cast<float>(i) * 0.61803f, 1.0f), angle = 2.0f * kPi * static_cast<float>(i) / 18.0f + turn * (i % 2 ? 0.5f : -0.35f);
        const float half = 0.012f + 0.022f * seed, far = reach * (0.55f + 0.45f * std::fmod(seed * 7.0f, 1.0f));
        const ImU32 inner = tone(1.0f, 0.97f, 0.90f, alpha), outer = i % 2 ? tone(1.0f, 0.66f, 0.28f, 0.0f) : tone(0.35f, 0.82f, 0.95f, 0.0f);
        list.PrimReserve(3, 3);
        const ImDrawIdx first = static_cast<ImDrawIdx>(list._VtxCurrentIdx);
        for (int v = 0; v < 3; ++v)
            list.PrimWriteIdx(static_cast<ImDrawIdx>(first + v));
        list.PrimWriteVtx(c, uv, inner);
        list.PrimWriteVtx(ImVec2(c.x + std::cos(angle - half) * far, c.y + std::sin(angle - half) * far), uv, outer);
        list.PrimWriteVtx(ImVec2(c.x + std::cos(angle + half) * far, c.y + std::sin(angle + half) * far), uv, outer);
    }
}

bool resonanceShows()
{
    const View v = view();
    if (const Resonance scene = sceneLight(); scene.shown)
        g_tune = scene;
    else if (v.resonance.shown)
        g_tune = v.resonance;
    else
        g_tune.shown = false, g_tune.slot = v.fight ? v.resonance.slot : -1, g_tune.left = v.resonance.left;
    return g_tune.shown || g_light > 0.0f || g_tune.slot >= 0;
}

void resonanceDraw(ImDrawList &list, float width, float height)
{
    const float step = std::min(0.05f, ImGui::GetIO().DeltaTime);
    g_light = g_tune.shown ? 1.0f : std::max(0.0f, g_light - step / 0.25f);
    const float aspect = ps2_host_display::aspect();
    const float w = std::min(width, height * aspect), h = w / aspect, left = (width - w) * 0.5f, top = (height - h) * 0.5f, u = h / 1080.0f;
    list.PushClipRect(ImVec2(left, top), ImVec2(left + w, top + h), true);
    if (g_tune.slot >= 0 && !g_tune.shown) // over the box of his slot: how long Asch stays
    {
        const float middle = std::min(w, h * 4.0f / 3.0f), x0 = left + (w - middle) * 0.5f;
        const float bw = middle * 0.15f, bx = x0 + middle * (0.115f + 0.2375f * static_cast<float>(g_tune.slot)), by = top + h * 0.782f, bh = 7.0f * u;
        const float pulse = g_tune.left < 0.17f ? 0.6f + 0.4f * std::sin(static_cast<float>(ImGui::GetTime()) * 10.0f) : 1.0f;
        list.AddRectFilled(ImVec2(bx - 2.0f * u, by - 2.0f * u), ImVec2(bx + bw + 2.0f * u, by + bh + 2.0f * u), kGroove, 3.0f * u);
        list.AddRectFilledMultiColor(ImVec2(bx, by), ImVec2(bx + bw * g_tune.left, by + bh), tone(1.0f, 0.72f, 0.30f, pulse), tone(0.45f, 0.85f, 0.95f, pulse),
                                     tone(0.30f, 0.65f, 0.85f, pulse), tone(0.90f, 0.50f, 0.18f, pulse));
    }
    if (g_light > 0.0f)
    {
        const float *m = g_tune.camera, *at = g_tune.at;
        const float z = at[0] * m[2] + at[1] * m[6] + at[2] * m[10] + m[14];
        float sx = 0.5f, sy = 0.5f;
        if (z > 1e-3f)
        {
            sx = std::clamp((at[0] * m[0] + at[1] * m[4] + at[2] * m[8] + m[12]) / z, 0.0f, 1.0f);
            sy = std::clamp((at[0] * m[1] + at[1] * m[5] + at[2] * m[9] + m[13]) / z, 0.0f, 1.0f);
        }
        const ImVec2 c(left + sx * w, top + sy * h);
        const float in = smooth(g_tune.gather * 4.0f), tune = smooth(g_tune.gather), out = g_tune.emerge;
        const float alive = g_light * in * (1.0f - smooth(out * 2.2f)); // the waves
        g_turn += step * (1.0f + 2.5f * tune);
        // The waves: the gap between them, in pitch and in phase, closes with the tuning.
        constexpr int kPoints = 120;
        for (int pass = 0; pass < 3 && alive > 0.004f; ++pass) // wide and faint, then thin and bright
            for (int wave = 0; wave < 2; ++wave)
            {
                const float side = wave == 0 ? 1.0f : -1.0f, gap = 1.0f - tune;
                std::array<ImVec2, kPoints> line;
                for (int i = 0; i < kPoints; ++i)
                {
                    const float x = static_cast<float>(i) / (kPoints - 1), d = x - sx;
                    const float pitch = 17.0f + side * 7.0f * gap, lift = std::exp(-d * d * 9.0f);
                    const float swing = std::sin(d * pitch * 2.0f + g_turn * 7.0f * (1.0f + side * 0.35f * gap) + side * 1.4f * gap);
                    line[i] = ImVec2(left + x * w, c.y + swing * lift * h * (0.06f + 0.19f * tune));
                }
                const float white = 0.55f * tune * tune + (pass == 2 ? 0.25f : 0.0f);
                const float r = wave == 0 ? 1.0f : 0.28f, g = wave == 0 ? 0.62f : 0.80f, b = wave == 0 ? 0.22f : 0.95f;
                const float thick = (pass == 0 ? 46.0f : pass == 1 ? 17.0f : 5.0f) * u * (0.7f + 0.6f * tune), a = pass == 0 ? 0.13f : pass == 1 ? 0.30f : 0.95f;
                list.AddPolyline(line.data(), kPoints, tone(r + (1.0f - r) * white, g + (1.0f - g) * white, b + (1.0f - b) * white, a * alive), 0, thick);
            }
        // What gathers: motes drawn in along spirals, and the light in the middle.
        if (out <= 0.0f)
            for (int i = 0; i < 46; ++i)
            {
                const float seed = static_cast<float>(i) * 0.61803f, t = std::fmod(seed + g_tune.gather * 2.2f, 1.0f), far = (1.0f - t) * (1.0f - t);
                const float angle = seed * 2.0f * kPi * 5.0f + t * 3.2f * (i % 2 ? 1.0f : -1.0f), reach = h * (0.04f + 0.50f * far);
                const ImVec2 p(c.x + std::cos(angle) * reach, c.y + std::sin(angle) * reach * 0.62f);
                const float size = (2.0f + 3.5f * t) * u, a = g_light * in * std::sin(t * kPi);
                list.AddCircleFilled(p, size * 2.4f, i % 2 ? tone(1.0f, 0.65f, 0.25f, a * 0.25f) : tone(0.35f, 0.82f, 0.95f, a * 0.25f), 12);
                list.AddCircleFilled(p, size, tone(1.0f, 0.97f, 0.90f, a), 12);
            }
        glow(list, c, h * (0.05f + 0.30f * tune * tune) * (1.0f + 0.9f * out), 1.0f, 0.93f, 0.78f, g_light * (0.10f + 0.80f * tune * tune) * (1.0f - smooth(out * 1.5f)));
        beams(list, c, h * 0.95f, g_turn, g_light * 0.75f * smooth((g_tune.gather - 0.45f) / 0.5f) * (1.0f - smooth(out * 1.6f)));
        // The flash the two change places in, and the rings after it.
        const float flash = out > 0.0f ? 1.0f - smooth(out / 0.45f) : smooth((g_tune.gather - 0.86f) / 0.14f);
        list.AddRectFilled(ImVec2(left, top), ImVec2(left + w, top + h), tone(1.0f, 0.98f, 0.93f, flash * g_light));
        if (out > 0.0f)
            for (int i = 0; i < 4; ++i)
            {
                const float t = out * 1.25f - 0.11f * static_cast<float>(i);
                if (t <= 0.0f || t >= 1.0f)
                    continue;
                const float radius = h * 0.85f * (1.0f - (1.0f - t) * (1.0f - t)), a = (1.0f - t) * g_light;
                const ImVec2 size(radius, radius * 0.42f);
                list.AddEllipse(c, size, i % 2 ? tone(0.40f, 0.82f, 0.95f, a * 0.30f) : tone(1.0f, 0.68f, 0.30f, a * 0.30f), 0.0f, 72, 26.0f * u * (1.0f - t) + 2.0f);
                list.AddEllipse(c, size, tone(1.0f, 0.96f, 0.88f, a * 0.9f), 0.0f, 72, 3.0f * u);
            }
        // The arte's name, as it begins.
        const float name = g_light * in * (1.0f - smooth((g_tune.gather - 0.72f) / 0.2f));
        if (g_tune.named && out <= 0.0f && name > 0.01f)
        {
            const char *what = "Mirror Resonance";
            const float size = 44.0f * u, y = top + h * 0.19f, cx = left + w * 0.5f, half = 300.0f * u;
            const ImU32 band = tone(0.05f, 0.04f, 0.09f, 0.62f * name), none = tone(0.05f, 0.04f, 0.09f, 0.0f);
            list.AddRectFilledMultiColor(ImVec2(cx - half, y), ImVec2(cx, y + size * 1.5f), none, band, band, none);
            list.AddRectFilledMultiColor(ImVec2(cx, y), ImVec2(cx + half, y + size * 1.5f), band, none, none, band);
            text(list, size, ImVec2(cx, y + size * 0.22f), tone(0.97f, 0.95f, 0.86f, name), what, 0.5f);
        }
    }
    list.PopClipRect();
}
} // namespace

void installUi()
{
    host_ui::addLayer({&shows, &draw});
    host_ui::addLayer({&resonanceShows, &resonanceDraw});
}
} // namespace toa::battle_roster
