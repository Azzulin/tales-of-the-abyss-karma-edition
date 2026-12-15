// cheats-jp (Japanese program only, src/CMakeLists.txt): the CRC guard of the player's .pnach files. A PCSX2 cheat
// file is made for one disc, named by the CRC of its boot executable (the XOR of its 32-bit words): the USA disc is
// 14FE77F7, the Japanese disc AA5EC3A3. A USA file writes USA addresses, which are other data on the Japanese disc,
// so toa_jp uses a file only when it names AA5EC3A3: in its file name (AA5EC3A3*.pnach, as PCSX2 names them), in a
// "gametitle=... [AA5EC3A3]" line or in a "crc=AA5EC3A3" line. A file that names another CRC, or none, is refused with
// a log line that says why and what is accepted.
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
constexpr const char *kCrc = "AA5EC3A3";
constexpr const char *kAccepted = "toa_jp uses only .pnach files made for the Japanese disc: named AA5EC3A3*.pnach, or with a "
                                  "\"gametitle=... [AA5EC3A3]\" or \"crc=AA5EC3A3\" line";
constexpr size_t kMaxBytes = 256u * 1024u; // the own-file limit of cheats_list.h

bool hex8(const std::string &s, size_t at)
{
    if (at + 8u > s.size())
        return false;
    for (size_t i = 0; i < 8u; ++i)
        if (!std::isxdigit(static_cast<unsigned char>(s[at + i])))
            return false;
    return true;
}

std::string upper(std::string s)
{
    for (char &c : s)
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

// The CRCs a file names: its file name's leading 8 hex digits (followed by '.', ' ', '_' or '-'), every [XXXXXXXX] on
// a gametitle= line and every crc= value.
std::set<std::string> namedCrcs(const std::filesystem::path &path, const std::string &text)
{
    std::set<std::string> out;
    const std::u8string name = path.filename().u8string(); // never throws on a name outside the code page
    const std::string base = upper(std::string(name.begin(), name.end()));
    if (hex8(base, 0) && base.size() > 8u && std::string(". _-").find(base[8]) != std::string::npos)
        out.insert(base.substr(0, 8));
    std::istringstream lines(text);
    std::string line;
    while (std::getline(lines, line))
    {
        size_t i = line.find_first_not_of(" \t");
        if (i == std::string::npos)
            continue;
        const std::string l = upper(line.substr(i));
        if (l.rfind("GAMETITLE=", 0) == 0)
        {
            for (size_t at = l.find('['); at != std::string::npos; at = l.find('[', at + 1u))
                if (hex8(l, at + 1u) && at + 9u < l.size() && l[at + 9u] == ']')
                    out.insert(l.substr(at + 1u, 8));
        }
        else if (l.rfind("CRC=", 0) == 0)
        {
            const size_t v = l.find_first_not_of(" \t", 4u);
            if (v != std::string::npos && hex8(l, v))
                out.insert(l.substr(v, 8));
        }
    }
    return out;
}
}

bool toaCheatsCrcOk(const std::filesystem::path &path, std::string &why)
{
    std::ifstream in(path, std::ios::binary);
    if (!in)
    {
        why = "cannot be read";
        return false;
    }
    std::string text(kMaxBytes + 1u, '\0');
    in.read(text.data(), static_cast<std::streamsize>(text.size()));
    text.resize(static_cast<size_t>(in.gcount()));
    if (text.size() > kMaxBytes)
    {
        why = "larger than 256 KB";
        return false;
    }
    const std::set<std::string> crcs = namedCrcs(path, text);
    if (crcs.empty())
    {
        why = std::string("names no disc CRC, so it may be a USA file (14FE77F7); ") + kAccepted;
        return false;
    }
    if (crcs.size() != 1u || *crcs.begin() != kCrc)
    {
        std::string other;
        for (const std::string &c : crcs)
            if (c != kCrc)
                other += (other.empty() ? "" : ", ") + c;
        why = "made for CRC " + other + (other == "14FE77F7" ? " (the USA disc)" : "") + ", this is the Japanese disc (AA5EC3A3); " +
              kAccepted;
        return false;
    }
    return true;
}

// PS2X_PNACH (tests): the runtime reads the variable itself, so it is set to the files the guard accepted.
void toaCheatsEnvSet(const std::vector<std::string> &files)
{
    std::string list;
    for (const std::string &f : files)
        list += (list.empty() ? "" : ";") + f;
#if defined(_WIN32)
    _putenv_s("PS2X_PNACH", list.c_str());
#else
    setenv("PS2X_PNACH", list.c_str(), 1);
#endif
}

// F4 / live reload of the PS2X_PNACH files: the guard runs again, a file edited to another CRC drops out.
std::vector<std::string> toaCheatsReload(const std::vector<std::string> &files)
{
    std::vector<std::string> out;
    for (const std::string &f : files)
    {
        std::string why;
        if (toaCheatsCrcOk(std::filesystem::path(f), why))
            out.push_back(f);
        else
            std::fprintf(stderr, "[cheats] refused %s on reload: %s\n", f.c_str(), why.c_str());
    }
    return out;
}
