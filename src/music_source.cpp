#include "music_source.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstring>
#include <fstream>

#include "battle_files.h"
#include "fmv/adx.h"

// The decoders raylib brings along (public domain). Its library has them with these names already, but not FLAC: these are this file's own.
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#endif
#define DRWAV_API static
#define DRWAV_PRIVATE static
#define DR_WAV_NO_STDIO
#define DR_WAV_IMPLEMENTATION
#include "external/dr_wav.h"
#define DRMP3_API static
#define DRMP3_PRIVATE static
#define DR_MP3_NO_STDIO
#define DR_MP3_IMPLEMENTATION
#include "external/dr_mp3.h"
#define DRFLAC_API static
#define DRFLAC_PRIVATE static
#define DR_FLAC_NO_STDIO
#define DR_FLAC_IMPLEMENTATION
#include "external/dr_flac.h"
#define STB_VORBIS_HEADER_ONLY
#include "external/stb_vorbis.c"
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

namespace toa::music_source
{
namespace
{
constexpr uint32_t kRate = 48000u;
constexpr float kLikeTheDisc = -14.0f; // LUFS
constexpr double kPi = 3.14159265358979323846;

// CRI's ADX (type 3: 18 bytes of 32 samples, channel by channel), with the loop its header names. All of the disc's are 48 kHz.
class Disc final : public Source
{
public:
    bool open(const std::string &file)
    {
        m_file = file;
        std::vector<uint8_t> head;
        if (file.empty() || !battle_files::readFrom("TO7BGM.CVM", file, head, 0u, 0x40u) || head.size() < 0x40u)
            return false;
        auto be32 = [&](size_t at) { return uint32_t(head[at]) << 24 | uint32_t(head[at + 1u]) << 16 | uint32_t(head[at + 2u]) << 8 | head[at + 3u]; };
        m_channels = head[7];
        if (head[0] != 0x80u || head[4] != 3u || head[5] != 18u || head[6] != 4u || m_channels < 1u || m_channels > 2u || be32(8u) != kRate)
            return false;
        m_at = (uint32_t(head[2]) << 8 | head[3]) + 4u;
        fmv::AdxDecoder::coefficients(uint32_t(head[16]) << 8 | head[17], kRate, fmv::AdxDecoder::Formula::Cri, m_c1, m_c2);
        const bool loops = head[18] == 4u && m_at >= 0x38u && be32(0x24u) == 1u && be32(0x30u) > be32(0x28u);
        m_loopStart = loops ? be32(0x28u) : 0u;
        m_loopByte = loops ? be32(0x2Cu) : m_at;
        m_end = loops ? be32(0x30u) : be32(12u);
        return m_end != 0u;
    }
    bool decode(std::vector<int16_t> &out) override
    {
        const uint32_t unit = 18u * m_channels;
        if (m_block.empty() || m_from + unit > m_block.size())
        {
            if (!battle_files::readFrom("TO7BGM.CVM", m_file, m_block, m_at, 0x10000u / unit * unit) || m_block.size() < unit)
                return false;
            m_from = 0u;
        }
        int16_t pcm[2][32];
        for (uint32_t c = 0; c < m_channels; ++c)
        {
            const uint8_t *f = &m_block[m_from + 18u * c];
            const int scale = (f[0] << 8 | f[1]) + 1;
            for (uint32_t i = 0; i < 32u; ++i)
            {
                int d = i & 1u ? f[2u + i / 2u] & 15 : f[2u + i / 2u] >> 4;
                d = d >= 8 ? d - 16 : d;
                const int v = std::clamp(d * scale + ((m_c1 * m_history[c][0] + m_c2 * m_history[c][1]) >> 12), -32768, 32767);
                m_history[c][1] = m_history[c][0], m_history[c][0] = v;
                pcm[c][i] = static_cast<int16_t>(v);
            }
        }
        const uint32_t n = std::min(32u, m_end - m_sample);
        for (uint32_t i = 0; i < n; ++i)
            out.push_back(pcm[0][i]), out.push_back(pcm[m_channels - 1u][i]);
        m_sample += n;
        m_from += unit, m_at += unit;
        if (m_sample >= m_end)
        {
            ++m_rounds;
            m_sample = m_loopStart, m_at = m_loopByte;
            m_block.clear();
        }
        return true;
    }

private:
    std::string m_file;
    std::vector<uint8_t> m_block;
    size_t m_from = 0u;
    uint32_t m_channels = 2u, m_at = 0u, m_sample = 0u, m_end = 0u, m_loopStart = 0u, m_loopByte = 0u;
    int m_c1 = 0, m_c2 = 0, m_history[2][2]{};
};

// ---- The player's files. One of the four, as float frames at its own rate.
class Decoder
{
public:
    ~Decoder()
    {
        if (m_kind == Wav)
            drwav_uninit(&m_wav);
        else if (m_kind == Mp3)
            drmp3_uninit(&m_mp3);
        else if (m_flac)
            drflac_close(m_flac);
        else if (m_ogg)
            stb_vorbis_close(m_ogg);
    }
    bool open(std::vector<uint8_t> bytes)
    {
        m_bytes = std::move(bytes);
        const size_t n = m_bytes.size();
        const uint8_t *d = m_bytes.data();
        // By what is inside: an extension may be wrong.
        if (n > 12u && (std::memcmp(d, "RIFF", 4) == 0 || std::memcmp(d, "RF64", 4) == 0) && drwav_init_memory(&m_wav, d, n, nullptr))
            m_kind = Wav, m_channels = m_wav.channels, m_rate = m_wav.sampleRate;
        else if (n > 4u && std::memcmp(d, "fLaC", 4) == 0 && (m_flac = drflac_open_memory(d, n, nullptr)) != nullptr)
            m_kind = Flac, m_channels = m_flac->channels, m_rate = m_flac->sampleRate;
        else if (int error = 0; n > 4u && n < 0x7FFFFFFFu && std::memcmp(d, "OggS", 4) == 0 && (m_ogg = stb_vorbis_open_memory(d, static_cast<int>(n), &error, nullptr)) != nullptr)
        {
            const stb_vorbis_info info = stb_vorbis_get_info(m_ogg);
            m_kind = Ogg, m_channels = static_cast<uint32_t>(info.channels), m_rate = info.sample_rate;
        }
        else if (n > 128u && drmp3_init_memory(&m_mp3, d, n, nullptr))
            m_kind = Mp3, m_channels = m_mp3.channels, m_rate = m_mp3.sampleRate;
        return m_kind != None && m_channels >= 1u && m_channels <= 8u && m_rate >= 8000u && m_rate <= 384000u;
    }
    uint32_t rate() const { return m_rate; }

    size_t read(std::vector<float> &stereo) // appends up to 1024 frames; 0: the end
    {
        std::array<float, 1024u * 8u> in;
        size_t n = 0u;
        if (m_kind == Wav)
            n = static_cast<size_t>(drwav_read_pcm_frames_f32(&m_wav, 1024u, in.data()));
        else if (m_kind == Flac)
            n = static_cast<size_t>(drflac_read_pcm_frames_f32(m_flac, 1024u, in.data()));
        else if (m_kind == Mp3)
            n = static_cast<size_t>(drmp3_read_pcm_frames_f32(&m_mp3, 1024u, in.data()));
        else
            n = static_cast<size_t>(std::max(0, stb_vorbis_get_samples_float_interleaved(m_ogg, static_cast<int>(m_channels), in.data(), static_cast<int>(1024u * m_channels))));
        for (size_t i = 0; i < n; ++i)
        {
            const float *f = &in[i * m_channels];
            float l = f[0], r = m_channels > 1u ? f[1] : f[0];
            if (m_channels >= 5u) // the middle and the back, softer
                l = (l + 0.7f * f[2] + 0.7f * f[m_channels - 2u]) * 0.6f, r = (r + 0.7f * f[2] + 0.7f * f[m_channels - 1u]) * 0.6f;
            stereo.push_back(std::isfinite(l) ? l : 0.0f), stereo.push_back(std::isfinite(r) ? r : 0.0f);
        }
        return n;
    }
    void rewind()
    {
        if (m_kind == Wav)
            drwav_seek_to_pcm_frame(&m_wav, 0u);
        else if (m_kind == Flac)
            drflac_seek_to_pcm_frame(m_flac, 0u);
        else if (m_kind == Mp3)
            drmp3_seek_to_pcm_frame(&m_mp3, 0u);
        else if (m_kind == Ogg)
            stb_vorbis_seek_start(m_ogg);
    }

private:
    enum { None, Wav, Mp3, Flac, Ogg } m_kind = None;
    std::vector<uint8_t> m_bytes;
    drwav m_wav{};
    drmp3 m_mp3{};
    drflac *m_flac = nullptr;
    stb_vorbis *m_ogg = nullptr;
    uint32_t m_channels = 0u, m_rate = 0u;
};

// To 48 kHz: a windowed sinc of 48 taps in 512 phases, the phase between two of them blended; cut below the lower rate's half.
class Resampler
{
public:
    explicit Resampler(uint32_t from) : m_step(static_cast<double>(from) / kRate)
    {
        const double cut = std::min(1.0, 1.0 / m_step) * 0.94;
        for (int p = 0; p <= kPhases; ++p)
        {
            double sum = 0.0;
            for (int t = 0; t < kTaps; ++t)
            {
                const double x = t - (kTaps / 2 - 1) - static_cast<double>(p) / kPhases, w = x / (kTaps / 2);
                const double sinc = std::abs(x) < 1e-9 ? 1.0 : std::sin(kPi * cut * x) / (kPi * cut * x);
                const double window = std::abs(w) >= 1.0 ? 0.0 : 0.42 + 0.5 * std::cos(kPi * w) + 0.08 * std::cos(2.0 * kPi * w);
                m_table[p][t] = static_cast<float>(sinc * window), sum += sinc * window;
            }
            for (float &v : m_table[p])
                v = static_cast<float>(v / sum);
        }
        m_in.assign((kTaps / 2 - 1) * 2u, 0.0f);
    }
    std::vector<float> &in() { return m_in; }
    void run(std::vector<float> &out)
    {
        while (static_cast<size_t>(m_at) + kTaps <= m_in.size() / 2u)
        {
            const size_t base = static_cast<size_t>(m_at);
            const double phase = (m_at - static_cast<double>(base)) * kPhases;
            const int p = static_cast<int>(phase);
            const float f = static_cast<float>(phase - p);
            float l = 0.0f, r = 0.0f;
            for (int t = 0; t < kTaps; ++t)
            {
                const float w = m_table[p][t] + (m_table[p + 1][t] - m_table[p][t]) * f;
                l += w * m_in[(base + t) * 2u], r += w * m_in[(base + t) * 2u + 1u];
            }
            out.push_back(l), out.push_back(r);
            m_at += m_step;
        }
        const size_t used = std::min(static_cast<size_t>(m_at), m_in.size() / 2u);
        m_in.erase(m_in.begin(), m_in.begin() + static_cast<ptrdiff_t>(used * 2u));
        m_at -= static_cast<double>(used);
    }

private:
    static constexpr int kTaps = 48, kPhases = 512;
    double m_step, m_at = 0.0;
    std::array<std::array<float, kTaps>, kPhases + 1> m_table;
    std::vector<float> m_in;
};

class File final : public Source
{
public:
    bool open(const std::filesystem::path &file)
    {
        std::ifstream f(file, std::ios::binary | std::ios::ate);
        const std::streamoff size = f ? static_cast<std::streamoff>(f.tellg()) : 0;
        if (size < 64 || size > std::streamoff{1} << 30)
            return false;
        std::vector<uint8_t> bytes(static_cast<size_t>(size));
        f.seekg(0);
        if (!f.read(reinterpret_cast<char *>(bytes.data()), size) || !m_decoder.open(std::move(bytes)))
            return false;
        if (m_decoder.rate() != kRate)
            m_resampler = std::make_unique<Resampler>(m_decoder.rate());
        return true;
    }
    bool decode(std::vector<int16_t> &out) override
    {
        m_mix.clear();
        std::vector<float> &in = m_resampler ? m_resampler->in() : m_mix;
        if (m_decoder.read(in) == 0u)
        {
            if (!m_any)
                return false; // nothing in it at all
            m_any = false;
            ++m_rounds;
            m_decoder.rewind();
            return true;
        }
        m_any = true;
        if (m_resampler)
            m_resampler->run(m_mix);
        for (float v : m_mix)
            out.push_back(static_cast<int16_t>(std::lrintf(std::clamp(v * m_gain, -1.0f, 1.0f) * 32767.0f)));
        return true;
    }
    void setGain(float gain) { m_gain = gain; }
    void louder(float by) override { m_gain *= by; }
    void restart() { m_decoder.rewind(), m_rounds = 0u, m_any = false; }

private:
    Decoder m_decoder;
    std::unique_ptr<Resampler> m_resampler;
    std::vector<float> m_mix;
    float m_gain = 1.0f;
    bool m_any = false;
};
} // namespace

Loudness measure(Source &source, uint32_t seconds)
{
    // BS.1770's two filters at 48 kHz.
    constexpr double kShelf[5] = {1.53512485958697, -2.69169618940638, 1.19839281085285, -1.69065929318241, 0.73248077421585};
    constexpr double kHigh[5] = {1.0, -2.0, 1.0, -1.99004745483398, 0.99007225036621};
    double s[2][2][2]{}; // by channel and filter
    auto filter = [&](double x, int c, int i, const double *k) {
        double *z = s[c][i];
        const double y = k[0] * x + z[0];
        z[0] = k[1] * x - k[3] * y + z[1], z[1] = k[2] * x - k[4] * y;
        return y;
    };
    std::vector<double> quarters; // of 100 ms; a block is four of them
    std::vector<int16_t> pcm;
    double sum = 0.0;
    uint32_t n = 0u;
    Loudness out;
    while (source.rounds() == 0u && quarters.size() < seconds * 10u)
    {
        pcm.clear();
        if (!source.decode(pcm))
            break;
        for (size_t i = 0; i + 1u < pcm.size(); i += 2u)
        {
            for (int c = 0; c < 2; ++c)
            {
                const double x = pcm[i + c] / 32768.0;
                out.peak = std::max(out.peak, static_cast<float>(std::abs(x)));
                const double y = filter(filter(x, c, 0, kShelf), c, 1, kHigh);
                sum += y * y;
            }
            if (++n == kRate / 10u)
                quarters.push_back(sum / n), sum = 0.0, n = 0u;
        }
    }
    std::vector<double> blocks;
    for (size_t i = 0; i + 4u <= quarters.size(); ++i)
        blocks.push_back((quarters[i] + quarters[i + 1u] + quarters[i + 2u] + quarters[i + 3u]) / 4.0);
    auto mean = [&](double above) {
        double total = 0.0;
        size_t count = 0u;
        for (double b : blocks)
            if (b > above)
                total += b, ++count;
        return count != 0u ? total / static_cast<double>(count) : 0.0;
    };
    const double quiet = std::pow(10.0, (-70.0 + 0.691) / 10.0), first = mean(quiet), last = mean(std::max(quiet, first * 0.1));
    if (last > 0.0)
        out.lufs = static_cast<float>(-0.691 + 10.0 * std::log10(last));
    return out;
}

std::unique_ptr<Source> ofDisc(const std::string &file)
{
    auto disc = std::make_unique<Disc>();
    return disc->open(file) ? std::move(disc) : nullptr;
}

std::unique_ptr<Source> ofFile(const std::filesystem::path &path, float &known)
{
    auto file = std::make_unique<File>();
    if (!file->open(path))
        return nullptr;
    if (known <= 0.0f)
    {
        const Loudness l = measure(*file, 1200u);
        file->restart();
        // Never louder than its own peaks allow, and a quiet file not lifted out of all proportion.
        known = l.lufs <= -69.0f ? 1.0f : std::clamp(std::min(std::pow(10.0f, (kLikeTheDisc - l.lufs) / 20.0f), 0.98f / std::max(l.peak, 0.01f)), 0.05f, 4.0f);
    }
    file->setGain(known);
    return file;
}

bool playable(const std::filesystem::path &file)
{
    std::string e = file.extension().string();
    for (char &c : e)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return e == ".mp3" || e == ".ogg" || e == ".flac" || e == ".wav";
}
} // namespace toa::music_source
