#include "release.h"

#include "util.h"

// The Japanese values come from the same table toa_jp is built with: a name or digest without an entry there stops
// this file's build. (region.h, force-included, gave disc.h the USA values above.)
#include "region/region_jp.h"

namespace toa
{
    namespace
    {
        const DiscFile kJpRetailFiles[11] = {
            {TOA_S("SYSTEM.CNF"), TOA_S("d982570ec80f4639d722844a9ab78a25d61fe2c2")},
            {TOA_S("IOPRP300.IMG"), TOA_S("13e6a7b48c3af96840c6a7f6a2bd807c504a60a3")},
            {TOA_S("IRXARC.BIN"), TOA_S("30911d45c2b971a1e9e62b2243b9212337f66626")},
            {TOA_S("CEI.IRX"), TOA_S("d8b4bf2c50ad562c7f2484457516e912fca77faa")},
            {TOA_S("PFM.IRX"), TOA_S("87371b3924bfca183ea682d60e144e0a2a5d0715")},
            {TOA_S("SDM.IRX"), TOA_S("8590d26f8038f5c161c85a6aedcff5d5fd98e238")},
            {TOA_S("OV_PDVD_BTL_US.OVL"), TOA_S("187902b1495ad7f4b61d68738c748b0bdd02430c")},
            {TOA_S("OV_PDVD_FIELD_US.OVL"), TOA_S("2d019c6db8afe9436ac38d283f20657ddc98eca3")},
            {TOA_S("OV_PDVD_SFD_US.OVL"), TOA_S("28acbd182fb42f87dfe5d9a79345a79b60bb0701")},
            {TOA_S("OV_PDVD_SKIT_US.OVL"), TOA_S("dd4d5760f7f556a18478030770e5392b47513e82")},
            {TOA_S("SLUS_213.86"), TOA_S("14433ab91a8d93a83a34cefba41b93d843912bb2"), nullptr},
        };
        const Release kUsa{"usa", "USA", kSerial, kBootElf, "disc", "memcards", "toa", kRetailFiles, std::size(kRetailFiles)};
        const Release kJp{"jp", "Japan", TOA_S("SLUS-21386"), TOA_S("SLUS_213.86"), TOA_S("disc"), TOA_S("memcards"), "toa_jp",
                          kJpRetailFiles, std::size(kJpRetailFiles)};
    }

    const Release &usaRelease() { return kUsa; }
    const Release &jpRelease() { return kJp; }

    const Release *releaseForSerial(const std::string &serial)
    {
        if (serial == kUsa.serial)
            return &kUsa;
        if (serial == kJp.serial)
            return &kJp;
        return nullptr;
    }

    std::string supportedReleases()
    {
        return std::string("the USA release (") + kUsa.serial + ") or the Japanese release (" + kJp.serial + ")";
    }

    fs::path findReleaseDiscFolder(const Release &release, const fs::path &exeDir)
    {
        fs::path dir = exeDir;
        for (int level = 0; level < 4 && !dir.empty(); ++level)
        {
            if (fileInfo(dir / release.discFolder / release.bootElf).exists)
                return dir / release.discFolder;
            const fs::path parent = dir.parent_path();
            if (parent == dir)
                break;
            dir = parent;
        }
        return {};
    }
}
