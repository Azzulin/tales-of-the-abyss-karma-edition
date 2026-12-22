#pragma once
#include <algorithm>
#include <filesystem>
#include <string>

#include <SDL3/SDL.h>
#include "imgui.h"
#include "runtime/ps2_display_options.h"

// What the port's own screens over the game share: the journal's colours, its letters and the place of the picture. Main thread.
namespace toa::ui_kit
{
inline constexpr ImU32 kGold = IM_COL32(255, 208, 84, 255), kGoldDark = IM_COL32(150, 92, 20, 255), kInk = IM_COL32(64, 42, 22, 255), kInkSoft = IM_COL32(112, 82, 50, 255);
inline constexpr ImU32 kCream = IM_COL32(252, 246, 224, 255), kPaper = IM_COL32(238, 225, 188, 252), kPaperDark = IM_COL32(214, 194, 146, 255),
                kFrame = IM_COL32(98, 64, 28, 255), kShadow = IM_COL32(24, 14, 6, 200), kGreen = IM_COL32(52, 96, 58, 255);
inline constexpr ImU32 kTeal = IM_COL32(96, 206, 198, 255), kTealDark = IM_COL32(18, 84, 92, 255), kRed = IM_COL32(150, 40, 30, 255);

inline ImU32 fade(ImU32 c, float a) { return (c & ~IM_COL32_A_MASK) | (static_cast<ImU32>(static_cast<float>(c >> IM_COL32_A_SHIFT) * std::clamp(a, 0.0f, 1.0f)) << IM_COL32_A_SHIFT); }

inline ImFont *font()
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
inline ImVec2 sizeOf(const std::string &s, float size, float wrap = 0.0f) { return font()->CalcTextSizeA(size, FLT_MAX, wrap, s.c_str()); }
inline void text(ImDrawList &list, float size, ImVec2 at, ImU32 colour, const std::string &s, bool shadow, float wrap = 0.0f)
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
inline Picture picture(float width, float height)
{
    const float aspect = ps2_host_display::aspect();
    const float w = std::min(width, height * aspect), h = w / aspect;
    return {(width - w) * 0.5f, (height - h) * 0.5f, w, h};
}

// Cut at a letter's end, with dots, to fit.
inline std::string shortened(const std::string &s, float size, float space)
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

inline void diamond(ImDrawList &list, ImVec2 c, float r, float a)
{
    list.AddNgonFilled(ImVec2(c.x + r * 0.12f, c.y + r * 0.16f), r * 1.28f, fade(IM_COL32(0, 0, 0, 120), a), 4);
    list.AddNgonFilled(c, r * 1.25f, fade(kFrame, a), 4);
    list.AddNgonFilled(c, r, fade(kGold, a), 4);
    list.AddNgonFilled(c, r * 0.5f, fade(kCream, a), 4);
}
} // namespace toa::ui_kit
