#include "battle_files.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <mutex>
#include <unordered_map>

#include "runtime/ps2_cd_image.h"

namespace toa::battle_files
{
// ---- The disc: a .CVM holds an ISO 9660 volume with its files in the root.
bool read(const std::string &name, std::vector<uint8_t> &out, uint32_t offset, uint32_t length)
{
    return readFrom("TO7BTL.CVM", name, out, offset, length);
}

bool readFrom(const std::string &archive, const std::string &name, std::vector<uint8_t> &out, uint32_t offset, uint32_t length)
{
    static std::mutex mutex; // the index of the story's scripts is read on a thread of its own
    static std::unordered_map<std::string, std::unordered_map<std::string, std::pair<uint64_t, uint32_t>>> archives;
    const std::lock_guard<std::mutex> lock(mutex);
    std::unordered_map<std::string, std::pair<uint64_t, uint32_t>> &files = archives[archive];
    PS2CdImage &image = PS2CdImage::instance();
    if (files.empty())
    {
        PS2CdImage::Entry cvm;
        if (!image.ensureOpenFromIoPaths() || !image.find("cdrom0:\\" + archive + ";1", cvm) || cvm.directory)
            return false;
        const uint64_t start = uint64_t{cvm.lba} * PS2CdImage::kSectorSize;
        std::vector<uint8_t> head(0x20000u);
        if (!image.read(start, head.data(), head.size()))
            return false;
        static const uint8_t kId[6] = {1, 'C', 'D', '0', '0', '1'};
        size_t at = 0u;
        for (; at + 6u <= head.size() && std::memcmp(&head[at], kId, 6u) != 0; ++at)
        {
        }
        if (at + 6u > head.size() || at < 16u * PS2CdImage::kSectorSize)
            return false;
        const uint64_t volume = start + at - 16u * PS2CdImage::kSectorSize;
        const uint8_t *pvd = &head[at];
        uint32_t rootLba = 0u, rootSize = 0u;
        std::memcpy(&rootLba, pvd + 156 + 2, 4u);
        std::memcpy(&rootSize, pvd + 156 + 10, 4u);
        std::vector<uint8_t> dir(rootSize);
        if (!image.read(volume + uint64_t{rootLba} * PS2CdImage::kSectorSize, dir.data(), dir.size()))
            return false;
        for (size_t o = 0u; o < dir.size();)
        {
            const uint8_t length = dir[o];
            if (length == 0u)
            {
                o = (o / PS2CdImage::kSectorSize + 1u) * PS2CdImage::kSectorSize;
                continue;
            }
            uint32_t lba = 0u, size = 0u;
            std::memcpy(&lba, &dir[o + 2], 4u);
            std::memcpy(&size, &dir[o + 10], 4u);
            std::string file(reinterpret_cast<const char *>(&dir[o + 33]), dir[o + 32]);
            file = file.substr(0, file.find(';'));
            if ((dir[o + 25] & 2u) == 0u)
                files[file] = {volume + uint64_t{lba} * PS2CdImage::kSectorSize, size};
            o += length;
        }
    }
    const auto it = files.find(name);
    if (it == files.end() || offset > it->second.second)
        return false;
    out.resize(length ? std::min<uint64_t>(length, it->second.second - offset) : it->second.second - offset);
    return image.read(it->second.first + offset, out.data(), out.size());
}

// The Tales SLZ container: u8 type (0 stored, 1 LZSS, 3 LZSS and runs), u32 packed size, u32 unpacked size.
bool unpack(const std::vector<uint8_t> &in, std::vector<uint8_t> &out)
{
    if (in.size() < 9u)
        return false;
    const uint8_t type = in[0];
    uint32_t packed = 0u, size = 0u;
    std::memcpy(&packed, &in[1], 4u);
    std::memcpy(&size, &in[5], 4u);
    size_t s = 9u;
    const size_t e = std::min<size_t>(in.size(), s + packed);
    out.clear();
    out.reserve(size);
    if (type == 0u)
    {
        if (in.size() < 9u + size)
            return false;
        out.assign(in.begin() + 9, in.begin() + 9 + size);
        return true;
    }
    if (type != 1u && type != 3u)
        return false;
    // The window the game's decoders start from (0x335560, 0x3351E0), not zeros: 256 runs of n,0,n,0,n,0,n,0, then 256 runs
    // of n,FF,n,FF,n,FF,n. With zeros a few bytes come out wrong: the frame count of Luke's first animation was 0.
    std::array<uint8_t, 4096> ring{};
    for (uint32_t n = 0, p = 0; n < 512u; ++n)
        for (uint32_t k = 0; k < (n < 256u ? 8u : 7u); ++k)
            ring[p++] = (k & 1u) == 0u ? static_cast<uint8_t>(n) : n < 256u ? 0u : 0xFFu;
    uint32_t w = type == 1u ? 0xFEEu : 0xFEFu, flags = 0u;
    auto put = [&](uint8_t v) {
        out.push_back(v);
        ring[w] = v;
        w = (w + 1u) & 4095u;
    };
    while (out.size() < size && s < e)
    {
        flags >>= 1;
        if (!(flags & 0x100u))
            flags = in[s++] | 0xFF00u;
        if (flags & 1u)
        {
            if (s >= e)
                break;
            put(in[s++]);
            continue;
        }
        if (s + 1u >= e)
            break;
        const uint8_t a = in[s], b = in[s + 1];
        s += 2u;
        const uint32_t p = a | ((b & 0xF0u) << 4);
        uint32_t n = (b & 15u) + 3u;
        if (type == 3u && (b & 15u) == 15u)
        {
            uint8_t v = a;
            if ((b >> 4) == 0u)
            {
                n = a + 19u;
                v = s < e ? in[s++] : 0u;
            }
            else
                n = (b >> 4) + 3u;
            for (uint32_t i = 0; i < n; ++i)
                put(v);
        }
        else
            for (uint32_t i = 0; i < n; ++i)
                put(ring[(p + i) & 4095u]);
    }
    out.resize(size);
    return true;
}
} // namespace toa::battle_files
