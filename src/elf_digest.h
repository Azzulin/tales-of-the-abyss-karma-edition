#pragma once

#include <cstddef>
#include <string>

// es-core-1214: SHA-1 of the running executable image (the disc folder's boot ELF that loadELF read), written into
// save states (state_image: a state of another executable is refused).
namespace toa::elf_digest
{
    // SHA-1 (FIPS 180-4) of a buffer, 40 lower-case hex.
    std::string sha1Hex(const unsigned char *data, size_t size);

    // The running ELF's SHA-1 (read once after loadELF, cached); empty when the file cannot be read.
    const std::string &runningElfSha1();
}
