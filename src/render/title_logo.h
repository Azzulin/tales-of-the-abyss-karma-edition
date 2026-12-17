#pragma once
// The Karma Edition title's logo (src/title_scene.cpp): a replacement in PCSX2's format that the native renderer's pack
// index holds apart from the player's pack (TOA_TITLE_LOGO_PACK, texpack::Index::scanOverride) and looks up first, only
// while this is on. Any thread; it applies to textures looked up after the change (the title loads its logo again).
#include <atomic>

namespace toa::render
{
    inline std::atomic<bool> g_titleLogo{false};
    inline void setTitleLogo(bool on) { g_titleLogo.store(on, std::memory_order_relaxed); }
    inline bool titleLogo() { return g_titleLogo.load(std::memory_order_relaxed); }
} // namespace toa::render
