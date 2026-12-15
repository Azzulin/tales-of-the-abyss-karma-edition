// CPU-drawn "Port settings" panel (in-game overlay). Pure software raster: rounded shapes with analytic anti-aliasing
// plus Roboto Regular text through stb_truetype. Output is straight-alpha RGBA8 in sRGB space (R in byte 0); pixels
// outside the panel's rounded rect have alpha 0. Deterministic: the same model and area size give the same bytes.
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace toa::overlay {

struct PanelRow {
    std::string label, hint;          // hint = small second line, may be empty
    std::vector<std::string> options; // segmented choices; empty when toggle
    bool toggle = false;              // switch row: value 0/1
    int value = 0;                    // selected option index or switch state
    bool nextStart = false;           // shows the "NEXT START" tag after the label
    bool disabled = false;            // greyed; note says why
    std::string note;                 // e.g. "Native renderer only" (shown in place of hint when set)
};

struct PanelModel {
    std::string kicker = "F1  \xC2\xB7  or hold SELECT + START";
    std::string title = "Port settings";
    std::string subtitle = "The game is paused while this is open.";
    std::vector<PanelRow> rows;
    int dividerBefore = -1; // draw the divider line before this row index (-1 none)
    int selected = 0;
    std::string status; // right side of the footer, e.g. "saved to toa.ini" or "Pausing\xE2\x80\xA6"
};

struct PanelImage {
    uint32_t x = 0, y = 0, width = 0, height = 0;
    std::shared_ptr<const std::vector<uint8_t>> rgba;
};

// The panel at the present area's pixel size: layout in 1080p units scaled by areaHeight/1080 (clamped so the panel
// fits the area; width capped to the area; on ultra-wide the panel stays at its 1080p-relative size on the left like
// the mockup). x,y = where it goes in the area. Empty image (width 0) when the area is too small (< 320x240) or on
// failure; never throws.
PanelImage renderPanel(const PanelModel &model, uint32_t areaWidth, uint32_t areaHeight);

} // namespace toa::overlay
