#pragma once
#include <cstdint>
#include <string>
#include <vector>

// The battle's files read by the host from the disc image (TO7BTL.CVM's root), and the game's SLZ packing.
namespace toa::battle_files
{
// name: as on the disc, upper case ("BTL_LUK00.SLZ"); length 0: to the file's end.
bool read(const std::string &name, std::vector<uint8_t> &out, uint32_t offset = 0u, uint32_t length = 0u);
// The same from another archive ("TO7MAP.CVM"). Any thread.
bool readFrom(const std::string &archive, const std::string &name, std::vector<uint8_t> &out, uint32_t offset = 0u, uint32_t length = 0u);
bool unpack(const std::vector<uint8_t> &in, std::vector<uint8_t> &out);
} // namespace toa::battle_files
