#include "battle_panels.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>
#include <vector>

#include "im2d_keep.h"
#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"
#include "runtime/ee_hold.h"

namespace toa::battle_panels
{
#if !(defined(TOA_REGION_JP) && TOA_REGION_JP)
namespace
{
constexpr uint32_t kPrimitive = TOA_A(0x1BD2A8u); // RwIm2DRenderPrimitive(type, vertices, count)
constexpr uint32_t kIndexed = TOA_A(0x1BD318u);   // RwIm2DRenderIndexedPrimitive(type, vertices, count, indices, n)
constexpr uint32_t kRenderStateSet = TOA_A(0x5E8C48u); // RwDevice: fpRenderStateSet(state, value)
constexpr uint32_t kTextureRaster = 1u;                // the state that names the 2D's texture
constexpr uint32_t kSystemPtr = TOA_A(0x5D7808u); // *(gp - 0x5CE8): the game's system object, +0x3AC its mode
constexpr uint32_t kCurCamera = TOA_A(0x5E8C28u); // RenderWare's current camera
// The BTL overlay (docs/findings in toa-recomp: the 2D log of a battle, TOA_2D_LOG).
constexpr uint32_t kBatchReturn = TOA_A(0x6837C0u);      // the battle's quad batch, after its RwIm2D call
constexpr uint32_t kTextReturn = TOA_A(0x67A5C0u);       // its text writers, after their call of the batch
constexpr uint32_t kTextCentredReturn = TOA_A(0x67A828u);
constexpr uint32_t kWaveReturn = TOA_A(0x682C58u);       // the wave at a battle's end, after its RwIm2D call
constexpr uint32_t kNameDraw = TOA_A(0x66A790u), kNameDrawEnd = TOA_A(0x66AA20u);       // names over fighters
constexpr uint32_t kStatusDraw = TOA_A(0x66C010u), kStatusDrawEnd = TOA_A(0x66C820u);   // status over fighters
constexpr uint32_t kDamageDraw = TOA_A(0x66E660u), kDamageDrawEnd = TOA_A(0x66EB00u);   // damage numbers

constexpr float kScreenWidth = 512.0f, kScreenHeight = 448.0f;
constexpr uint32_t kVertexSize = 0x40u, kVertexAlpha = 0x2Cu, kMaxVertices = 4096u;

PS2Runtime::RecompiledFunction g_primitive = nullptr, g_indexed = nullptr;
float g_k = 1.0f;
PS2Runtime::RecompiledFunction g_state = nullptr;
uint32_t g_stateEntry = 0u;
bool g_cut = true; // TOA_HUD_CUT=0: the pieces' edges as the game draws them
uint64_t g_pushed = 0, g_faded = 0, g_waves = 0;

template <typename T> T read(const uint8_t *rdram, uint32_t address)
{
    T value{};
    address &= PS2_RAM_MASK;
    if (address <= PS2_RAM_SIZE - sizeof(T))
        std::memcpy(&value, rdram + address, sizeof(T));
    return value;
}

void writeFloat(uint8_t *rdram, uint32_t address, float value)
{
    address &= PS2_RAM_MASK;
    if (address <= PS2_RAM_SIZE - sizeof(value))
        std::memcpy(rdram + address, &value, sizeof(value));
}

bool inBattle(const uint8_t *rdram)
{
    return (read<uint16_t>(rdram, read<uint32_t>(rdram, kSystemPtr) + 0x3ACu) & 0x7FFFu) == 8u;
}

// Drawing goes to the screen, not to a smaller surface of an effect.
bool drawsToScreen(const uint8_t *rdram)
{
    const uint32_t camera = read<uint32_t>(rdram, kCurCamera);
    if (camera == 0u)
        return true;
    const uint32_t raster = read<uint32_t>(rdram, camera + 0x60u);
    return read<int32_t>(rdram, raster + 0x0Cu) == 512 && read<int32_t>(rdram, raster + 0x10u) == 448;
}

// Who asked the battle's batch of quads to draw: its return address, from its stack frame.
uint32_t batchOwner(const uint8_t *rdram, R5900Context *ctx)
{
    const uint32_t sp = getRegU32(ctx, 29);
    if (getRegU32(ctx, 31) != kBatchReturn)
        return 0u;
    const uint32_t from = read<uint32_t>(rdram, sp);
    return from == kTextReturn || from == kTextCentredReturn ? read<uint32_t>(rdram, sp + 0x90u) : from;
}

bool overWorld(uint32_t owner)
{
    return (owner >= kStatusDraw && owner < kStatusDrawEnd) || (owner >= kDamageDraw && owner < kDamageDrawEnd) ||
           (owner >= kNameDraw && owner < kNameDrawEnd);
}

// How much of its alpha a vertex keeps at x: panels at rest reach up to kRest over the edge, then fade over kFade.
float edgeAlpha(float x)
{
    constexpr float kRest = 20.0f, kFade = 40.0f;
    const float out = std::max(-x, x - kScreenWidth);
    return std::clamp(1.0f - (out - kRest) / kFade, 0.0f, 1.0f);
}

template <typename Draw> void around(uint8_t *rdram, R5900Context *ctx, uint32_t entry, Draw draw)
{
    const uint32_t vertices = getRegU32(ctx, 5), count = getRegU32(ctx, 6);
    if (g_k <= 1.0f || ctx->pc != entry || count == 0u || count > kMaxVertices || !inBattle(rdram) || !drawsToScreen(rdram))
    {
        draw();
        return;
    }
    if (getRegU32(ctx, 31) == kWaveReturn)
    {
        ++g_waves;
        im2d::g_keepWhole = true;
        const ps2x::EeHold hold; // to the call's end: the flag and the vertices below are put back after it
        draw();
        im2d::g_keepWhole = false;
        return;
    }
    const auto at = [&](uint32_t i) { return vertices + i * kVertexSize; };
    float left = 1e9f, right = -1e9f;
    for (uint32_t i = 0; i < count; ++i)
    {
        const float x = read<float>(rdram, at(i));
        left = std::min(left, x), right = std::max(right, x);
    }
    const bool whole = left <= 1.0f && right >= kScreenWidth - 1.0f;
    if (whole || (left >= 0.0f && right <= kScreenWidth) || overWorld(batchOwner(rdram, ctx)))
    {
        draw();
        return;
    }
    // A panel outside the 4:3 screen: pushed far out while it rests there, faded while it crosses the edge.
    const float shift = right <= 0.0f ? -2.0f * kScreenWidth : left >= kScreenWidth ? 2.0f * kScreenWidth : 0.0f;
    thread_local std::vector<float> xs, alphas;
    xs.clear();
    alphas.clear();
    for (uint32_t i = 0; i < count; ++i)
    {
        const float x = read<float>(rdram, at(i)), a = read<float>(rdram, at(i) + kVertexAlpha);
        xs.push_back(x);
        alphas.push_back(a);
        writeFloat(rdram, at(i), x + shift);
        writeFloat(rdram, at(i) + kVertexAlpha, a * edgeAlpha(x));
    }
    ++(shift != 0.0f ? g_pushed : g_faded);
    const ps2x::EeHold hold;
    draw();
    for (uint32_t i = 0; i < count; ++i)
    {
        writeFloat(rdram, at(i), xs[i]);
        writeFloat(rdram, at(i) + kVertexAlpha, alphas[i]);
    }
}

void primitive(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    around(rdram, ctx, kPrimitive, [&] { g_primitive(rdram, ctx, runtime); });
}

// The HUD's pieces are exact cuts of a sheet, drawn larger than they are: at a cut's edge the filter mixes in half a texel of the
// sheet's next piece (dark specks over the numbers, thin lines by the boxes and labels; the console shows them too, finer).
// Each cut is drawn from the centre of its first texel to the centre of its last, so nothing outside it is read.
void cutInside(uint8_t *rdram, uint32_t vertices, uint32_t count)
{
    // The battle's sheets are 256 texels a side (the raster's own size here is its palettes': 16x2). A piece whose corners are no
    // whole texels of such a sheet is left alone.
    constexpr float kSheet = 256.0f;
    for (uint32_t q = 0; q + 4u <= count && count <= kMaxVertices; q += 4u)
    {
        const uint32_t v = vertices + q * kVertexSize;
        for (const uint32_t at : {0x10u, 0x14u})
        {
            float c[4], low = 1e9f, high = -1e9f;
            bool whole = true;
            for (uint32_t i = 0; i < 4u; ++i)
            {
                c[i] = read<float>(rdram, v + i * kVertexSize + at) * kSheet;
                whole = whole && std::fabs(c[i] - std::round(c[i])) < 0.02f;
                low = std::min(low, c[i]), high = std::max(high, c[i]);
            }
            if (!whole || high - low < 1.5f)
                continue;
            for (uint32_t i = 0; i < 4u; ++i)
                if (c[i] == low || c[i] == high)
                    writeFloat(rdram, v + i * kVertexSize + at, (c[i] + (c[i] == low ? 0.5f : -0.5f)) / kSheet);
        }
    }
}

void renderState(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    if (ctx->pc == g_stateEntry && getRegU32(ctx, 4) == kTextureRaster)
        im2d::g_raster = getRegU32(ctx, 5);
    g_state(rdram, ctx, runtime);
}

void indexed(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    if (ctx->pc == kIndexed && g_state == nullptr && g_cut) // the device's table is filled by now
    {
        g_stateEntry = read<uint32_t>(rdram, kRenderStateSet);
        g_state = runtime->lookupFunction(g_stateEntry);
        if (!g_state || !runtime->replaceFunction(g_stateEntry, &renderState))
            g_cut = false;
    }
    if (g_cut && ctx->pc == kIndexed && getRegU32(ctx, 31) == kBatchReturn && getRegU32(ctx, 4) == 3u) // a batch is built anew for each call
    {
        // TOA_HUD_LOG=N (diagnosis): the pieces of the N-th to N+60th batch, as the game made them.
        static const int first = [] { const char *v = std::getenv("TOA_HUD_LOG"); return v ? std::atoi(v) : 0; }();
        static int batch = 0;
        if (first != 0 && ++batch >= first && batch < first + 60)
            for (uint32_t i = 0; i + 4u <= getRegU32(ctx, 6); i += 4u)
            {
                const uint32_t v = getRegU32(ctx, 5) + i * kVertexSize;
                const float w = 256.0f, h = 256.0f;
                std::fprintf(stderr, "[hud] batch %d raster %08x %.0fx%.0f", batch, im2d::g_raster, w, h);
                for (uint32_t k = 0; k < 4u; ++k)
                    std::fprintf(stderr, " (%.2f,%.2f uv %.2f,%.2f)", read<float>(rdram, v + k * kVertexSize), read<float>(rdram, v + k * kVertexSize + 4u),
                                 read<float>(rdram, v + k * kVertexSize + 0x10u) * w, read<float>(rdram, v + k * kVertexSize + 0x14u) * h);
                std::fprintf(stderr, " owner %08x\n", batchOwner(rdram, ctx));
            }
        cutInside(rdram, getRegU32(ctx, 5), getRegU32(ctx, 6));
    }
    around(rdram, ctx, kIndexed, [&] { g_indexed(rdram, ctx, runtime); });
}
} // namespace

void install(PS2Runtime &runtime, float k)
{
    g_k = k;
    const char *cut = std::getenv("TOA_HUD_CUT");
    g_cut = !(cut && *cut == '0');
    if (k <= 1.0f && !g_cut)
        return;
    g_primitive = runtime.lookupFunction(kPrimitive);
    g_indexed = runtime.lookupFunction(kIndexed);
    if (!g_primitive || !g_indexed || !runtime.replaceFunction(kPrimitive, &primitive) || !runtime.replaceFunction(kIndexed, &indexed))
    {
        std::fprintf(stderr, "[battle-2d] hooks missing: battle panels may show in the side bands\n");
        return;
    }
    std::fprintf(stderr, "[battle-2d] on: panels outside the 4:3 screen leave the picture, the end wave is drawn whole\n");
}
#else
void install(PS2Runtime &, float) {}
#endif
} // namespace toa::battle_panels
