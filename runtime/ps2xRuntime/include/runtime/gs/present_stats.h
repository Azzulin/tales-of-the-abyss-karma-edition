// fps-cap-1214 (side build, log only): present interval statistics per window of 600 presents, one line each (printed with PS2X_PRESENT_LOG=1 only):
// "[present-stats] <who>: 600 presents (PS2X_PRESENT_STATS_N) in S s (R/s), interval ms p1 p10 p50 p99 max, U under one refresh (F ms), L ms p50 p99"
// interval = from the end of one present call to the end of the next; "under one refresh" = an interval shorter than the display's
// refresh period less 0.5 ms (with mailbox: two images inside one refresh, one of them never shown). L: post to present end (native
// show thread) or the present call (PCSX2's GS). One thread per object (no lock).
#pragma once

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace ps2x::present_stats
{
    // PS2X_PRESENT_LOG=1 (default off): print fps-cap-1214's periodic lines ([present-stats], the present grid lines, the native counter
    // line). It decides only whether a line is printed: the counts run and the presents are paced the same either way.
    inline bool logOn()
    {
        static const bool on = []
        {
            const char *v = std::getenv("PS2X_PRESENT_LOG");
            return v && *v && std::atoi(v) != 0;
        }();
        return on;
    }

    // The game monitor's refresh period (ms) from main.cpp's monitor check (or PS2X_PRESENT_FIFO_MONITOR_HZ), used where the host gives
    // none (the PCSX2 GS host: hostDisplayRefreshHz() is 0 there, so "under one refresh" was never counted). 0: unknown (the line says
    // "(0.000 ms)" and the packet's check fails on it).
    inline std::atomic<double> &monitorRefreshMs()
    {
        static std::atomic<double> value{0.0};
        return value;
    }

    class Window
    {
    public:
        explicit Window(const char *who, const char *latName) : m_who(who), m_latName(latName) {}

        void add(double endMs, double latMs, double refreshMs)
        {
            if (refreshMs <= 0.0)
                refreshMs = monitorRefreshMs().load(std::memory_order_relaxed);
            if (m_last >= 0.0)
            {
                const double iv = endMs - m_last;
                if (iv >= 0.0 && iv < 1000.0)
                {
                    m_iv.push_back(static_cast<float>(iv));
                    if (refreshMs > 0.0 && iv < refreshMs - 0.5)
                        ++m_under;
                }
            }
            if (m_first < 0.0)
                m_first = endMs;
            m_last = endMs;
            m_lat.push_back(static_cast<float>(latMs));
            m_refresh = refreshMs;
            if (m_iv.size() >= windowSize())
                flush();
        }

    private:
        // PS2X_PRESENT_STATS_N=<n> (tests, 10..100000): presents per line instead of 600 (the host's slow presents).
        static size_t windowSize()
        {
            static const size_t n = []
            {
                const char *v = std::getenv("PS2X_PRESENT_STATS_N");
                const long x = v && *v ? std::atol(v) : 600L;
                return static_cast<size_t>(x >= 10L && x <= 100000L ? x : 600L);
            }();
            return n;
        }
        static double q(std::vector<float> &v, double f)
        {
            if (v.empty())
                return 0.0;
            const size_t i = static_cast<size_t>(f * static_cast<double>(v.size() - 1u) + 0.5);
            std::nth_element(v.begin(), v.begin() + static_cast<std::ptrdiff_t>(i), v.end());
            return v[i];
        }
        void flush()
        {
            const double secs = (m_last - m_first) / 1000.0;
            const size_t n = m_iv.size();
            const double mx = *std::max_element(m_iv.begin(), m_iv.end());
            if (logOn())
                std::fprintf(stderr, "[present-stats] %s: %zu presents in %.2f s (%.1f/s), interval ms p1 %.2f p10 %.2f p50 %.2f p99 %.2f max %.2f, "
                                     "%u under one refresh (%.3f ms), %s ms p50 %.2f p99 %.2f\n",
                         m_who, n, secs, secs > 0.0 ? static_cast<double>(n) / secs : 0.0, q(m_iv, 0.01), q(m_iv, 0.10), q(m_iv, 0.50), q(m_iv, 0.99), mx,
                         m_under, m_refresh, m_latName, q(m_lat, 0.50), q(m_lat, 0.99));
            m_iv.clear();
            m_lat.clear();
            m_under = 0;
            m_first = m_last;
        }

        const char *m_who;
        const char *m_latName;
        std::vector<float> m_iv, m_lat;
        double m_first = -1.0, m_last = -1.0, m_refresh = 0.0;
        uint32_t m_under = 0;
    };
} // namespace ps2x::present_stats
