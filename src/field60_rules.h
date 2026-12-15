// field60 load guard (l28): the judgment of one 60-frame window at 60 ticks, pure (no clock, no I/O), so a unit test can
// feed it window sequences. A late window (frames that missed their vblank, or a mean over 17 ms: the visible symptom)
// counts toward a fall-back only when sustained: kSustainLate late windows within the last kSustainSpan (PC
// guard-fix-1212: one late window in the warehouse, EE need 14.3 ms while forced 60 holds 100 %, held the map at 30). A
// real consequence falls back at once: the sound (an underrun / missing frames / a time-stretch start), kHitchMax frames
// over two vblanks in one window, or a stall (3 frames in a row over twice the late limit; teaches nothing). The stage is
// judged by the EE's need (CPU without the IOP join spin + IOP join wait per frame), not the frame's wall time, which
// also holds GS / VU blocking.
// l29 warm-up (PC guard-fix-1212 l28: the first visit right after a state load ran CPU 17-18 ms per tick for ~20-25 s,
// a returning session ~4-6 s, then ~13): for kWarmUpS after a state load or a map entry only an underrun or a stall falls
// back, and nothing in the warm-up teaches, counts toward a lock or toward the sustained history.
// l30 (PC l29: Engeve, GS-bound, bounced 4 times on "warm-up: teaches nothing" with 20-28 of 60 frames late and the sound
// at speed 0.79-0.94): the warm-up shields only EE-late / mildly slow windows and only the first underrun fall-back of a
// visit. A GS-bound signal (the stage GS / present and >= 1/3 of the frames late, or the 2nd window of the visit with the
// sound under speed 0.9) is judged as outside the warm-up, and a confirmed fall-back with that signal keeps the map at 30
// at once (lockNow), so a GS-bound map settles after one bounce.
#pragma once
#include <bit>
#include <cstdint>

namespace toa::field60::rules
{
constexpr int kLateMax = 6;        // more late frames than this in a 60-frame window: a late window
constexpr double kMeanMax = 17.0;  // a mean frame over this runs under ~98 % of real time: a late window
constexpr int kSustainLate = 2, kSustainSpan = 4;
constexpr int kHitchMax = 3;       // frames over kHitchMs in one window: visible double frames
constexpr double kHitchMs = 34.0;
constexpr double kFrame60Ms = 1000.0 / 60.0;
constexpr double kWarmUpS = 30.0;
constexpr double kGsSlowSpeed = 0.9; // the sound's speed under this in a GS / present-late window: a GS-bound signal
constexpr int kGsSlowWindows = 2;

struct Window
{
    int frames = 60, late = 0, hitches = 0;
    double mean = 16.68, cpu = 0.0, join = 0.0; // cpu / join: per frame, ms
    bool stall = false, audio = false;
    bool warm = false, underrun = false; // l29: inside the warm-up; the sound verdict is an underrun (not speed / stretch)
    double speed = 1.0;                  // l30: the sound's speed at the window's end
};

// l30: per map visit (reset with the warm-up): underrun fall-backs the warm-up shielded, slow GS-late windows seen.
struct Visit
{
    int warmFalls = 0, slowGs = 0;
};

enum class Kind { Good, LateIgnored, FallBack };
enum class Why { None, Late, Sustained, Audio, Hitches, Stall, Warm, WarmUnderrun };

struct Verdict
{
    Kind kind = Kind::Good;
    Why why = Why::None;
    bool eeStage = false;   // the EE's need is over a 60-tick frame
    bool confirmed = false; // counts toward the map's lock
    bool teach = false;     // moves the learned ratio (capped)
    bool lockNow = false;   // l30: a confirmed GS-bound fall-back: keep the map at 30 at once
    bool gsBound = false;   // l30: the window shows the GS-bound signal
    int lateRecent = 0;     // late windows of the last kSustainSpan, this one included
};

inline double need(const Window &w) { return w.cpu + w.join; }

// hist: the late flags of the last windows since the step up (bit 0 = this window), reset on a step up / fall-back.
// visit: the map visit's warm-up counters (reset on a map entry / state load).
inline Verdict judge(uint32_t &hist, const Window &w, Visit &visit)
{
    Verdict v;
    const bool lateWin = !w.stall && (w.late > kLateMax || w.mean > kMeanMax);
    v.eeStage = need(w) > kFrame60Ms;
    const bool slow = !v.eeStage && !w.stall && w.speed < kGsSlowSpeed;
    if (slow)
        ++visit.slowGs;
    v.gsBound = !v.eeStage && !w.stall && (w.late * 3 >= w.frames || (slow && visit.slowGs >= kGsSlowWindows));
    if (w.warm && !v.gsBound)
    {
        v.lateRecent = std::popcount(hist);
        if (w.stall || (w.underrun && visit.warmFalls == 0))
        {
            v.kind = Kind::FallBack;
            v.why = w.stall ? Why::Stall : Why::WarmUnderrun;
            if (!w.stall)
                ++visit.warmFalls;
            return v; // nothing confirmed, nothing taught, the history untouched
        }
        if (!w.underrun)
        {
            if (lateWin || w.audio || w.hitches >= kHitchMax)
            {
                v.kind = Kind::LateIgnored;
                v.why = Why::Warm;
            }
            return v;
        }
        // a second underrun in the visit's warm-up: a normal fall-back (below)
    }
    hist = ((hist << 1) | (lateWin ? 1u : 0u)) & ((1u << kSustainSpan) - 1u);
    v.lateRecent = std::popcount(hist);
    v.why = w.stall ? Why::Stall : w.audio ? Why::Audio : w.hitches >= kHitchMax ? Why::Hitches
          : v.lateRecent >= kSustainLate ? Why::Sustained : lateWin ? Why::Late : Why::None;
    if (v.why == Why::None)
        return v;
    if (v.why == Why::Late)
    {
        v.kind = Kind::LateIgnored;
        return v;
    }
    v.kind = Kind::FallBack;
    v.confirmed = v.why != Why::Stall;
    v.teach = v.confirmed && v.eeStage && w.frames >= 20;
    v.lockNow = v.confirmed && v.gsBound;
    return v;
}

// The l28 form (no warm-up counters kept by the caller).
inline Verdict judge(uint32_t &hist, const Window &w)
{
    Visit visit;
    return judge(hist, w, visit);
}

inline const char *whyName(Why y)
{
    switch (y)
    {
    case Why::Late: return "late window";
    case Why::Sustained: return "sustained";
    case Why::Audio: return "audio";
    case Why::Hitches: return "frames over two vblanks";
    case Why::Stall: return "stall, teaches nothing";
    case Why::Warm: return "warm-up";
    case Why::WarmUnderrun: return "warm-up underrun";
    default: return "none";
    }
}
} // namespace toa::field60::rules
