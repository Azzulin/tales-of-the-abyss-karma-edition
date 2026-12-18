#pragma once
#include <cstdint>
#include <vector>

struct ImDrawList;

// The SDL3 host window's ImGui layer (host_ui.cpp, n3 S5b): registers its hooks with the runtime
// (ps2_host_ui.h hostUiSetHooks). Called once before PS2Runtime::initialize.
void toaHostUiInstall();

namespace toa::host_ui
{
// What the port draws over the game's picture: a layer is asked each frame whether it shows something (nothing costs nothing),
// then draws in window pixels with ImGui's primitives. Main thread.
struct Layer
{
    bool (*shows)();
    void (*draw)(ImDrawList &list, float width, float height);
};
void addLayer(const Layer &layer);
// A picture for ImDrawList::AddImage, kept until the program ends. RGBA8 rows, straight alpha. Main thread, from a layer's draw.
uint64_t image(uint32_t width, uint32_t height, std::vector<uint8_t> rgba);
} // namespace toa::host_ui
