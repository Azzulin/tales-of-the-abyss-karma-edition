// widescreen-1212: Hor+ wide view (PS2X_WIDESCREEN = off | 16:9 | 21:9 | 32:9, default off) and the census probe
// (PS2X_WIDESCREEN_PROBE=1). Header-only, included once by main.cpp.
//
// S1 camera: the game's per-frame camera setup sub_0032DF90 sets the main RwCamera's view window from a horizontal FOV
// (x = tan(FOV / 2), y = x * 3 / 4) through RwCameraSetViewWindow sub_00194358. The wrap lets the original run, then
// widens x by k = aspect / (4/3) (and its reciprocal at +0x70) when the call comes from an allow-listed site and the
// camera is the main one (*(g_Sys + 0x74)). RW builds the viewMatrix and the frustum planes from these two floats at the
// next BeginUpdate, so the 3D picture and the culling widen together; the picture lands anamorphic in the same frame and
// the stretch present (PS2X_ASPECT=stretch, forced) fills the window. The two narrow passes (3D models at fixed screen
// spots, sub_002B4910 / sub_002B5E90) are widened too: with x * k their models come out at their 4:3 size and place,
// like the squeezed 2D.
//
// S2: (1) EE consumers of the camera's screen position see the 4:3 numbers again, bit for bit. RwV3dTransformPoint
// (sub_0018F930) with the main camera's viewMatrix, called from an allow-listed site (the battle characters' screen x,
// the talk balloon anchor and pointer), runs its worker on a 4:3 shadow of the matrix's x column: the viewMatrix
// builders sub_00193658 / sub_00193D70 are wrapped, and after it built the wide matrix the x column is recomputed host side with the
// view window bits knob-off has (same FPU macros and order; checked against the wide column every build). (2) The 2D squeeze: the game draws
// its 2D (g_Menu2D list, HUD, text, balloons) through RW's Im2D (device table 0x5E8C50..: line, triangle, primitive,
// indexed; 64-byte vertices, x float at +0 in raster pixels, then a VU1 microcode = PATH1). From the 2D list
// (sub_0033F630) to the frame's end (sub_0032DEF0) or the next main-camera BeginUpdate, an Im2D call into the main
// camera gets x' = w / 2 + (x - w / 2) / k on its vertices (w = the camera raster's width), so after the stretch the 2D
// shows at its 4:3 size in the middle; the vertex array is put back right after the call (only the packet changes). A
// call whose x span covers 95 % of the width (fades, bars, full-screen copies) is left as it is.
// Off (unset, "off", "0" or anything unknown): nothing is bound, the game runs as before.
#pragma once

#include "im2d_keep.h"
#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"
#include "runtime/ee_hold.h"
#include "runtime/ee_scheduler.h"
#include "runtime/ps2_save_state.h"

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

void sub_00194358_0x194358(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime); // RwCameraSetViewWindow
void sub_001941F8_0x1941f8(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime); // RwCameraBeginUpdate
void sub_00194270_0x194270(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime); // RwCameraShowRaster
void sub_0033F630_0x33f630(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime); // 2D render states + draw list
void sub_0018F930_0x18f930(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime); // RwV3dTransformPoint (engine table)
void sub_001BB008_0x1bb008(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime); // Im2D handler
void sub_001BB398_0x1bb398(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime); // Im2D handler
void sub_001BB730_0x1bb730(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime); // Im2D handler
void sub_001BB9B8_0x1bb9b8(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime); // Im2D handler
void sub_001BBC68_0x1bbc68(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime); // Im2D handler
void sub_001BBEF0_0x1bbef0(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime); // Im2D indexed handler
void sub_001BC2A0_0x1bc2a0(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime); // Im2D indexed handler
void sub_001BC650_0x1bc650(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime); // Im2D indexed handler
void sub_001BC910_0x1bc910(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime); // Im2D indexed handler
void sub_001BCBE0_0x1bcbe0(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime); // Im2D indexed handler
void sub_001BACF0_0x1bacf0(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime); // Im2D line writer
void sub_001BAE58_0x1bae58(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime); // Im2D triangle writer
void sub_00194218_0x194218(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime); // RwCameraEndUpdate
void sub_0032DEF0_0x32def0(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime); // EndUpdate + ShowRaster of the frame
void sub_00193658_0x193658(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime); // perspective viewMatrix builder
void sub_00193D70_0x193d70(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime); // parallel viewMatrix builder
void sub_001B1E28_0x1b1e28(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime); // TransformPoint worker (VU0)
void sub_0018FD90_0x18fd90(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime); // TransformPoint worker (generic)

namespace toa::widescreen
{
namespace detail
{
    constexpr uint32_t kSetViewWindow = TOA_A(0x194358u), kBeginUpdate = TOA_A(0x1941F8u), kShowRaster = TOA_A(0x194270u), k2DList = TOA_A(0x33F630u);
    constexpr uint32_t kTransform = TOA_A(0x18F930u), kFrameEnd = TOA_A(0x32DEF0u), kCurCamera = TOA_A(0x5E8C28u);
    constexpr uint32_t kSys = TOA_A(0x5D802Cu);      // g_Sys pointer; +0x74 main RwCamera
    constexpr uint32_t kPacketPtr = TOA_A(0x5D7990u); // current DMA packet write pointer
    // SetViewWindow return addresses widened: sub_0032DF90 (per frame), sub_0032FAF0 (restore), sub_0032D900 (title),
    // the narrow passes sub_002B5E90 and sub_002B4910.
    constexpr uint32_t kWidenRa[] = {TOA_A(0x32E058u), TOA_A(0x32FBB0u), TOA_A(0x32DB8Cu), TOA_A(0x2B5F40u), TOA_A(0x2B49A8u)};
    // RwV3dTransformPoint return addresses whose result feeds a 2D position or a screen-space test: talk balloon pointer
    // (sub_002A23F0, 3 calls), balloon anchor (sub_002A4FF0), battle character screen x (BTL overlay FUN_00652370).
    constexpr uint32_t kFourThreeRa[] = {TOA_A(0x2A25D8u), TOA_A(0x2A25E8u), TOA_A(0x2A25F8u), TOA_A(0x2A505Cu), TOA_A(0x6523D8u)};
    // S2 exact: the camera's viewMatrix builders, perspective sub_00193658 and parallel sub_00193D70 (the camera sync
    // callback sub_00194858 calls one by projection, +0x14 == 1 perspective), and the two workers RwV3dTransformPoint jumps to through the engine table (+8; 0x1B1E28 with the sky
    // driver, 0x18FD90 the generic default). Both workers are leaves; their return address inside 0x18F930 is kXfRet.
    constexpr uint32_t kViewBuildPersp = TOA_A(0x193658u), kViewBuildPar = TOA_A(0x193D70u), kWorkerSky = TOA_A(0x1B1E28u), kWorkerGeneric = TOA_A(0x18FD90u), kXfRet = TOA_A(0x18F958u);

    inline float g_k = 1.0f;
    inline bool g_probe = false;

    // 4:3 shadow of the widened main camera's viewMatrix (all EE-thread state: the recompiled EE code, guest threads
    // included, runs on the one EE host thread). setViewWindow keeps the exact view window bits knob-off would have
    // (g_recip43) and the widened ones it wrote (g_recipWide). The builder only reads recipViewWindow x (+0x70) for the
    // matrix's x column (+0x20 / +0x30 / +0x40 / +0x50); the other 12 floats do not depend on it. After the original
    // builder ran wide, viewColX recomputes that column with the same FPU macros in the same order, once with the wide
    // bits (must equal what the builder wrote: the replica check) and once with the 4:3 bits (= knob-off's column).
    inline uint32_t g_vwCam = 0, g_recip43 = 0, g_recipWide = 0;
    inline bool g_vwValid = false;
    inline uint32_t g_shCam = 0;
    inline uint32_t g_shWide[16] = {}, g_shCol43[4] = {}; // the wide matrix as built (flags word not compared), 4:3 column
    inline bool g_shValid = false;
    // An allow-listed TransformPoint in flight: the worker with exactly these arguments gets the 4:3 column for its call.
    // It stays armed when the call stops at the JALR safe point, so the resumed worker still gets it.
    inline bool g_pend = false;
    inline uint32_t g_pendOut = 0, g_pendIn = 0, g_pendM = 0;
    inline std::atomic<uint32_t> g_shBuilt{0}, g_shReplicaMiss{0}, g_xfExact{0}, g_xfNoShadow{0}, g_xfWorkerMiss{0};
    constexpr uint32_t kColX[4] = {0x00u, 0x10u, 0x20u, 0x30u}; // x column word offsets inside the viewMatrix

    struct Site
    {
        std::atomic<uint32_t> ra{0}, calls{0}, mainCam{0}, widened{0}, x{0}, y{0};
    };
    constexpr int kSites = 24;
    constexpr int kXfSites = 64;
    inline Site g_svw[kSites];     // SetViewWindow by return address
    inline Site g_begin[kSites];   // BeginUpdate by return address (widened = last camera pointer)
    inline Site g_xf[kXfSites];    // RwV3dTransformPoint with the main viewMatrix by return address (widened = fixed)
    inline std::atomic<uint32_t> g_svwOther{0}, g_beginOther{0}, g_xfOther{0};
    inline std::atomic<uint32_t> g_frames{0}, g_frames3d{0}, g_frames2dList{0}, g_framesNo3d{0}, g_framesNo3dNo2d{0};
    inline std::atomic<uint32_t> g_mainBeginsThisFrame{0}, g_2dThisFrame{0}, g_2dCalls{0};
    // PS2X_WIDESCREEN_DUMP=<file> (with the trace): frame 60's 2D window packet region (RAM part + scratchpad part) and
    // the allocator words at its start and end, for the packet layout study.
    inline uint32_t g_w0[3] = {}; // 0x5D79B0 (RAM write pos), 0x5D79AC (SPR half base), 0x5D7990 (SPR write ptr) at the 2D list
    inline void dumpWindow(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        const char *path = std::getenv("PS2X_WIDESCREEN_DUMP");
        if (!path || !*path)
            return;
        const uint32_t b1 = READ32(TOA_A(0x5D79B0u)), a1 = READ32(TOA_A(0x5D79ACu)), p1 = READ32(TOA_A(0x5D7990u));
        const uint32_t absStart = g_w0[0] + (g_w0[2] - g_w0[1]);
        std::FILE *f = std::fopen(path, "wb");
        if (!f)
            return;
        std::fprintf(f, "WSDUMP start 79b0 %08x 79ac %08x 7990 %08x end 79b0 %08x 79ac %08x 7990 %08x absStart %08x\n", g_w0[0], g_w0[1], g_w0[2],
                     b1, a1, p1, absStart);
        auto blob = [&](const char *name, uint32_t lo, uint32_t hi)
        {
            if (hi < lo || hi - lo > 0x100000u)
                hi = lo;
            std::fprintf(f, "%s %08x %u\n", name, lo, hi - lo);
            for (uint32_t a = lo; a < hi; a += 4u)
            {
                const uint32_t w = READ32(a);
                std::fwrite(&w, 4, 1, f);
            }
            std::fprintf(f, "\n");
        };
        blob("RAM", (absStart & 0x1FFFFFFFu) - 0x100u, b1 & 0x1FFFFFFFu);
        blob("SPR", a1, p1);
        std::fclose(f);
        std::fprintf(stderr, "[ws-dump] frame 60 2D window written to %s\n", path);
    }
    inline std::atomic<uint32_t> g_im2dSqueezed{0}, g_im2dKept{0}, g_im2dOther{0}, g_im2dVerts{0};
    // PS2X_WIDESCREEN_TRACE=1: the EE-side order of the hooked calls in frames 60..62 (one line per frame).
    inline bool g_trace = false;
    inline char g_traceBuf[2048];
    inline size_t g_traceLen = 0;
    inline uint8_t *g_rdram = nullptr;
    inline void trace(const char *fmt, uint32_t v)
    {
        const uint32_t f = g_frames.load(std::memory_order_relaxed);
        if (!g_trace || f < 60u || f > 62u || g_traceLen > sizeof(g_traceBuf) - 64u)
            return;
        g_traceLen += static_cast<size_t>(std::snprintf(g_traceBuf + g_traceLen, sizeof(g_traceBuf) - g_traceLen, fmt, v));
        if (g_rdram)
        {
            uint32_t b0 = 0, p0 = 0;
            std::memcpy(&b0, g_rdram + TOA_A(0x5D79B0u), 4), std::memcpy(&p0, g_rdram + TOA_A(0x5D7990u), 4);
            g_traceLen += static_cast<size_t>(std::snprintf(g_traceBuf + g_traceLen, sizeof(g_traceBuf) - g_traceLen, "[%x/%x] ", b0, p0 & 0xFFFFu));
        }
    }

    inline float asFloat(uint32_t v)
    {
        float f;
        std::memcpy(&f, &v, 4);
        return f;
    }
    inline uint32_t asBits(float f)
    {
        uint32_t v;
        std::memcpy(&v, &f, 4);
        return v;
    }

    inline Site &site(Site *table, int n, std::atomic<uint32_t> &other, uint32_t ra)
    {
        for (int i = 0; i < n; ++i)
        {
            uint32_t cur = table[i].ra.load(std::memory_order_relaxed);
            if (cur == ra)
                return table[i];
            if (cur == 0u && table[i].ra.compare_exchange_strong(cur, ra))
                return table[i];
            if (cur == ra)
                return table[i];
        }
        other.fetch_add(1u, std::memory_order_relaxed);
        return table[n - 1];
    }

    inline uint32_t mainCamera(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        return READ32(ADD32(READ32(kSys), 0x74u));
    }

    // S2 2D squeeze, at the source: RW's Im2D primitive handlers (tables 0x508230 / 0x508248: line list, polyline,
    // triangle list / strip / fan, plain and indexed) copy a 64-byte-stride vertex array (x float at +0, raster pixels)
    // into the VU1 2D pipeline's DMA blocks. A call into the main camera gets x' = w/2 + (x - w/2) / k on its vertices
    // for the copy, and the array is put back after it; a call spanning 95 % of the width (bloom, fades) stays.
    inline bool g_win = false;
    inline std::atomic<uint32_t> g_hBlocks{0}, g_fBlocks{0};
    // Probe proof: the chain ranges (absolute = 0x5D79B0 + (0x5D7990 - 0x5D79AC)) each Im2D handler call wrote in the
    // current frame; the frame scan counts its Im2D blocks that lie outside all of them (must be 0).
    inline uint32_t g_rangeLo[16384], g_rangeHi[16384];
    inline uint32_t g_nRanges = 0, g_rangeOverflow = 0;
    inline std::atomic<uint32_t> g_fForeign{0}, g_pcMiss{0}, g_outWin{0};
    inline uint32_t chainPos(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        return (READ32(TOA_A(0x5D79B0u)) + (READ32(TOA_A(0x5D7990u)) - READ32(TOA_A(0x5D79ACu)))) & 0x1FFFFFFFu;
    }
    inline void addRange(uint32_t lo, uint32_t hi)
    {
        if (hi <= lo)
            return;
        if (g_nRanges >= 16384u)
        {
            ++g_rangeOverflow;
            return;
        }
        g_rangeLo[g_nRanges] = lo, g_rangeHi[g_nRanges] = hi, ++g_nRanges;
    }
    inline bool inRanges(uint32_t a)
    {
        for (uint32_t i = 0; i < g_nRanges; ++i)
            if (a >= g_rangeLo[i] && a < g_rangeHi[i])
                return true;
        return false;
    }

    // Count the Im2D vertex blocks (DMA CNT qwc = num + 2 with VIF ITOP + STCYCL 4/4, then STMASK, mask, NOP, UNPACK
    // V4-32 masked num) in the packet bytes written since the allocator state `from` (0x5D79B0, 0x5D79AC, 0x5D7990).
    // Read only: the probe's proof that every such block of a frame came out of the Im2D handlers.
    inline uint32_t countBlocks(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime, const uint32_t from[3], bool checkForeign = false)
    {
        if ((from[1] & 0xFFFFC000u) != 0x70000000u || (from[2] & 0xFFFFC000u) != 0x70000000u)
            return 0u;
        // Bytes still in the same scratchpad half (no flush to RAM since `from`): only SPR [from 7990, 7990).
        const bool sameHalf = READ32(TOA_A(0x5D79B0u)) == from[0] && READ32(TOA_A(0x5D79ACu)) == from[1];
        const uint32_t absStart = sameHalf ? 0u : (from[0] + (from[2] - from[1])) & 0x1FFFFFFFu;
        const uint32_t ramEnd = sameHalf ? 0u : READ32(TOA_A(0x5D79B0u)) & 0x1FFFFFFFu;
        const uint32_t sprLo = sameHalf ? from[2] : READ32(TOA_A(0x5D79ACu)), sprHi = READ32(TOA_A(0x5D7990u));
        if (ramEnd < absStart || ramEnd - absStart > 0x400000u || sprHi < sprLo || sprHi - sprLo > 0x4000u)
            return 0u;
        const uint32_t ramLen = ramEnd - absStart, total = ramLen + (sprHi - sprLo);
        auto at = [&](uint32_t off) { return off < ramLen ? absStart + off : sprLo + (off - ramLen); };
        uint32_t blocks = 0;
        for (uint32_t off = 16u; off + 16u <= total; off += 16u)
        {
            if (READ32(at(off)) != 0x20000000u || READ32(at(off + 8u)) != 0u)
                continue;
            const uint32_t w3 = READ32(at(off + 12u)), num = (w3 >> 16) & 0xFFu;
            if ((w3 & 0xFF000000u) != 0x7C000000u || num == 0u || off + 16u + num * 16u > total)
                continue;
            const uint32_t t0 = READ32(at(off - 16u)), t2 = READ32(at(off - 8u)), t3 = READ32(at(off - 4u));
            if (((t0 >> 28) & 7u) != 1u || (t0 & 0xFFFFu) != num + 2u || (t2 & 0xFF000000u) != 0x04000000u || t3 != 0x01000404u)
                continue;
            ++blocks;
            if (checkForeign && !sameHalf && !inRanges(absStart + off - 16u))
            {
                g_fForeign.fetch_add(1u, std::memory_order_relaxed);
                static int shown = 0;
                if (g_trace && shown < 12)
                {
                    ++shown;
                    const uint32_t a = absStart + off - 16u;
                    uint32_t before = 0, after = 0xFFFFFFFFu;
                    for (uint32_t i = 0; i < g_nRanges; ++i)
                    {
                        if (g_rangeHi[i] <= a && g_rangeHi[i] > before)
                            before = g_rangeHi[i];
                        if (g_rangeLo[i] > a && g_rangeLo[i] < after)
                            after = g_rangeLo[i];
                    }
                    std::fprintf(stderr, "[ws-foreign] frame %u block at %08x num %u (window start %08x, ranges %u, prev range end %08x, next range start %08x) v0 x %.1f y %.1f z %08x; tag %08x %08x\n",
                                 g_frames.load(std::memory_order_relaxed), a, num, absStart, g_nRanges, before, after, asFloat(READ32(at(off + 16u))),
                                 asFloat(READ32(at(off + 20u))), READ32(at(off + 24u)), READ32(at(off - 16u)), READ32(at(off - 8u)));
                }
            }
            off += num * 16u;
        }
        return blocks;
    }

    inline void report(const char *why)
    {
        std::fprintf(stderr, "[widescreen-probe] %s: frames %u (main-camera BeginUpdate %u, 2D list %u, no 3D %u, no 3D + no 2D list %u); Im2D handler calls: squeezed %u (%u vertices), kept (full width) %u, other camera %u; 2D blocks: from handlers %u, in the frames %u, of them outside every handler call %u (range overflow %u); handler entries with pc != entry %u, outside the window %u\n",
                     why, g_frames.load(), g_frames3d.load(), g_frames2dList.load(), g_framesNo3d.load(), g_framesNo3dNo2d.load(), g_im2dSqueezed.load(),
                     g_im2dVerts.load(), g_im2dKept.load(), g_im2dOther.load(), g_hBlocks.load(), g_fBlocks.load(), g_fForeign.load(), g_rangeOverflow, g_pcMiss.load(), g_outWin.load());
        for (int i = 0; i < kSites; ++i)
            if (const uint32_t ra = g_svw[i].ra.load())
                std::fprintf(stderr, "[widescreen-probe]   SetViewWindow ra %06x: calls %u, main camera %u, widened %u, last vw %.5f x %.5f\n", ra,
                             g_svw[i].calls.load(), g_svw[i].mainCam.load(), g_svw[i].widened.load(), asFloat(g_svw[i].x.load()),
                             asFloat(g_svw[i].y.load()));
        for (int i = 0; i < kSites; ++i)
            if (const uint32_t ra = g_begin[i].ra.load())
                std::fprintf(stderr, "[widescreen-probe]   BeginUpdate ra %06x: calls %u, main camera %u, last camera %06x (vw %.5f x %.5f)\n", ra,
                             g_begin[i].calls.load(), g_begin[i].mainCam.load(), g_begin[i].widened.load(), asFloat(g_begin[i].x.load()),
                             asFloat(g_begin[i].y.load()));
        for (int i = 0; i < kXfSites; ++i)
            if (const uint32_t ra = g_xf[i].ra.load())
                std::fprintf(stderr, "[widescreen-probe]   TransformPoint (main viewMatrix) ra %06x: calls %u, 4:3 fixed %u\n", ra, g_xf[i].calls.load(),
                             g_xf[i].widened.load());
        std::fprintf(stderr, "[widescreen-probe]   4:3 shadow: built %u, replica mismatch %u; transform exact %u, no shadow %u, worker miss %u\n",
                     g_shBuilt.load(), g_shReplicaMiss.load(), g_xfExact.load(), g_xfNoShadow.load(), g_xfWorkerMiss.load());
        std::fprintf(stderr, "[widescreen-probe]   2D list calls %u; table overflow svw %u begin %u transform %u\n", g_2dCalls.load(), g_svwOther.load(),
                     g_beginOther.load(), g_xfOther.load());
    }

    inline void setViewWindow(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        g_rdram = rdram;
        const bool entry = ctx->pc == kSetViewWindow;
        const uint32_t ra = GPR_U32(ctx, 31), cam = GPR_U32(ctx, 4);
        sub_00194358_0x194358(rdram, ctx, runtime);
        if (!entry || ctx->pc != ra) // a resume inside, or the call did not finish here: leave it
            return;
        const bool mainCam = cam == mainCamera(rdram, ctx, runtime);
        bool widened = false;
        if (mainCam && g_k != 1.0f)
            for (const uint32_t w : kWidenRa)
                if (ra == w)
                {
                    g_recip43 = READ32(ADD32(cam, 0x70u)); // the bits knob-off keeps
                    const float x = asFloat(READ32(ADD32(cam, 0x68u))) * g_k;
                    WRITE32(ADD32(cam, 0x68u), asBits(x));
                    g_recipWide = asBits(1.0f / x);
                    WRITE32(ADD32(cam, 0x70u), g_recipWide);
                    g_vwCam = cam;
                    widened = true;
                }
        if (mainCam)
            g_vwValid = widened; // a main-camera view window set and not widened is 4:3 already
        if (g_probe)
        {
            Site &s = site(g_svw, kSites, g_svwOther, ra);
            s.calls.fetch_add(1u, std::memory_order_relaxed);
            if (mainCam)
                s.mainCam.fetch_add(1u, std::memory_order_relaxed);
            if (widened)
                s.widened.fetch_add(1u, std::memory_order_relaxed);
            s.x.store(READ32(ADD32(cam, 0x68u)), std::memory_order_relaxed);
            s.y.store(READ32(ADD32(cam, 0x6Cu)), std::memory_order_relaxed);
        }
    }

    // The builder's x column (perspective 0x193658..0x193720, parallel 0x193D70..0x193E38; they differ in one op: the
    // offset term is 0.5 - o and -o) for recipViewWindow x bits `recip`: same reads, same FPU macros, same operand order
    // as the recompiled code (the build uses -ffp-contract=off).
    template <bool kPersp>
    inline void viewColX(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime, uint32_t cam, uint32_t recip, uint32_t col[4])
    {
        const uint32_t ltm = ADD32(READ32(ADD32(cam, 4u)), 0x50u);
        auto rf = [&](uint32_t a) { return asFloat(READ32(a)); };
        float f8 = FPU_MUL_S(asFloat(recip), asFloat(0xBF000000u)); // * -0.5
        float f4 = FPU_MUL_S(rf(ltm), f8);
        float f3 = FPU_MUL_S(rf(ADD32(ltm, 0x04u)), f8);
        float f2 = FPU_MUL_S(rf(ADD32(ltm, 0x08u)), f8);
        const float f1 = FPU_MUL_S(f8, rf(ADD32(cam, 0x78u))); // view offset x
        f8 = kPersp ? FPU_SUB_S(asFloat(0x3F000000u), f1) : FPU_NEG_S(f1);
        f4 = FPU_ADD_S(f4, FPU_MUL_S(rf(ADD32(ltm, 0x20u)), f8));
        f3 = FPU_ADD_S(f3, FPU_MUL_S(rf(ADD32(ltm, 0x24u)), f8));
        f2 = FPU_ADD_S(f2, FPU_MUL_S(rf(ADD32(ltm, 0x28u)), f8));
        float f0 = FPU_MUL_S(rf(ADD32(ltm, 0x30u)), f4);
        const float f5 = FPU_MUL_S(rf(ADD32(ltm, 0x34u)), f3);
        const float f1b = FPU_MUL_S(rf(ADD32(ltm, 0x38u)), f2);
        f0 = FPU_ADD_S(f0, f5);
        f0 = FPU_ADD_S(f0, f1b);
        f0 = FPU_ADD_S(f8, f0);
        f0 = FPU_SUB_S(asFloat(0x3F000000u), f0); // 0.5 - ...
        col[0] = asBits(f4), col[1] = asBits(f3), col[2] = asBits(f2), col[3] = asBits(f0);
    }

    inline bool shadowMatches(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime, uint32_t cam)
    {
        if (!g_shValid || cam != g_shCam)
            return false;
        for (uint32_t i = 0; i < 16u; ++i)
            if (i != 3u && READ32(ADD32(cam, 0x20u + 4u * i)) != g_shWide[i]) // word 3 = RwMatrix flags (not read by the workers)
                return false;
        return true;
    }

    // The builders (camera): every float it writes is stored before its one call (RwMatrixUpdate for
    // the flags word), so after an entry call the matrix floats are final even when that call stopped at a safe point.
    template <uint32_t kEntry, void (*kOrig)(uint8_t *, R5900Context *, PS2Runtime *), bool kPersp>
    inline void viewBuild(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        const bool entry = ctx->pc == kEntry;
        const uint32_t cam = GPR_U32(ctx, 4);
        kOrig(rdram, ctx, runtime);
        if (!entry)
            return;
        if (cam != mainCamera(rdram, ctx, runtime))
            return;
        g_shValid = false;
        if (!g_vwValid || cam != g_vwCam || READ32(ADD32(cam, 0x70u)) != g_recipWide)
            return;
        uint32_t wide[4], col43[4];
        viewColX<kPersp>(rdram, ctx, runtime, cam, g_recipWide, wide);
        for (int i = 0; i < 4; ++i)
            if (READ32(ADD32(cam, 0x20u + kColX[i])) != wide[i])
            {
                g_shReplicaMiss.fetch_add(1u, std::memory_order_relaxed);
                return;
            }
        viewColX<kPersp>(rdram, ctx, runtime, cam, g_recip43, col43);
        for (uint32_t i = 0; i < 16u; ++i)
            g_shWide[i] = READ32(ADD32(cam, 0x20u + 4u * i));
        std::memcpy(g_shCol43, col43, sizeof(col43));
        g_shCam = cam, g_shValid = true;
        g_shBuilt.fetch_add(1u, std::memory_order_relaxed);
    }

    // S2 exact: an allow-listed call with the main camera's viewMatrix runs the worker on the 4:3 x column (the shadow),
    // so out is bit for bit what knob-off computes; the wide column is back right after the worker.
    inline void transformPoint(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        const bool entry = ctx->pc == kTransform;
        const uint32_t ra = GPR_U32(ctx, 31), out = GPR_U32(ctx, 4), in = GPR_U32(ctx, 5), matrix = GPR_U32(ctx, 6);
        bool listed = false, armed = false;
        uint32_t cam = 0;
        if (entry && g_k != 1.0f)
        {
            cam = mainCamera(rdram, ctx, runtime);
            if (cam && matrix == ADD32(cam, 0x20u))
                for (const uint32_t w : kFourThreeRa)
                    listed = listed || ra == w;
            if (listed && shadowMatches(rdram, ctx, runtime, cam))
            {
                g_pend = true, g_pendOut = out, g_pendIn = in, g_pendM = matrix;
                armed = true;
            }
            else if (listed)
                g_xfNoShadow.fetch_add(1u, std::memory_order_relaxed);
        }
        sub_0018F930_0x18f930(rdram, ctx, runtime);
        // Finished here (pc back at ra) with the worker never taking it: an unknown worker in the engine table.
        if (armed && g_pend && ctx->pc == ra && g_pendOut == out && g_pendIn == in && g_pendM == matrix)
        {
            g_pend = false;
            g_xfWorkerMiss.fetch_add(1u, std::memory_order_relaxed);
        }
        if (g_probe && cam && matrix == ADD32(cam, 0x20u))
        {
            Site &s = site(g_xf, kXfSites, g_xfOther, ra);
            s.calls.fetch_add(1u, std::memory_order_relaxed);
            if (armed)
                s.widened.fetch_add(1u, std::memory_order_relaxed);
        }
    }

    template <uint32_t kEntry, void (*kOrig)(uint8_t *, R5900Context *, PS2Runtime *)>
    inline void xfWorker(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        if (!g_pend || ctx->pc != kEntry || GPR_U32(ctx, 31) != kXfRet || GPR_U32(ctx, 4) != g_pendOut || GPR_U32(ctx, 5) != g_pendIn ||
            GPR_U32(ctx, 6) != g_pendM)
            return kOrig(rdram, ctx, runtime);
        g_pend = false;
        const uint32_t m = g_pendM;
        if (!shadowMatches(rdram, ctx, runtime, m - 0x20u)) // rebuilt since the call was armed
        {
            g_xfNoShadow.fetch_add(1u, std::memory_order_relaxed);
            return kOrig(rdram, ctx, runtime);
        }
        for (int i = 0; i < 4; ++i)
            WRITE32(ADD32(m, kColX[i]), g_shCol43[i]);
        kOrig(rdram, ctx, runtime); // a leaf: loads the matrix, writes out, returns
        for (int i = 0; i < 4; ++i)
            WRITE32(ADD32(m, kColX[i]), g_shWide[kColX[i] / 4u]);
        g_xfExact.fetch_add(1u, std::memory_order_relaxed);
    }

    inline void beginUpdate(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        g_rdram = rdram;
        const bool entry = ctx->pc == kBeginUpdate;
        const uint32_t ra = GPR_U32(ctx, 31), cam = GPR_U32(ctx, 4);
        const bool mainCam = entry && cam && cam == mainCamera(rdram, ctx, runtime);
        if (entry && g_probe)
        {
            Site &s = site(g_begin, kSites, g_beginOther, ra);
            s.calls.fetch_add(1u, std::memory_order_relaxed);
            s.widened.store(cam, std::memory_order_relaxed);
            if (cam)
            {
                s.x.store(READ32(ADD32(cam, 0x68u)), std::memory_order_relaxed);
                s.y.store(READ32(ADD32(cam, 0x6Cu)), std::memory_order_relaxed);
            }
            if (mainCam)
                s.mainCam.fetch_add(1u, std::memory_order_relaxed);
        }
        if (mainCam)
        {
            g_mainBeginsThisFrame.fetch_add(1u, std::memory_order_relaxed);
            trace("BU%x ", ra);
            // The frame's first main-camera BeginUpdate: its packet buffer (one of two, swapped per frame) is set by
            // now, so the frame's packet bytes start here.
            // (The world map's first one comes before the packet buffer is open: scratchpad pointer 0; take the next.)
            const uint32_t spr = READ32(TOA_A(0x5D7990u)), sprBase = READ32(TOA_A(0x5D79ACu));
            if (!g_win && g_k != 1.0f && (spr & 0xFFFFC000u) == 0x70000000u && (sprBase & 0xFFFFC000u) == 0x70000000u && spr >= sprBase)
            {
                g_win = true;
                g_w0[0] = READ32(TOA_A(0x5D79B0u)), g_w0[1] = sprBase, g_w0[2] = spr;
                g_nRanges = 0;
            }
        }
        sub_001941F8_0x1941f8(rdram, ctx, runtime);
    }

    // The vertices are put back right after the handler, so it has to run to its end: a thread switch or an interrupt half way
    // left the rest of the call's vertices unsqueezed for one frame (parts of letters and numbers of the HUD drawn to the
    // right or left of their place). EeHold keeps the checkpoints inside from ending it; what still gets cut is counted.
    inline void runWhole(void (*orig)(uint8_t *, R5900Context *, PS2Runtime *), uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        static uint32_t cut = 0u;
        const uint32_t ra = GPR_U32(ctx, 31);
        {
            const ps2x::EeHold hold;
            orig(rdram, ctx, runtime);
        }
        if (ctx->pc != ra && (++cut <= 3u || cut % 100u == 0u))
            std::fprintf(stderr, "[widescreen] 2D draw calls cut half way: %u (at 0x%x): parts of one may show out of place\n", cut, ctx->pc);
    }

    // The battle's distortions (heat, wind, shock waves) draw pieces of a copy of the screen over their own place, a little displaced.
    // They belong to the 3D picture: squeezed like the HUD, each piece showed beside its place and the effect was cut into steps
    // with straight edges. Such a piece has a camera's texture and texture coordinates that are its screen position.
    inline bool screenPiece(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime, uint32_t verts, uint32_t n, float w, float h)
    {
        const uint32_t raster = toa::im2d::g_raster;
        if (raster == 0u || (READ8(ADD32(raster, 0x20u)) & 7u) != 5u || h <= 0.0f) // rwRASTERTYPECAMERATEXTURE
            return false;
        for (uint32_t i = 0; i < n; ++i)
        {
            const uint32_t v = verts + i * 0x40u;
            const float du = asFloat(READ32(v + 0x10u)) - asFloat(READ32(v)) / w, dv = asFloat(READ32(v + 0x14u)) - asFloat(READ32(v + 4u)) / h;
            if (!(du > -0.15f && du < 0.15f && dv > -0.15f && dv < 0.15f))
                return false;
        }
        return true;
    }

    // Im2D primitive handler wrapper: (a0 pipe, a1 0, a2 vertices, a3 count) or, indexed, (a2 vertices, a3 indices
    // u16, t0 index count).
    template <uint32_t kEntry, void (*kOrig)(uint8_t *, R5900Context *, PS2Runtime *), bool kIndexed>
    inline void im2dHandler(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        constexpr uint32_t kMaxVerts = 4096u;
        if (ctx->pc != kEntry)
            g_pcMiss.fetch_add(1u, std::memory_order_relaxed);
        if (!g_win)
            g_outWin.fetch_add(1u, std::memory_order_relaxed);
        if (ctx->pc != kEntry || g_k == 1.0f)
            return kOrig(rdram, ctx, runtime);
        const uint32_t cam = READ32(kCurCamera), mainCam = mainCamera(rdram, ctx, runtime);
        const uint32_t verts = GPR_U32(ctx, 6);
        uint32_t n = 0;
        if (kIndexed)
        {
            const uint32_t idx = GPR_U32(ctx, 7), ni = GPR_U32(ctx, 8);
            if (idx && ni <= 3u * kMaxVerts)
                for (uint32_t i = 0; i < ni; ++i)
                {
                    const uint32_t v = static_cast<uint32_t>(READ16(idx + 2u * i)) + 1u;
                    n = v > n ? v : n;
                }
        }
        else
            n = GPR_U32(ctx, 7);
        const uint32_t raster = cam ? READ32(ADD32(cam, 0x60u)) : 0u;
        const uint32_t w = raster ? READ32(ADD32(raster, 0x0Cu)) : 0u;
        if (!cam || cam != mainCam || !verts || n == 0u || n > kMaxVerts || w == 0u || w > 4096u)
        {
            g_im2dOther.fetch_add(1u, std::memory_order_relaxed);
            if (!g_probe || !g_win)
                return kOrig(rdram, ctx, runtime);
            const uint32_t from[3] = {READ32(TOA_A(0x5D79B0u)), READ32(TOA_A(0x5D79ACu)), READ32(TOA_A(0x5D7990u))};
            kOrig(rdram, ctx, runtime);
            g_hBlocks.fetch_add(countBlocks(rdram, ctx, runtime, from), std::memory_order_relaxed);
            addRange((from[0] + (from[2] - from[1])) & 0x1FFFFFFFu, chainPos(rdram, ctx, runtime));
            return;
        }
        static thread_local uint32_t saved[kMaxVerts];
        float lo = 1e30f, hi = -1e30f;
        for (uint32_t i = 0; i < n; ++i)
        {
            saved[i] = READ32(verts + i * 0x40u);
            const float x = asFloat(saved[i]);
            lo = x < lo ? x : lo, hi = x > hi ? x : hi;
        }
        uint32_t from[3] = {};
        if (g_probe)
            from[0] = READ32(TOA_A(0x5D79B0u)), from[1] = READ32(TOA_A(0x5D79ACu)), from[2] = READ32(TOA_A(0x5D7990u));
        const float c = 0.5f * static_cast<float>(w);
        // TOA_SCREEN_PIECES=shots (diagnosis): a picture of the fields that draw pieces of the screen, one in twelve.
        // TOA_SCREEN_PIECES=squeeze: as before they were told apart.
        static const std::string pieces = [] { const char *v = std::getenv("TOA_SCREEN_PIECES"); return std::string(v ? v : ""); }();
        const bool piece = hi - lo < 0.95f * static_cast<float>(w) &&
                           screenPiece(rdram, ctx, runtime, verts, n, static_cast<float>(w), static_cast<float>(READ32(ADD32(raster, 0x10u))));
        if (piece && !pieces.empty())
        {
            static uint64_t next = 0u;
            if (const uint64_t now = runtime->eeScheduler().currentVSyncTick(); now >= next)
                next = now + 12u, ps2x::savestate::g_shotRequested.store(1, std::memory_order_release);
        }
        // battle_panels.cpp: the end wave; and a piece of the screen itself drawn back where it was.
        const bool wide = toa::im2d::g_keepWhole || hi - lo >= 0.95f * static_cast<float>(w) || (piece && pieces != "squeeze");
        if (!wide)
            for (uint32_t i = 0; i < n; ++i)
                WRITE32(verts + i * 0x40u, asBits(c + (asFloat(saved[i]) - c) / g_k));
        runWhole(kOrig, rdram, ctx, runtime);
        if (!wide)
            for (uint32_t i = 0; i < n; ++i)
                WRITE32(verts + i * 0x40u, saved[i]);
        if (g_probe)
        {
            const uint32_t got = countBlocks(rdram, ctx, runtime, from);
            if (g_win) // counted like the frame scan: inside a frame's window only
            {
                g_hBlocks.fetch_add(got, std::memory_order_relaxed);
                addRange((from[0] + (from[2] - from[1])) & 0x1FFFFFFFu, chainPos(rdram, ctx, runtime));
            }
            if (g_trace && g_frames.load(std::memory_order_relaxed) == 60u)
            {
                static int lines = 0;
                if (lines++ < 12)
                    std::fprintf(stderr, "[ws-h] %06x n %u from %08x/%08x/%08x to %08x/%08x/%08x blocks %u\n", kEntry, n, from[0], from[1], from[2],
                                 READ32(TOA_A(0x5D79B0u)), READ32(TOA_A(0x5D79ACu)), READ32(TOA_A(0x5D7990u)), got);
            }
        }
        if (wide)
            g_im2dKept.fetch_add(1u, std::memory_order_relaxed);
        else
        {
            g_im2dSqueezed.fetch_add(1u, std::memory_order_relaxed);
            g_im2dVerts.fetch_add(n, std::memory_order_relaxed);
        }
    }

    // Im2D single line / triangle writers (0x1BACF0, 0x1BAE58; reached from RwIm2DRenderLine / RenderTriangle):
    // (a0 pipe, a1 0, a2.. one pointer per vertex).
    template <uint32_t kEntry, void (*kOrig)(uint8_t *, R5900Context *, PS2Runtime *), int kVerts>
    inline void im2dPtrHandler(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        if (ctx->pc != kEntry || g_k == 1.0f)
            return kOrig(rdram, ctx, runtime);
        const uint32_t cam = READ32(kCurCamera), mainCam = mainCamera(rdram, ctx, runtime);
        const uint32_t raster = cam ? READ32(ADD32(cam, 0x60u)) : 0u;
        const uint32_t w = raster ? READ32(ADD32(raster, 0x0Cu)) : 0u;
        uint32_t ptr[kVerts], saved[kVerts];
        bool okPtr = true;
        for (int i = 0; i < kVerts; ++i)
            ptr[i] = GPR_U32(ctx, 6 + i), okPtr = okPtr && ptr[i] != 0u;
        uint32_t from[3] = {};
        if (g_probe && g_win)
            from[0] = READ32(TOA_A(0x5D79B0u)), from[1] = READ32(TOA_A(0x5D79ACu)), from[2] = READ32(TOA_A(0x5D7990u));
        bool squeeze = false;
        if (cam && cam == mainCam && okPtr && w != 0u && w <= 4096u)
        {
            float lo = 1e30f, hi = -1e30f;
            for (int i = 0; i < kVerts; ++i)
            {
                saved[i] = READ32(ptr[i]);
                const float x = asFloat(saved[i]);
                lo = x < lo ? x : lo, hi = x > hi ? x : hi;
            }
            squeeze = !toa::im2d::g_keepWhole && hi - lo < 0.95f * static_cast<float>(w);
            (squeeze ? g_im2dSqueezed : g_im2dKept).fetch_add(1u, std::memory_order_relaxed);
        }
        else
            g_im2dOther.fetch_add(1u, std::memory_order_relaxed);
        const float c = 0.5f * static_cast<float>(w);
        if (squeeze)
            for (int i = 0; i < kVerts; ++i) // a vertex shared by two pointers is written once
            {
                bool dup = false;
                for (int j = 0; j < i; ++j)
                    dup = dup || ptr[j] == ptr[i];
                if (!dup)
                    WRITE32(ptr[i], asBits(c + (asFloat(saved[i]) - c) / g_k));
            }
        runWhole(kOrig, rdram, ctx, runtime);
        if (squeeze)
            for (int i = kVerts - 1; i >= 0; --i)
                WRITE32(ptr[i], saved[i]);
        if (squeeze)
            g_im2dVerts.fetch_add(static_cast<uint32_t>(kVerts), std::memory_order_relaxed);
        if (g_probe && g_win)
        {
            g_hBlocks.fetch_add(countBlocks(rdram, ctx, runtime, from), std::memory_order_relaxed);
            addRange((from[0] + (from[2] - from[1])) & 0x1FFFFFFFu, chainPos(rdram, ctx, runtime));
        }
    }

    inline void endUpdate(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        g_rdram = rdram;
        if (ctx->pc == TOA_A(0x194218u) && GPR_U32(ctx, 4) == mainCamera(rdram, ctx, runtime))
            trace("EU%x ", GPR_U32(ctx, 31));
        sub_00194218_0x194218(rdram, ctx, runtime);
    }

    inline void list2d(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        g_rdram = rdram;
        if (ctx->pc == k2DList)
        {
            g_2dCalls.fetch_add(1u, std::memory_order_relaxed);
            g_2dThisFrame.fetch_add(1u, std::memory_order_relaxed);
            trace("2D%u ", 0u);
        }
        sub_0033F630_0x33f630(rdram, ctx, runtime);
    }

    inline void frameEnd(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        g_rdram = rdram;
        if (ctx->pc == kFrameEnd)
            trace("FE%u ", 0u);
        sub_0032DEF0_0x32def0(rdram, ctx, runtime);
    }

    inline void showRaster(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        g_rdram = rdram;
        const bool mainShow = ctx->pc == kShowRaster && g_k != 1.0f && GPR_U32(ctx, 4) == mainCamera(rdram, ctx, runtime);
        if (mainShow && g_win)
        {
            g_win = false;
            if (g_probe)
                g_fBlocks.fetch_add(countBlocks(rdram, ctx, runtime, g_w0, true), std::memory_order_relaxed);
            g_nRanges = 0;
        }
        if (ctx->pc == kShowRaster && GPR_U32(ctx, 4) == mainCamera(rdram, ctx, runtime))
        {
            trace("SR%u", 0u);
            if (g_trace && g_frames.load(std::memory_order_relaxed) == 60u)
                dumpWindow(rdram, ctx, runtime);
            if (g_trace && g_traceLen)
            {
                std::fprintf(stderr, "[ws-ee] frame %u: %s\n", g_frames.load(), g_traceBuf);
                g_traceLen = 0;
            }
            const uint32_t n = g_frames.fetch_add(1u, std::memory_order_relaxed) + 1u;
            const bool has3d = g_mainBeginsThisFrame.exchange(0u, std::memory_order_relaxed) != 0u;
            const bool has2d = g_2dThisFrame.exchange(0u, std::memory_order_relaxed) != 0u;
            (has3d ? g_frames3d : g_framesNo3d).fetch_add(1u, std::memory_order_relaxed);
            if (has2d)
                g_frames2dList.fetch_add(1u, std::memory_order_relaxed);
            if (!has3d && !has2d)
                g_framesNo3dNo2d.fetch_add(1u, std::memory_order_relaxed);
            if (n % 100u == 0u)
                report("every 100 frames");
        }
        sub_00194270_0x194270(rdram, ctx, runtime);
    }

    inline float parseK(const char *v)
    {
        if (!v || !*v)
            return 1.0f;
        if (!std::strcmp(v, "16:9"))
            return (16.0f / 9.0f) / (4.0f / 3.0f);
        if (!std::strcmp(v, "21:9"))
            return (64.0f / 27.0f) / (4.0f / 3.0f);
        if (!std::strcmp(v, "32:9"))
            return (32.0f / 9.0f) / (4.0f / 3.0f);
        return 1.0f;
    }
} // namespace detail

// Before the runtime opens the GS: a wide mode presents the frame at its own ratio (letterbox / pillarbox when the
// window ratio differs; 16:9 on a 16:9 window fills it). Overrides toa.ini Aspect only while the knob is on.
inline void applyAspect()
{
    const char *mode = std::getenv("PS2X_WIDESCREEN");
    if (detail::parseK(mode) != 1.0f)
    {
#ifdef _WIN32
        _putenv_s("PS2X_ASPECT", mode);
#else
        setenv("PS2X_ASPECT", mode, 1);
#endif
    }
}

inline void install(PS2Runtime &runtime)
{
    using namespace detail;
    const char *mode = std::getenv("PS2X_WIDESCREEN");
    g_k = parseK(mode);
    const char *probe = std::getenv("PS2X_WIDESCREEN_PROBE");
    g_probe = probe && !std::strcmp(probe, "1");
    if (mode && *mode && g_k == 1.0f && std::strcmp(mode, "off") && std::strcmp(mode, "0"))
        std::fprintf(stderr, "[widescreen] PS2X_WIDESCREEN=%s not known (off | 16:9 | 21:9 | 32:9): off\n", mode);
    if (g_k == 1.0f && !g_probe)
        return;
    bool bound = runtime.replaceFunction(kSetViewWindow, &setViewWindow);
    bound = runtime.replaceFunction(kTransform, &transformPoint) && bound;
    bound = runtime.replaceFunction(kViewBuildPersp, &viewBuild<kViewBuildPersp, &sub_00193658_0x193658, true>) && bound;
    bound = runtime.replaceFunction(kViewBuildPar, &viewBuild<kViewBuildPar, &sub_00193D70_0x193d70, false>) && bound;
    bound = runtime.replaceFunction(kWorkerSky, &xfWorker<kWorkerSky, &sub_001B1E28_0x1b1e28>) && bound;
    bound = runtime.replaceFunction(kWorkerGeneric, &xfWorker<kWorkerGeneric, &sub_0018FD90_0x18fd90>) && bound;
    if (g_probe) // census and proof counters only
    {
        bound = runtime.replaceFunction(kBeginUpdate, &beginUpdate) && bound;
        bound = runtime.replaceFunction(k2DList, &list2d) && bound;
        bound = runtime.replaceFunction(kFrameEnd, &frameEnd) && bound;
        bound = runtime.replaceFunction(kShowRaster, &showRaster) && bound;
    }
    bound = runtime.replaceFunction(TOA_A(0x1BACF0u), &im2dPtrHandler<TOA_A(0x1BACF0u), &sub_001BACF0_0x1bacf0, 2>) && bound;
    bound = runtime.replaceFunction(TOA_A(0x1BAE58u), &im2dPtrHandler<TOA_A(0x1BAE58u), &sub_001BAE58_0x1bae58, 3>) && bound;
    bound = runtime.replaceFunction(TOA_A(0x1BB008u), &im2dHandler<TOA_A(0x1BB008u), &sub_001BB008_0x1bb008, false>) && bound;
    bound = runtime.replaceFunction(TOA_A(0x1BB398u), &im2dHandler<TOA_A(0x1BB398u), &sub_001BB398_0x1bb398, false>) && bound;
    bound = runtime.replaceFunction(TOA_A(0x1BB730u), &im2dHandler<TOA_A(0x1BB730u), &sub_001BB730_0x1bb730, false>) && bound;
    bound = runtime.replaceFunction(TOA_A(0x1BB9B8u), &im2dHandler<TOA_A(0x1BB9B8u), &sub_001BB9B8_0x1bb9b8, false>) && bound;
    bound = runtime.replaceFunction(TOA_A(0x1BBC68u), &im2dHandler<TOA_A(0x1BBC68u), &sub_001BBC68_0x1bbc68, false>) && bound;
    bound = runtime.replaceFunction(TOA_A(0x1BBEF0u), &im2dHandler<TOA_A(0x1BBEF0u), &sub_001BBEF0_0x1bbef0, true>) && bound;
    bound = runtime.replaceFunction(TOA_A(0x1BC2A0u), &im2dHandler<TOA_A(0x1BC2A0u), &sub_001BC2A0_0x1bc2a0, true>) && bound;
    bound = runtime.replaceFunction(TOA_A(0x1BC650u), &im2dHandler<TOA_A(0x1BC650u), &sub_001BC650_0x1bc650, true>) && bound;
    bound = runtime.replaceFunction(TOA_A(0x1BC910u), &im2dHandler<TOA_A(0x1BC910u), &sub_001BC910_0x1bc910, true>) && bound;
    bound = runtime.replaceFunction(TOA_A(0x1BCBE0u), &im2dHandler<TOA_A(0x1BCBE0u), &sub_001BCBE0_0x1bcbe0, true>) && bound;
    const char *tr = std::getenv("PS2X_WIDESCREEN_TRACE");
    g_trace = g_probe && tr && *tr == '1';
    if (g_trace)
        bound = runtime.replaceFunction(TOA_A(0x194218u), &endUpdate) && bound;
    std::fprintf(stderr, "[widescreen] %s: main camera view window x * %.4f (5 sites), 4:3 screen x at 5 transform sites, Im2D handler squeeze (%s)%s\n",
                 g_k == 1.0f ? "off" : mode, g_k, bound ? "bound" : "NOT all bound", g_probe ? "; census probe on" : "");
}
} // namespace toa::widescreen
