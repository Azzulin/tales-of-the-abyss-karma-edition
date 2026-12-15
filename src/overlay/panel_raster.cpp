// CPU-drawn "Port settings" panel, see panel_raster.h. Layout follows the overlay mockup (1280x720 CSS frame, here in
// 1080p units = CSS px x 1.5) with one font, Roboto Regular. Shapes are analytic signed-distance coverage; text is
// stb_truetype (static copy, no clash with ImGui's). All blending is done in sRGB space like a browser composites CSS,
// text coverage gets a fixed gamma lift so the light-on-dark Regular weight does not look thin.
#include "panel_raster.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <new>
#include <unordered_map>

#include "roboto_ttf.h"

#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Weverything"
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wcast-qual"
#pragma GCC diagnostic ignored "-Wimplicit-fallthrough"
#elif defined(_MSC_VER)
#pragma warning(push, 0)
#endif
#include "imstb_truetype.h"
#if defined(__clang__)
#pragma clang diagnostic pop
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#elif defined(_MSC_VER)
#pragma warning(pop)
#endif

namespace toa::overlay {
namespace {

// ---- colours (M3 dark scheme of the mockup) ----
struct Rgb {
    uint8_t r, g, b;
};
constexpr Rgb hex(uint32_t v) { return {uint8_t(v >> 16), uint8_t(v >> 8), uint8_t(v)}; }
constexpr Rgb kPrimary = hex(0x82d5cc), kOnPrimary = hex(0x003733), kPrimaryC = hex(0x00504b), kOnPrimaryC = hex(0x9ef2e8);
constexpr Rgb kOn = hex(0xe7e0f0), kOnVar = hex(0xcbc3d6), kContainer = hex(0x201e2d), kContainerHighest = hex(0x363343);
constexpr Rgb kOutline = hex(0x958ea0), kOutlineVar = hex(0x4a4556), kTertiary = hex(0xd6aa54), kTagBg = hex(0x5b4300);
constexpr Rgb kTagText = hex(0xffdea3), kCircle = hex(0xffb598);
constexpr Rgb kSelHint = hex(0xbfe9e3), kSelPill = hex(0x0f3b37), kSelPillOnText = hex(0x00201e);

Rgb mix(Rgb a, Rgb b, float t) {
    auto m = [t](uint8_t x, uint8_t y) { return uint8_t(std::lround(x + (y - x) * t)); };
    return {m(a.r, b.r), m(a.g, b.g), m(a.b, b.b)};
}

// ---- layout in 1080p units ----
constexpr float kPanelX = 60, kMarginY = 54, kPanelW = 900, kRadius = 36, kPadX = 42, kPadTop = 42, kPadBottom = 30;
constexpr float kInset = 3; // the mockup's inset top line (box-shadow 0 2px 0 inset)
constexpr float kKickerSize = 19.5f, kKickerH = 36, kKickerPadX = 12, kKickerRadius = 9;
constexpr float kTitleSize = 52, kTitleBase = 154, kSubSize = 21, kSubBase = 194, kRowsTop = 226;
constexpr float kRowOut = 21, kRowRadius = 21, kLabelSize = 24, kHintSize = 18.75f;
constexpr float kRowTwoLine = 99, kRowSeg = 82, kRowSwitch = 75, kLabelBase2 = 40, kHintBase2 = 73;
constexpr float kPillH = 48, kPillSize = 20.25f, kPillPad = 16.5f, kPillGap = 4.5f;
constexpr float kTagSize = 16.5f, kTagH = 31, kTagPad = 10.5f, kTagRadius = 9, kTagGap = 15, kTagTrack = 0.5f;
constexpr float kSwW = 69, kSwH = 42, kSwKnob = 15, kSwBorder = 3;
constexpr float kDivGap = 9, kLine = 1.5f;
constexpr float kFootGap = 24, kFootPadTop = 18, kFootItem = 36, kFootSize = 20.25f, kFootItemGap = 27, kStatusSize = 18;

float rowHeight(const PanelRow &r) {
    bool twoLine = !r.hint.empty() || !r.note.empty();
    if (twoLine)
        return kRowTwoLine;
    return r.toggle ? kRowSwitch : kRowSeg;
}

// ---- font ----
struct Font {
    stbtt_fontinfo info{};
    bool ok = false;
    float capUnits = 1456; // height of 'H' in font units
    int unitsPerEm = 2048;
    uint8_t lut[256]{};    // text coverage lift
};

const Font &font() {
    static const Font f = [] {
        Font r;
        for (int i = 0; i < 256; ++i)
            r.lut[i] = uint8_t(std::lround(255.0 * std::pow(i / 255.0, 0.8)));
        if (!stbtt_InitFont(&r.info, kRobotoTtf, 0))
            return r;
        int x0, y0, x1, y1;
        if (stbtt_GetCodepointBox(&r.info, 'H', &x0, &y0, &x1, &y1))
            r.capUnits = float(y1);
        r.unitsPerEm = ttUSHORT(r.info.data + r.info.head + 18);
        r.ok = r.unitsPerEm > 0 && stbtt_FindGlyphIndex(&r.info, 'A') != 0;
        return r;
    }();
    return f;
}

// UTF-8 to code points; malformed bytes become '?'.
std::vector<uint32_t> decode(const std::string &s) {
    std::vector<uint32_t> out;
    out.reserve(s.size());
    size_t i = 0, n = s.size();
    while (i < n) {
        uint8_t c = uint8_t(s[i]);
        uint32_t cp = '?';
        size_t len = 1;
        if (c < 0x80) {
            cp = c;
        } else if ((c & 0xE0) == 0xC0) {
            len = 2;
        } else if ((c & 0xF0) == 0xE0) {
            len = 3;
        } else if ((c & 0xF8) == 0xF0) {
            len = 4;
        }
        if (len > 1) {
            if (i + len > n) {
                len = 1;
            } else {
                uint32_t v = c & (0x7F >> len);
                bool good = true;
                for (size_t k = 1; k < len; ++k) {
                    uint8_t cc = uint8_t(s[i + k]);
                    if ((cc & 0xC0) != 0x80) {
                        good = false;
                        break;
                    }
                    v = (v << 6) | (cc & 0x3F);
                }
                if (good)
                    cp = v;
                else
                    len = 1;
            }
        }
        out.push_back(cp);
        i += len;
    }
    return out;
}

// ---- canvas ----
struct Glyph {
    int x0 = 0, y0 = 0, w = 0, h = 0;
    std::vector<uint8_t> bmp;
};

struct Canvas {
    int w = 0, h = 0;
    std::vector<uint8_t> px; // RGBA
    std::unordered_map<uint64_t, Glyph> glyphs;

    void blend(int x, int y, Rgb c, int a) {
        uint8_t *p = &px[(size_t(y) * size_t(w) + size_t(x)) * 4];
        if (a >= 255) {
            p[0] = c.r, p[1] = c.g, p[2] = c.b;
            return;
        }
        int ia = 255 - a;
        p[0] = uint8_t((p[0] * ia + c.r * a + 127) / 255);
        p[1] = uint8_t((p[1] * ia + c.g * a + 127) / 255);
        p[2] = uint8_t((p[2] * ia + c.b * a + 127) / 255);
    }
};

int toA(float cov) { return cov <= 0 ? 0 : cov >= 1 ? 255 : int(cov * 255.0f + 0.5f); }
float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

// Signed distance to a rounded box (centre cx,cy, half size hw,hh, corner r).
float sdRoundBox(float px, float py, float cx, float cy, float hw, float hh, float r) {
    float qx = std::fabs(px - cx) - (hw - r), qy = std::fabs(py - cy) - (hh - r);
    float ox = std::max(qx, 0.0f), oy = std::max(qy, 0.0f);
    return std::sqrt(ox * ox + oy * oy) + std::min(std::max(qx, qy), 0.0f) - r;
}

struct Box {
    float x0, y0, x1, y1;
};

// Fill a rounded rect; rows of the straight middle band only evaluate their edge pixels.
void fillRRect(Canvas &cv, Box b, float r, Rgb c, float opacity = 1) {
    float hw = (b.x1 - b.x0) * 0.5f, hh = (b.y1 - b.y0) * 0.5f;
    if (hw <= 0 || hh <= 0)
        return;
    r = std::clamp(r, 0.5f, std::min(hw, hh));
    float cx = (b.x0 + b.x1) * 0.5f, cy = (b.y0 + b.y1) * 0.5f;
    int ix0 = std::max(0, int(std::floor(b.x0))), ix1 = std::min(cv.w, int(std::ceil(b.x1)));
    int iy0 = std::max(0, int(std::floor(b.y0))), iy1 = std::min(cv.h, int(std::ceil(b.y1)));
    int full = toA(opacity);
    for (int y = iy0; y < iy1; ++y) {
        float py = y + 0.5f;
        if (std::fabs(py - cy) <= hh - r) {
            // Middle band: coverage depends on x only, full inside |px - cx| <= hw - 0.5.
            for (int x = ix0; x < ix1; ++x) {
                float dx = std::fabs(x + 0.5f - cx);
                if (dx <= hw - 0.5f) {
                    int xe = std::min(ix1, int(std::floor(cx + hw - 0.5f - 0.5f)) + 1);
                    for (; x < xe; ++x)
                        cv.blend(x, y, c, full);
                    --x;
                    continue;
                }
                int a = toA(clamp01(0.5f + hw - dx) * opacity);
                if (a)
                    cv.blend(x, y, c, a);
            }
        } else {
            for (int x = ix0; x < ix1; ++x) {
                int a = toA(clamp01(0.5f - sdRoundBox(x + 0.5f, py, cx, cy, hw, hh, r)) * opacity);
                if (a)
                    cv.blend(x, y, c, a);
            }
        }
    }
}

// Stroke inside the rounded rect's edge, width sw.
void strokeRRect(Canvas &cv, Box b, float r, float sw, Rgb c) {
    float hw = (b.x1 - b.x0) * 0.5f, hh = (b.y1 - b.y0) * 0.5f;
    if (hw <= 0 || hh <= 0)
        return;
    r = std::clamp(r, 0.5f, std::min(hw, hh));
    float cx = (b.x0 + b.x1) * 0.5f, cy = (b.y0 + b.y1) * 0.5f;
    float ihw = std::max(hw - sw, 0.0f), ihh = std::max(hh - sw, 0.0f), ir = std::max(r - sw, 0.0f);
    int ix0 = std::max(0, int(std::floor(b.x0))), ix1 = std::min(cv.w, int(std::ceil(b.x1)));
    int iy0 = std::max(0, int(std::floor(b.y0))), iy1 = std::min(cv.h, int(std::ceil(b.y1)));
    for (int y = iy0; y < iy1; ++y)
        for (int x = ix0; x < ix1; ++x) {
            float px = x + 0.5f, py = y + 0.5f;
            float outer = clamp01(0.5f - sdRoundBox(px, py, cx, cy, hw, hh, r));
            float inner = (ihw > 0 && ihh > 0) ? clamp01(0.5f - sdRoundBox(px, py, cx, cy, ihw, ihh, std::max(ir, 0.01f))) : 0;
            int a = toA(outer - inner);
            if (a)
                cv.blend(x, y, c, a);
        }
}

void fillCircle(Canvas &cv, float cx, float cy, float rad, Rgb c) { fillRRect(cv, {cx - rad, cy - rad, cx + rad, cy + rad}, rad, c); }

void strokeCircle(Canvas &cv, float cx, float cy, float rad, float sw, Rgb c) {
    int ix0 = std::max(0, int(std::floor(cx - rad - 1))), ix1 = std::min(cv.w, int(std::ceil(cx + rad + 1)));
    int iy0 = std::max(0, int(std::floor(cy - rad - 1))), iy1 = std::min(cv.h, int(std::ceil(cy + rad + 1)));
    float mid = rad - sw * 0.5f;
    for (int y = iy0; y < iy1; ++y)
        for (int x = ix0; x < ix1; ++x) {
            float d = std::fabs(std::hypot(x + 0.5f - cx, y + 0.5f - cy) - mid) - sw * 0.5f;
            int a = toA(clamp01(0.5f - d));
            if (a)
                cv.blend(x, y, c, a);
        }
}

// Thick line with round caps.
void capsule(Canvas &cv, float ax, float ay, float bx, float by, float hw, Rgb c) {
    int ix0 = std::max(0, int(std::floor(std::min(ax, bx) - hw - 1))), ix1 = std::min(cv.w, int(std::ceil(std::max(ax, bx) + hw + 1)));
    int iy0 = std::max(0, int(std::floor(std::min(ay, by) - hw - 1))), iy1 = std::min(cv.h, int(std::ceil(std::max(ay, by) + hw + 1)));
    float dx = bx - ax, dy = by - ay, len2 = dx * dx + dy * dy;
    for (int y = iy0; y < iy1; ++y)
        for (int x = ix0; x < ix1; ++x) {
            float px = x + 0.5f - ax, py = y + 0.5f - ay;
            float t = len2 > 0 ? std::clamp((px * dx + py * dy) / len2, 0.0f, 1.0f) : 0;
            float d = std::hypot(px - t * dx, py - t * dy) - hw;
            int a = toA(clamp01(0.5f - d));
            if (a)
                cv.blend(x, y, c, a);
        }
}

// Filled convex triangle (counter-clockwise or clockwise), edge-distance coverage.
void triangle(Canvas &cv, const float (&p)[6], Rgb c) {
    float area = (p[2] - p[0]) * (p[5] - p[1]) - (p[3] - p[1]) * (p[4] - p[0]);
    float sgn = area > 0 ? 1.0f : -1.0f;
    float minx = std::min({p[0], p[2], p[4]}), maxx = std::max({p[0], p[2], p[4]});
    float miny = std::min({p[1], p[3], p[5]}), maxy = std::max({p[1], p[3], p[5]});
    int ix0 = std::max(0, int(std::floor(minx - 1))), ix1 = std::min(cv.w, int(std::ceil(maxx + 1)));
    int iy0 = std::max(0, int(std::floor(miny - 1))), iy1 = std::min(cv.h, int(std::ceil(maxy + 1)));
    for (int y = iy0; y < iy1; ++y)
        for (int x = ix0; x < ix1; ++x) {
            float px = x + 0.5f, py = y + 0.5f, d = -1e9f;
            for (int e = 0; e < 3; ++e) {
                float ax = p[e * 2], ay = p[e * 2 + 1], bx = p[(e * 2 + 2) % 6], by = p[(e * 2 + 3) % 6];
                float ex = bx - ax, ey = by - ay, len = std::hypot(ex, ey);
                if (len <= 0)
                    continue;
                // outward distance: positive outside this edge
                float dist = -sgn * (ex * (py - ay) - ey * (px - ax)) / len;
                d = std::max(d, dist);
            }
            int a = toA(clamp01(0.5f - d));
            if (a)
                cv.blend(x, y, c, a);
        }
}

// ---- text ----
struct TextStyle {
    float size;          // CSS font-size in px (em size)
    float tracking = 0;  // extra advance per glyph, px
};

float textWidth(const std::vector<uint32_t> &cps, TextStyle st) {
    const Font &f = font();
    float scale = st.size / float(f.unitsPerEm), pen = 0;
    int prev = 0;
    for (size_t i = 0; i < cps.size(); ++i) {
        int g = stbtt_FindGlyphIndex(&f.info, int(cps[i]));
        if (!g)
            g = stbtt_FindGlyphIndex(&f.info, '?');
        if (prev)
            pen += float(stbtt_GetGlyphKernAdvance(&f.info, prev, g)) * scale;
        int adv, lsb;
        stbtt_GetGlyphHMetrics(&f.info, g, &adv, &lsb);
        pen += float(adv) * scale + (i + 1 < cps.size() ? st.tracking : 0);
        prev = g;
    }
    return pen;
}

float capHeight(float size) { return font().capUnits * size / float(font().unitsPerEm); }

const Glyph &glyph(Canvas &cv, int g, float size, int sub) {
    uint32_t sizeBits;
    std::memcpy(&sizeBits, &size, 4);
    uint64_t key = (uint64_t(sizeBits) << 32) | (uint64_t(uint32_t(g)) << 4) | uint64_t(sub);
    auto it = cv.glyphs.find(key);
    if (it != cv.glyphs.end())
        return it->second;
    const Font &f = font();
    float scale = size / float(f.unitsPerEm), shift = float(sub) * 0.25f;
    Glyph gl;
    int x0, y0, x1, y1;
    stbtt_GetGlyphBitmapBoxSubpixel(&f.info, g, scale, scale, shift, 0, &x0, &y0, &x1, &y1);
    gl.x0 = x0, gl.y0 = y0, gl.w = std::max(0, x1 - x0), gl.h = std::max(0, y1 - y0);
    if (gl.w > 0 && gl.h > 0) {
        gl.bmp.assign(size_t(gl.w) * size_t(gl.h), 0);
        stbtt_MakeGlyphBitmapSubpixel(&f.info, gl.bmp.data(), gl.w, gl.h, gl.w, scale, scale, shift, 0, g);
    }
    return cv.glyphs.emplace(key, std::move(gl)).first->second;
}

// Draws at pen x, baseline y (rounded to whole pixels); returns the end x.
float drawText(Canvas &cv, float x, float baseline, const std::vector<uint32_t> &cps, TextStyle st, Rgb c) {
    const Font &f = font();
    float scale = st.size / float(f.unitsPerEm), pen = x;
    int by = int(std::lround(baseline)), prev = 0;
    for (size_t i = 0; i < cps.size(); ++i) {
        int g = stbtt_FindGlyphIndex(&f.info, int(cps[i]));
        if (!g)
            g = stbtt_FindGlyphIndex(&f.info, '?');
        if (prev)
            pen += float(stbtt_GetGlyphKernAdvance(&f.info, prev, g)) * scale;
        float fl = std::floor(pen);
        int sub = int((pen - fl) * 4.0f + 0.5f), ix = int(fl);
        if (sub == 4)
            sub = 0, ++ix;
        const Glyph &gl = glyph(cv, g, st.size, sub);
        for (int yy = 0; yy < gl.h; ++yy) {
            int py = by + gl.y0 + yy;
            if (py < 0 || py >= cv.h)
                continue;
            const uint8_t *row = &gl.bmp[size_t(yy) * size_t(gl.w)];
            for (int xx = 0; xx < gl.w; ++xx) {
                int px = ix + gl.x0 + xx;
                if (row[xx] && px >= 0 && px < cv.w)
                    cv.blend(px, py, c, f.lut[row[xx]]);
            }
        }
        int adv, lsb;
        stbtt_GetGlyphHMetrics(&f.info, g, &adv, &lsb);
        pen += float(adv) * scale + st.tracking;
        prev = g;
    }
    return pen;
}

// Fit text into maxW: shrink the size down to minFactor, then cut with an ellipsis. Returns code points + style used.
std::vector<uint32_t> fitText(const std::string &s, TextStyle &st, float maxW, float minFactor = 0.8f) {
    std::vector<uint32_t> cps = decode(s);
    float w = textWidth(cps, st);
    if (w <= maxW || cps.empty())
        return cps;
    float factor = std::max(minFactor, maxW / w);
    st.size *= factor;
    st.tracking *= factor;
    if (textWidth(cps, st) <= maxW)
        return cps;
    while (!cps.empty()) {
        cps.pop_back();
        while (!cps.empty() && cps.back() == ' ')
            cps.pop_back();
        std::vector<uint32_t> t = cps;
        t.push_back(0x2026);
        if (textWidth(t, st) <= maxW)
            return t;
    }
    return {};
}

// ---- panel ----
float panelHeight(const PanelModel &m) {
    float y = kRowsTop;
    for (size_t i = 0; i < m.rows.size(); ++i) {
        if (int(i) == m.dividerBefore && i > 0)
            y += kDivGap * 2 + kLine;
        y += rowHeight(m.rows[i]);
    }
    return y + kFootGap + kLine + kFootPadTop + kFootItem + kPadBottom;
}

void drawArrow(Canvas &cv, float cx, float cy, float s, bool vertical, Rgb c) {
    float half = 8.5f * s, head = 5.5f * s, hwid = 4.5f * s, stroke = 1.0f * s;
    auto pt = [&](float along, float across, float &x, float &y) {
        x = vertical ? cx + across : cx + along;
        y = vertical ? cy + along : cy + across;
    };
    float ax, ay, bx, by;
    pt(-half + head * 0.6f, 0, ax, ay);
    pt(half - head * 0.6f, 0, bx, by);
    capsule(cv, ax, ay, bx, by, stroke, c);
    for (int end = -1; end <= 1; end += 2) {
        float t[6];
        pt(end * half, 0, t[0], t[1]);
        pt(end * (half - head), -hwid, t[2], t[3]);
        pt(end * (half - head), hwid, t[4], t[5]);
        triangle(cv, t, c);
    }
}

void drawSwitch(Canvas &cv, float right, float cy, float s, bool on, bool disabled, Rgb rowBg) {
    Box b{right - kSwW * s, cy - kSwH * 0.5f * s, right, cy + kSwH * 0.5f * s};
    float rad = kSwH * 0.5f * s;
    if (on) {
        Rgb track = disabled ? mix(rowBg, kOn, 0.22f) : kPrimary, knob = disabled ? mix(rowBg, kContainer, 0.6f) : kOnPrimary;
        fillRRect(cv, b, rad, track);
        fillCircle(cv, b.x1 - 21 * s, cy, kSwKnob * s, knob);
    } else {
        Rgb track = disabled ? mix(rowBg, kOn, 0.06f) : kContainerHighest;
        Rgb edge = disabled ? mix(rowBg, kOn, 0.22f) : kOutline;
        fillRRect(cv, b, rad, track);
        strokeRRect(cv, b, rad, kSwBorder * s, edge);
        fillCircle(cv, b.x0 + 24 * s, cy, kSwKnob * s, disabled ? mix(rowBg, kOn, 0.30f) : kOutline);
    }
}

void drawRow(Canvas &cv, const PanelRow &row, bool sel, float top, float h, float s, float panelW) {
    Rgb rowBg = sel ? kPrimaryC : kContainer;
    if (sel)
        fillRRect(cv, {(kPadX - kRowOut) * s, top, panelW - (kPadX - kRowOut) * s, top + h}, kRowRadius * s, kPrimaryC);
    float cy = top + h * 0.5f, right = panelW - kPadX * s, left = kPadX * s;
    float dim = row.disabled ? 0.38f : 1.0f;
    auto fg = [&](Rgb c) { return row.disabled ? mix(rowBg, kOn, dim) : c; };

    // Control on the right; its left edge bounds the label.
    float ctrlLeft = right;
    if (row.toggle) {
        drawSwitch(cv, right, cy, s, row.value != 0, row.disabled, rowBg);
        ctrlLeft = right - kSwW * s;
    } else if (!row.options.empty()) {
        float pillScale = 1;
        std::vector<std::vector<uint32_t>> labels;
        float total = 0;
        for (const std::string &o : row.options)
            labels.push_back(decode(o));
        auto groupW = [&](float k) {
            float w = 0;
            for (auto &l : labels)
                w += textWidth(l, {kPillSize * s * k}) + 2 * kPillPad * s * k;
            return w + kPillGap * s * k * float(labels.size() - 1);
        };
        total = groupW(1);
        float maxGroup = (kPanelW - 2 * kPadX) * 0.64f * s;
        if (total > maxGroup) {
            pillScale = std::max(0.6f, maxGroup / total);
            total = groupW(pillScale);
        }
        float x = right - total, ph = kPillH * s * pillScale;
        ctrlLeft = x;
        for (size_t i = 0; i < labels.size(); ++i) {
            TextStyle st{kPillSize * s * pillScale};
            float tw = textWidth(labels[i], st), pw = tw + 2 * kPillPad * s * pillScale;
            bool on = int(i) == row.value;
            Rgb bg, tx;
            if (row.disabled) {
                bg = mix(rowBg, kOn, on ? 0.20f : 0.08f);
                tx = mix(rowBg, kOn, on ? 0.50f : 0.38f);
            } else if (sel) {
                bg = on ? kOnPrimaryC : kSelPill;
                tx = on ? kSelPillOnText : kSelHint;
            } else {
                bg = on ? kPrimary : kContainerHighest;
                tx = on ? kOnPrimary : kOnVar;
            }
            fillRRect(cv, {x, cy - ph * 0.5f, x + pw, cy + ph * 0.5f}, ph * 0.5f, bg);
            drawText(cv, x + kPillPad * s * pillScale, cy + capHeight(st.size) * 0.5f, labels[i], st, tx);
            x += pw + kPillGap * s * pillScale;
        }
    }

    // Label (+ NEXT START tag), hint / note.
    float avail = std::max(0.0f, ctrlLeft - kRowOut * s - left);
    const std::string &second = row.note.empty() ? row.hint : row.note;
    bool twoLine = !second.empty();
    float labelBase = twoLine ? top + kLabelBase2 * s : cy + capHeight(kLabelSize * s) * 0.5f;
    TextStyle tagSt{kTagSize * s, kTagTrack * s};
    std::vector<uint32_t> tag = decode("NEXT START");
    float tagW = row.nextStart ? textWidth(tag, tagSt) + 2 * kTagPad * s : 0;
    float tagSpace = row.nextStart ? kTagGap * s + tagW : 0;
    TextStyle labSt{kLabelSize * s};
    std::vector<uint32_t> lab = fitText(row.label, labSt, std::max(0.0f, avail - tagSpace));
    float labEnd = drawText(cv, left, labelBase, lab, labSt, fg(sel ? kOnPrimaryC : kOn));
    if (row.nextStart && labEnd + tagSpace <= ctrlLeft) {
        float tx = labEnd + kTagGap * s, th = kTagH * s;
        float tcy = labelBase - capHeight(labSt.size) * 0.5f;
        fillRRect(cv, {tx, tcy - th * 0.5f, tx + tagW, tcy + th * 0.5f}, kTagRadius * s,
                  row.disabled ? mix(rowBg, kTagBg, 0.5f) : kTagBg);
        drawText(cv, tx + kTagPad * s, tcy + capHeight(tagSt.size) * 0.5f, tag, tagSt,
                 row.disabled ? mix(rowBg, kTagText, 0.5f) : kTagText);
    }
    if (twoLine) {
        TextStyle hSt{kHintSize * s};
        std::vector<uint32_t> hint = fitText(second, hSt, avail);
        Rgb hc = !row.note.empty() ? kTertiary : fg(sel ? kSelHint : kOnVar);
        drawText(cv, left, top + kHintBase2 * s, hint, hSt, hc);
    }
}

void renderInto(Canvas &cv, const PanelModel &m, float s) {
    const float W = float(cv.w), H = float(cv.h);
    // Background with straight alpha = coverage of the panel's rounded rect.
    {
        float hw = W * 0.5f, hh = H * 0.5f, r = std::min({kRadius * s, hw, hh});
        float dy = kInset * s;
        for (int y = 0; y < cv.h; ++y) {
            float py = y + 0.5f;
            bool band = std::fabs(py - hh) > hh - r - 1;
            bool inset = py < dy + r + 1;
            uint8_t *row = &cv.px[size_t(y) * size_t(cv.w) * 4];
            auto pixel = [&](int x, uint8_t *p) {
                float px = x + 0.5f, cov;
                if (band)
                    cov = clamp01(0.5f - sdRoundBox(px, py, hw, hh, hw, hh, r));
                else
                    cov = clamp01(0.5f + hw - std::fabs(px - hw));
                Rgb c = kContainer;
                if (inset && cov > 0) {
                    // inside the panel but not inside the panel moved down by dy -> outline-variant line
                    float lineCov = 1.0f - clamp01(0.5f - sdRoundBox(px, py - dy, hw, hh, hw, hh, r));
                    c = mix(kContainer, kOutlineVar, lineCov);
                }
                p[0] = c.r, p[1] = c.g, p[2] = c.b, p[3] = uint8_t(toA(cov));
            };
            // Pixels farther than the corner radius from the side edges do not depend on x: compute one, copy it.
            int e = std::min(cv.w / 2, (band || inset) ? int(std::ceil(r)) + 2 : 2);
            for (int x = 0; x < e; ++x)
                pixel(x, row + size_t(x) * 4);
            for (int x = cv.w - e; x < cv.w; ++x)
                pixel(x, row + size_t(x) * 4);
            if (cv.w - 2 * e > 0) {
                uint8_t mid[4];
                pixel(cv.w / 2, mid);
                uint32_t v;
                std::memcpy(&v, mid, 4);
                uint8_t *q = row + size_t(e) * 4;
                for (int x = e; x < cv.w - e; ++x, q += 4)
                    std::memcpy(q, &v, 4);
            }
        }
    }
    const float left = kPadX * s, right = W - kPadX * s, inner = right - left;

    // Kicker chip.
    {
        TextStyle st{kKickerSize * s};
        std::vector<uint32_t> t = fitText(m.kicker, st, inner - 2 * kKickerPadX * s);
        float tw = textWidth(t, st);
        Box b{left, kPadTop * s, left + tw + 2 * kKickerPadX * s, (kPadTop + kKickerH) * s};
        strokeRRect(cv, b, kKickerRadius * s, kLine * s, kOutline);
        drawText(cv, left + kKickerPadX * s, (b.y0 + b.y1) * 0.5f + capHeight(st.size) * 0.5f, t, st, kOnVar);
    }
    {
        TextStyle st{kTitleSize * s, -0.01f * kTitleSize * s};
        drawText(cv, left - 1.5f * s, kTitleBase * s, fitText(m.title, st, inner, 0.6f), st, kOn);
        TextStyle sst{kSubSize * s};
        drawText(cv, left, kSubBase * s, fitText(m.subtitle, sst, inner), sst, kOnVar);
    }

    float y = kRowsTop * s;
    for (size_t i = 0; i < m.rows.size(); ++i) {
        if (int(i) == m.dividerBefore && i > 0) {
            y += kDivGap * s;
            fillRRect(cv, {left, y, right, y + kLine * s}, 0.5f, kOutlineVar);
            y += (kDivGap + kLine) * s;
        }
        float h = rowHeight(m.rows[i]) * s;
        drawRow(cv, m.rows[i], int(i) == m.selected, y, h, s, W);
        y += h;
    }

    // Footer.
    float lineY = y + kFootGap * s;
    fillRRect(cv, {left, lineY, right, lineY + kLine * s}, 0.5f, kOutlineVar);
    float cy = lineY + (kLine + kFootPadTop + kFootItem * 0.5f) * s;
    TextStyle st{kFootSize * s};
    float x = left;
    const char *names[3] = {"Choose", "Change", "Close"};
    for (int i = 0; i < 3; ++i) {
        float kr = kFootItem * 0.5f * s, kcx = x + kr;
        fillCircle(cv, kcx, cy, kr, kContainerHighest);
        if (i == 0)
            drawArrow(cv, kcx, cy, s, true, kOnVar);
        else if (i == 1)
            drawArrow(cv, kcx, cy, s, false, kOnVar);
        else
            strokeCircle(cv, kcx, cy, 6.5f * s, 1.8f * s, kCircle);
        x = drawText(cv, x + kFootItem * s + 9 * s, cy + capHeight(st.size) * 0.5f, decode(names[i]), st, kOnVar);
        x += kFootItemGap * s;
    }
    if (!m.status.empty()) {
        TextStyle sst{kStatusSize * s};
        std::vector<uint32_t> t = fitText(m.status, sst, std::max(0.0f, right - x));
        float tw = textWidth(t, sst);
        if (!t.empty())
            drawText(cv, right - tw, cy + capHeight(sst.size) * 0.5f, t, sst, kOnVar);
    }
    (void)H;
}

} // namespace

PanelImage renderPanel(const PanelModel &model, uint32_t areaWidth, uint32_t areaHeight) {
    PanelImage out;
    try {
        if (areaWidth < 320 || areaHeight < 240 || areaWidth > 16384 || areaHeight > 16384)
            return out;
        if (!font().ok)
            return out;
        const float aw = float(areaWidth), ah = float(areaHeight);
        const float contentH = panelHeight(model);
        float s = std::min({ah / 1080.0f, aw / (kPanelW + 2 * kPanelX), ah / (contentH + 2 * kMarginY)});
        int pw = int(std::lround(kPanelW * s)), ph = int(std::lround(contentH * s));
        if (pw <= 0 || ph <= 0 || uint32_t(pw) > areaWidth || uint32_t(ph) > areaHeight)
            return out;
        Canvas cv;
        cv.w = pw, cv.h = ph;
        cv.px.assign(size_t(pw) * size_t(ph) * 4, 0);
        renderInto(cv, model, s);
        out.x = uint32_t(std::lround(kPanelX * s));
        out.y = uint32_t(std::max(0L, std::lround((ah - float(ph)) * 0.5f)));
        out.width = uint32_t(pw);
        out.height = uint32_t(ph);
        out.rgba = std::make_shared<const std::vector<uint8_t>>(std::move(cv.px));
    } catch (...) {
        return PanelImage{};
    }
    return out;
}

} // namespace toa::overlay
