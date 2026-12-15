#include "elf_digest.h"

#include "ps2_runtime.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>

namespace
{
    // SHA-1 of a file (at most 64 MB); empty when it cannot be read.
    std::string fileSha1(const std::filesystem::path &path)
    {
        std::ifstream in(path, std::ios::binary | std::ios::ate);
        if (!in)
            return {};
        const std::streamoff size = in.tellg();
        if (size < 0 || size > (64 << 20))
            return {};
        std::vector<unsigned char> data(static_cast<size_t>(size));
        in.seekg(0);
        if (size > 0 && !in.read(reinterpret_cast<char *>(data.data()), size))
            return {};
        return toa::elf_digest::sha1Hex(data.data(), data.size());
    }

}

namespace toa::elf_digest
{
    // SHA-1 (FIPS 180-4), lower-case hex. Own copy: the Mac build has no launcher/disc.cpp.
std::string sha1Hex(const unsigned char *data, size_t size)
{
    uint32_t h[5] = {0x67452301u, 0xEFCDAB89u, 0x98BADCFEu, 0x10325476u, 0xC3D2E1F0u};
    const auto rotl = [](uint32_t v, int b) { return v << b | v >> (32 - b); };
    const auto block = [&](const unsigned char *p) {
        uint32_t w[80];
        for (int i = 0; i < 16; ++i)
            w[i] = uint32_t{p[4 * i]} << 24 | uint32_t{p[4 * i + 1]} << 16 | uint32_t{p[4 * i + 2]} << 8 | p[4 * i + 3];
        for (int i = 16; i < 80; ++i)
            w[i] = rotl(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
        for (int i = 0; i < 80; ++i)
        {
            uint32_t f, k;
            if (i < 20)
                f = (b & c) | (~b & d), k = 0x5A827999u;
            else if (i < 40)
                f = b ^ c ^ d, k = 0x6ED9EBA1u;
            else if (i < 60)
                f = (b & c) | (b & d) | (c & d), k = 0x8F1BBCDCu;
            else
                f = b ^ c ^ d, k = 0xCA62C1D6u;
            const uint32_t t = rotl(a, 5) + f + e + k + w[i];
            e = d, d = c, c = rotl(b, 30), b = a, a = t;
        }
        h[0] += a, h[1] += b, h[2] += c, h[3] += d, h[4] += e;
    };
    size_t i = 0;
    for (; i + 64 <= size; i += 64)
        block(data + i);
    unsigned char tail[128] = {};
    const size_t rest = size - i;
    std::memcpy(tail, data + i, rest);
    tail[rest] = 0x80;
    const size_t padded = rest < 56 ? 64 : 128;
    const uint64_t bits = uint64_t{size} * 8u;
    for (int k = 0; k < 8; ++k)
        tail[padded - 1 - k] = static_cast<unsigned char>(bits >> (8 * k));
    block(tail);
    if (padded == 128)
        block(tail + 64);
    char hex[41];
    for (int k = 0; k < 5; ++k)
        std::snprintf(hex + 8 * k, 9, "%08x", h[k]);
    return std::string(hex, 40);
}


const std::string &runningElfSha1()
{
    static const std::string digest = fileSha1(PS2Runtime::getIoPaths().elfPath);
    return digest;
}
}
