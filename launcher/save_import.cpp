#include "save_import.h"

#include "json.h"
#include "saves.h"
#include "util.h"

#include "ps2x/iop/toasave.h"

#include <algorithm>
#include <chrono>
#include <optional>
#include <set>
#include <string_view>

#ifdef TOA_SAVE_IMPORT_JP
#define TOA_SAVE_IMPORT_RUN runJp
#define TOA_SAVE_IMPORT_AUTOSAVE autosaveFileJp
#else
#define TOA_SAVE_IMPORT_RUN runUsa
#define TOA_SAVE_IMPORT_AUTOSAVE autosaveFileUsa
#endif

namespace toa::saveimport
{
    bool runUsa(const fs::path &source, const fs::path &root, Result &result, std::string &error);
    bool runJp(const fs::path &source, const fs::path &root, Result &result, std::string &error);
    std::string autosaveFileUsa(const fs::path &folder);
    std::string autosaveFileJp(const fs::path &folder);

    namespace
    {
        namespace ts = ps2x::toasave;
        using Bytes = std::vector<uint8_t>;

        // "BASLUS-21386" | "BISLPS-25586": what every save folder of this release starts with
        constexpr std::string_view kPrefix = ts::kSystemDir.substr(0, ts::kSystemDir.find('_'));
        constexpr std::string_view kReleases[] = {"BASLUS-21386", "BISLPS-25586"};

        // The game's saves are about 70 KB in 3 files; a source past these sizes is not one of them.
        constexpr uint32_t kMaxSaveFiles = 64u;
        constexpr uint64_t kMaxSaveBytes = 1u << 20;
        constexpr uint64_t kMaxSourceBytes = 128u << 20;
        constexpr uint32_t kMaxFolderEntries = 4096u;
        constexpr size_t kMaxSaves = 1200u;
        constexpr uint64_t kMaxMarker = 1u << 20; // what the game's own import reads of it

        struct File
        {
            std::string name;
            std::array<uint8_t, 8> created{}, modified{};
            Bytes data;
        };

        struct Save
        {
            std::string name;
            std::string problem; // why it cannot be imported; empty when it reads
            std::array<uint8_t, 8> created{}, modified{};
            std::vector<File> files;
            std::string cardHash; // a card's save: its key in import.marker (SaveStore::importIfNeeded)
        };

        struct Source
        {
            std::vector<Save> saves; // this game's, both releases
            uint64_t others = 0;
            uint64_t bytes = 0;
            bool cardInFolder = false;
        };

        bool startsWith(std::string_view text, std::string_view start) { return text.substr(0, start.size()) == start; }

        bool gameSave(std::string_view name)
        {
            return std::any_of(std::begin(kReleases), std::end(kReleases), [&](std::string_view r) { return startsWith(name, r); });
        }

        std::string printable(std::string text)
        {
            for (char &c : text)
                if (c < 0x20 || c > 0x7E)
                    c = '?';
            return text;
        }

        // Upper case only: two names never meet in one file on a file system that ignores case.
        bool validSaveName(std::string_view name)
        {
            return name.size() <= 31u && startsWith(name, kPrefix) &&
                   std::all_of(name.begin(), name.end(), [](char c) { return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-'; });
        }

        bool validEntryName(std::string_view name)
        {
            return !name.empty() && name.size() <= 31u && name != "." && name != ".." &&
                   std::all_of(name.begin(), name.end(), [](char c) { return c >= 0x20 && c <= 0x7E && c != '/' && c != '\\'; });
        }

        // Adds a save to the source: the name decides whether it is read at all. Null: another game's, or too many.
        Save *addSave(Source &source, const std::string &name)
        {
            if (!gameSave(name))
            {
                // "BADATA-SYSTEM" and the like: the console's own settings, not a game
                if (name.find("-SYSTEM") == std::string::npos)
                    source.others += name.size() > 6u && name[0] == 'B' && name[6] == '-'; // B?????-: a PS2 save, not just any folder
                return nullptr;
            }
            if (source.saves.size() >= kMaxSaves)
                return nullptr;
            Save save;
            save.name = printable(name.substr(0, 32));
            if (!startsWith(name, kPrefix))
                save.problem = startsWith(name, kReleases[0]) ? "it is a save of the USA release. Choose that disc first, then import again."
                                                               : "it is a save of the Japanese release. Choose that disc first, then import again.";
            else if (!validSaveName(name))
                save.problem = "its folder was renamed. Give the folder its original name, then import again.";
            else if (std::any_of(source.saves.begin(), source.saves.end(), [&](const Save &s) { return s.name == name; }))
                save.problem = "it is there twice. The first one was used.";
            source.saves.push_back(std::move(save));
            return source.saves.back().problem.empty() ? &source.saves.back() : nullptr;
        }

        // Room for one more file of `bytes`: the caps of one save and of the whole source.
        bool takeFile(Source &source, Save &save, const std::string &name, uint64_t bytes, uint64_t &saveBytes)
        {
            if (!validEntryName(name) || std::any_of(save.files.begin(), save.files.end(), [&](const File &f) { return f.name == name; }))
                save.problem = "it is damaged. Copy it from PCSX2 again.";
            else if (save.files.size() >= kMaxSaveFiles || bytes > kMaxSaveBytes || (saveBytes += bytes) > kMaxSaveBytes ||
                     (source.bytes += bytes) > kMaxSourceBytes)
                save.problem = "it is too large to be a save of this game.";
            return save.problem.empty();
        }

        void times(const uint8_t *entry, std::array<uint8_t, 8> &created, std::array<uint8_t, 8> &modified)
        {
            std::copy_n(entry + 0x08, 8, created.begin());
            std::copy_n(entry + 0x18, 8, modified.begin());
        }

        const File *mainFile(const Save &save)
        {
            for (const File &f : save.files)
                if (f.name == save.name)
                    return &f;
            return nullptr;
        }

        // The last check of a save that read: the game opens the file that has the folder's name.
        void finish(Save &save)
        {
            if (const File *main = mainFile(save); save.problem.empty() && (!main || main->data.empty()))
                save.problem = "a part of it is missing. Copy it from PCSX2 again.";
            if (!save.problem.empty())
                save.files.clear();
        }

        // ---- .ps2 ---------------------------------------------------------------------------------------------------

        struct Geometry
        {
            uint32_t rawPage;
            uint32_t pages;
        };

        // 8, 16, 32 or 64 MB, with the 16 ECC bytes of each page or without them.
        std::optional<Geometry> geometryOf(uint64_t size)
        {
            for (const uint32_t raw : {ts::kRawPage, ts::kPage})
                for (uint32_t scale = 1; scale <= 8; scale *= 2)
                    if (size == uint64_t{raw} * ts::kPages * scale)
                        return Geometry{raw, ts::kPages * scale};
            return std::nullopt;
        }

        void readCardSave(const ts::CardView &card, const uint8_t *self, Source &source, Save &save)
        {
            // the lengths first: decodeDir reads every file, so their sum is held to the caps before it runs
            const uint32_t count = ts::rd32(self + 4);
            std::vector<std::array<uint8_t, ts::kEntry>> raw;
            if (count < 2u || count > kMaxSaveFiles * 4u || !card.entries(ts::rd32(self + 0x10), count, raw))
            {
                save.problem = "it is damaged. Copy it from PCSX2 again.";
                return;
            }
            uint64_t saveBytes = 0;
            const auto live = [](const uint8_t *e) { return (ts::rd16(e) & (ts::kExists | ts::kDirectory)) == ts::kExists; };
            for (uint32_t i = 2; i < count; ++i)
            {
                if (!live(raw[i].data()))
                    continue; // deleted, or an erased page (toasave.h decodeDir)
                const std::string name = ts::entryName(raw[i].data());
                if (!takeFile(source, save, name, ts::rd32(raw[i].data() + 4), saveBytes))
                    return;
                File file;
                file.name = name;
                times(raw[i].data(), file.created, file.modified);
                save.files.push_back(std::move(file));
            }
            ts::Dir dir;
            ts::Layout where;
            if (!ts::decodeDir(card, self, dir, where))
            {
                save.problem = "it is damaged. Copy it from PCSX2 again.";
                return;
            }
            size_t at = 0;
            for (ts::Entry &e : dir.entries)
                if (e.flags & ts::kEntryData && at < save.files.size())
                    save.files[at++].data = e.data;
            times(self, save.created, save.modified);
            const Bytes payload = ts::encodePayload(dir);
            Sha256 hash;
            hash.update(payload.data(), payload.size());
            save.cardHash = hash.hex();
        }

        bool readCard(const Bytes &image, const Geometry &geometry, Source &source, std::string &error)
        {
            ts::CardView card(image.data(), image.size(), geometry.rawPage, geometry.pages);
            std::vector<std::array<uint8_t, ts::kEntry>> root;
            if (!card.parse())
            {
                error = "It is not a formatted PS2 memory card.";
                return false;
            }
            const uint8_t *dot = card.half(card.root(), 0u);
            const uint32_t count = dot ? ts::rd32(dot + 4) : 0u;
            if (!dot || (ts::rd16(dot) & (ts::kExists | ts::kDirectory)) != (ts::kExists | ts::kDirectory) || count < 2u ||
                !card.entries(card.root(), count, root))
            {
                error = "The memory card's list of saves is damaged.";
                return false;
            }
            for (uint32_t i = 2; i < count; ++i)
            {
                const uint8_t *e = root[i].data();
                const uint16_t mode = ts::rd16(e);
                if ((mode & (ts::kExists | ts::kDirectory)) != (ts::kExists | ts::kDirectory) || mode == 0xFFFFu)
                    continue;
                if (Save *save = addSave(source, ts::entryName(e)))
                {
                    readCardSave(card, e, source, *save);
                    finish(*save);
                }
            }
            return true;
        }

        // ---- .psu ---------------------------------------------------------------------------------------------------
        // The save's folder entry, "." and "..", then each file: its entry and its data, filled up to 1024 bytes. The entries are the
        // card's own 512 bytes.

        bool psu(const Bytes &bytes)
        {
            if (bytes.size() < 3u * ts::kEntry)
                return false;
            for (uint32_t i = 0; i < 3u; ++i)
                if ((ts::rd16(bytes.data() + i * ts::kEntry) & (ts::kExists | ts::kDirectory)) != (ts::kExists | ts::kDirectory))
                    return false;
            return ts::entryName(bytes.data() + ts::kEntry) == "." && ts::entryName(bytes.data() + 2u * ts::kEntry) == "..";
        }

        void readPsu(const Bytes &bytes, Source &source)
        {
            Save *save = addSave(source, ts::entryName(bytes.data()));
            if (!save)
                return;
            times(bytes.data(), save->created, save->modified);
            const uint32_t count = ts::rd32(bytes.data() + 4);
            uint64_t saveBytes = 0;
            size_t at = 3u * ts::kEntry;
            if (count < 2u || count > kMaxSaveFiles + 2u)
                save->problem = "it is damaged. Copy it from PCSX2 again.";
            for (uint32_t i = 2; save->problem.empty() && i < count; ++i)
            {
                if (bytes.size() - at < ts::kEntry)
                {
                    save->problem = "the file is not complete. Copy it from PCSX2 again.";
                    break;
                }
                const uint8_t *e = bytes.data() + at;
                at += ts::kEntry;
                const uint32_t length = ts::rd32(e + 4);
                if ((ts::rd16(e) & (ts::kExists | ts::kDirectory)) != ts::kExists)
                {
                    save->problem = "it is damaged. Copy it from PCSX2 again.";
                    break;
                }
                File file;
                file.name = ts::entryName(e);
                if (!takeFile(source, *save, file.name, length, saveBytes))
                    break;
                if (bytes.size() - at < length)
                {
                    save->problem = "the file is not complete. Copy it from PCSX2 again.";
                    break;
                }
                times(e, file.created, file.modified);
                file.data.assign(bytes.begin() + static_cast<std::ptrdiff_t>(at), bytes.begin() + static_cast<std::ptrdiff_t>(at + length));
                // some tools leave the filling of the last file out
                at += (std::min<size_t>)((size_t{length} + ts::kCluster - 1u) / ts::kCluster * ts::kCluster, bytes.size() - at);
                save->files.push_back(std::move(file));
            }
            finish(*save);
        }

        // ---- folders ------------------------------------------------------------------------------------------------

        // The card's clock: Japan time, as the PS2 keeps it.
        std::array<uint8_t, 8> cardTime(int64_t ms)
        {
            using namespace std::chrono;
            const auto t = sys_seconds(seconds(ms / 1000)) + hours(9);
            const auto day = floor<days>(t);
            const year_month_day date(day);
            const hh_mm_ss clock(t - day);
            const int year = int(date.year());
            if (year < 2000 || year > 2099)
                return {0, 0, 0, 0, 1, 1, 0xD0, 0x07}; // 2000-01-01
            return {0, uint8_t(clock.seconds().count()), uint8_t(clock.minutes().count()), uint8_t(clock.hours().count()),
                    uint8_t(unsigned(date.day())), uint8_t(unsigned(date.month())), uint8_t(year & 255), uint8_t(year >> 8)};
        }

        // symlink_status: a link or a junction is neither a folder nor a file here, so it is never followed.
        bool realFolder(const fs::path &path)
        {
            std::error_code ec;
            return fs::symlink_status(path, ec).type() == fs::file_type::directory;
        }
        bool realFile(const fs::path &path)
        {
            std::error_code ec;
            return fs::symlink_status(path, ec).type() == fs::file_type::regular;
        }

        std::vector<fs::path> list(const fs::path &folder, std::error_code &ec)
        {
            std::vector<fs::path> out;
            for (fs::directory_iterator it(folder, ec), end; !ec && it != end && out.size() < kMaxFolderEntries; it.increment(ec))
                out.push_back(it->path());
            std::sort(out.begin(), out.end());
            return out;
        }

        void readSaveFolder(const fs::path &folder, Source &source, Save &save)
        {
            std::error_code ec;
            uint64_t saveBytes = 0;
            for (const fs::path &path : list(folder, ec))
            {
                const std::string name = utf8(path.filename());
                // PCSX2's own notes about the folder card, and what file managers leave behind
                if (startsWith(name, "_pcsx2_") || startsWith(name, ".") || name == "desktop.ini" || name == "Thumbs.db" || realFolder(path))
                    continue;
                if (!realFile(path))
                {
                    save.problem = "it holds a link instead of a file. Copy the real files into the folder.";
                    return;
                }
                File file;
                file.name = name;
                std::string why;
                if (!takeFile(source, save, name, fileInfo(path).size, saveBytes))
                    return;
                if (!ts::readFile(path, file.data, kMaxSaveBytes, why))
                {
                    save.problem = "a file in it cannot be read (" + why + ").";
                    return;
                }
                file.created = file.modified = cardTime(fileInfo(path).modifiedMs);
                save.modified = (std::max)(save.modified, file.modified, [](const auto &a, const auto &b)
                { return std::lexicographical_compare(a.rbegin(), a.rend(), b.rbegin(), b.rend()); });
                save.files.push_back(std::move(file));
            }
            if (ec)
                save.problem = "its folder cannot be read (" + ec.message() + ").";
            save.created = save.modified;
            // as the game writes them: the game file, the icon, icon.sys
            const auto rank = [&](const File &f) { return f.name == save.name ? 0 : f.name == "icon.sys" ? 2 : 1; };
            std::stable_sort(save.files.begin(), save.files.end(), [&](const File &a, const File &b) { return rank(a) < rank(b); });
        }

        bool readFolder(const fs::path &folder, Source &source, std::string &error)
        {
            const auto one = [&](const fs::path &path, const std::string &name)
            {
                if (Save *save = addSave(source, name))
                {
                    readSaveFolder(path, source, *save);
                    finish(*save);
                }
            };
            fs::path self = folder.lexically_normal();
            if (!self.has_filename())
                self = self.parent_path();
            if (const std::string name = utf8(self.filename()); gameSave(name))
            {
                one(folder, name);
                return true;
            }
            std::error_code ec;
            for (const fs::path &path : list(folder, ec))
            {
                const std::string name = utf8(path.filename());
                if (realFolder(path))
                    one(path, name);
                else if (name.size() > 4u && startsWith(std::string_view(name).substr(name.size() - 4u), ".ps2"))
                    source.cardInFolder = true;
            }
            if (ec)
            {
                error = "The folder cannot be read (" + ec.message() + ").";
                return false;
            }
            return true;
        }

        // ---- into savedata ------------------------------------------------------------------------------------------

        std::array<uint8_t, ts::kEntry> entry(uint16_t mode, uint32_t length, const std::array<uint8_t, 8> &created,
                                              const std::array<uint8_t, 8> &modified, std::string_view name)
        {
            std::array<uint8_t, ts::kEntry> e{};
            ts::wr16(e.data(), mode);
            ts::wr32(e.data() + 4, length);
            std::copy(created.begin(), created.end(), e.begin() + 0x08);
            std::copy(modified.begin(), modified.end(), e.begin() + 0x18);
            std::copy(name.begin(), name.end(), e.begin() + 0x40);
            return e;
        }

        // The save as a card directory under `name`, every entry made here: only names, times and data come from the source.
        ts::Dir makeDir(const Save &save, const std::string &name)
        {
            constexpr uint16_t kFolderMode = 0x8427u, kFileMode = 0x8497u; // as the game's own saves have them
            ts::Dir dir;
            dir.self = entry(kFolderMode, static_cast<uint32_t>(save.files.size() + 2u), save.created, save.modified, name);
            for (const char *dot : {".", ".."})
            {
                ts::Entry e;
                e.raw = entry(kFolderMode, 0u, save.created, save.modified, dot);
                dir.entries.push_back(std::move(e));
            }
            for (const File &file : save.files)
            {
                ts::Entry e;
                e.raw = entry(kFileMode, static_cast<uint32_t>(file.data.size()), file.created, file.modified, file.name == save.name ? name : file.name);
                e.flags = ts::kEntryData;
                e.data = file.data;
                dir.entries.push_back(std::move(e));
            }
            return dir;
        }

        // The same save: the game file is the same bytes (its folder may have another number, its icon files do not matter).
        bool sameSave(const Save &save, const ts::Dir &dir)
        {
            const std::string name = ts::entryName(dir.self.data());
            const File *main = mainFile(save);
            const bool slots = ts::slotOf(name) != ts::kNoSlot && ts::slotOf(save.name) != ts::kNoSlot;
            if (!main || !(slots || name == save.name))
                return false;
            return std::any_of(dir.entries.begin(), dir.entries.end(), [&](const ts::Entry &e)
            { return (e.flags & ts::kEntryData) && ts::entryName(e.raw.data()) == name && e.data == main->data; });
        }

        struct Write
        {
            std::string file;
            ts::Dir dir;
            Bytes bytes;
            size_t item;
        };

        // Removes what an import wrote when it does not get to its end (an error or an exception).
        struct Rollback
        {
            std::vector<fs::path> files;
            ~Rollback()
            {
                std::error_code ec;
                for (const fs::path &file : files)
                    fs::remove(file, ec);
            }
        };

        std::string placeOf(const ts::Dir &dir)
        {
            const std::string text = ts::saveInfoJson(dir, 0);
            const auto parsed = text.empty() ? std::nullopt : json::parse(text);
            return parsed ? (*parsed)["place"].string() : std::string();
        }

        bool isAutosave(const std::string &name)
        {
            return ts::kAutosaveSlot != ts::kNoSlot && ts::slotOf(name) == ts::kAutosaveSlot;
        }

        std::string parkedNote(const std::string &directory, const std::string &card, const std::array<uint8_t, 8> &modified, int64_t now)
        {
            char written[48];
            std::snprintf(written, sizeof(written), "%04u-%02u-%02u %02u:%02u:%02u", unsigned(modified[6] | modified[7] << 8), unsigned(modified[5]),
                          unsigned(modified[4]), unsigned(modified[3]), unsigned(modified[2]), unsigned(modified[1]));
            return json::dump(json::Value::object().set("kind", "parked").set("directory", directory).set("source", "card").set("card", card)
                                  .set("card_entry_modified", written).set("parked_at", ts::isoTime(now)).set("parked_at_unix", static_cast<long long>(now))) + "\n";
        }

        bool store(Source &source, const std::string &sourceName, const fs::path &root, Result &result, std::string &error)
        {
            const fs::path folder = root / L"savedata" / pathFromUtf8(ts::kGameCode);
            const int64_t now = static_cast<int64_t>(std::time(nullptr));
            const std::vector<ts::LoadedSlot> have = ts::loadSlots(folder, false);
            std::vector<ts::Dir> aside; // the system data already kept aside
            std::error_code ec;
            for (const fs::path &path : list(folder, ec))
            {
                Bytes bytes;
                ts::Dir dir;
                ts::FileInfo info;
                std::string why;
                if (saves::isParkedSystemName(utf8(path.filename())) && ts::readFile(path, bytes, ts::kMaxFile, why) && ts::decodeFile(bytes, dir, info, why))
                    aside.push_back(std::move(dir));
            }

            std::set<std::string> claimed;
            const auto exists = [&](const std::string &name)
            {
                std::error_code e;
                return fs::exists(fs::symlink_status(folder / pathFromUtf8(name), e)) || (e && e != std::errc::no_such_file_or_directory);
            };
            // a slot the player deleted may still have its .bak or picture: a new save under that number would mix with them
            const auto taken = [&](const std::string &file)
            {
                const std::string stem = file.substr(0, file.size() - ts::kExtension.size());
                return claimed.count(file) != 0 || exists(file) || exists(file + ".bak") || exists(stem + ".png") || exists(stem + ".json");
            };

            // the saves whose own number is free first, so a moved one never takes the number of another save of the source
            std::stable_sort(source.saves.begin(), source.saves.end(), [](const Save &a, const Save &b) { return a.name < b.name; });
            std::vector<size_t> order;
            for (int pass = 0; pass < 2; ++pass)
                for (size_t i = 0; i < source.saves.size(); ++i)
                    if ((source.saves[i].problem.empty() && (taken(ts::fileNameFor(source.saves[i].name)) || isAutosave(source.saves[i].name))) == (pass == 1))
                        order.push_back(i);

            uint32_t next = 0u; // after every save the folder has, so a new one never takes an old one's place on the card
            for (const ts::LoadedSlot &s : have)
                if (s.good && s.info.order < UINT32_MAX - kMaxSaves)
                    next = (std::max)(next, s.info.order + 1u);

            std::vector<Write> writes;
            std::vector<std::string> marked; // lines for import.marker
            result.items.resize(source.saves.size());
            for (const size_t i : order)
            {
                const Save &save = source.saves[i];
                Item &item = result.items[i];
                item.name = save.name;
                item.status = "skipped";
                item.reason = save.problem;
                const uint32_t slot = startsWith(save.name, kPrefix) ? ts::slotOf(save.name) : ts::kNoSlot;
                if (slot != ts::kNoSlot)
                    item.from = static_cast<int>(slot);
                if (!save.problem.empty())
                    continue;
                ts::Dir dir = makeDir(save, save.name);
                item.place = placeOf(dir);
                std::string file = ts::fileNameFor(save.name);

                const auto mark = [&](const std::string &target, const char *kind)
                {
                    if (!save.cardHash.empty())
                        marked.push_back("dir " + save.cardHash + " " + target + kind + "\n");
                };
                const ts::Dir *same = nullptr;
                for (const ts::LoadedSlot &s : have)
                    if (s.good && sameSave(save, s.dir))
                        same = &s.dir;
                for (const Write &w : writes)
                    if (sameSave(save, w.dir))
                        same = &w.dir;
                for (const ts::Dir &d : aside)
                    if (sameSave(save, d))
                        same = &d;
                if (same)
                {
                    const std::string name = ts::entryName(same->self.data());
                    item.status = "same";
                    if (const uint32_t at = ts::slotOf(name); at != ts::kNoSlot)
                        item.to = static_cast<int>(at);
                    mark(ts::fileNameFor(name), " same");
                    continue;
                }

                bool parked = false;
                const bool own = slot != ts::kNoSlot && !taken(file); // its own number is free
                if (slot != ts::kNoSlot ? !own || isAutosave(save.name) : exists(file))
                {
                    if (slot != ts::kNoSlot)
                    {
                        const std::string free = ts::freeSlotName(taken);
                        if (free.empty())
                        {
                            item.reason = "all 50 save numbers are taken. Move saves you no longer need out of the savedata folder, then import again.";
                            continue;
                        }
                        item.autosave = own && free != save.name;
                        dir = makeDir(save, free);
                        file = ts::fileNameFor(free);
                    }
                    else if (save.name == ts::kSystemDir)
                    {
                        const std::string base = "system-card-" + ts::fileStamp(now);
                        file = base + std::string(ts::kParkedExt);
                        for (int n = 2; n < 100 && exists(file); ++n)
                            file = base + "-" + std::to_string(n) + std::string(ts::kParkedExt);
                        parked = true;
                    }
                    else
                    {
                        item.reason = "you already have a different one, and yours was kept.";
                        continue;
                    }
                }
                Write write;
                write.file = file;
                write.bytes = ts::encodeFile(dir, ts::Layout{}, next++, now);
                write.item = i;
                // the file must read back as the save it was made from
                ts::FileInfo info;
                std::string why;
                if (!ts::decodeFile(write.bytes, write.dir, info, why) || !(write.dir == dir))
                {
                    item.reason = "it cannot be stored" + (why.empty() ? std::string() : " (" + why + ")") + ".";
                    continue;
                }
                claimed.insert(file);
                item.status = parked ? "aside" : "imported";
                if (const uint32_t at = ts::slotOf(ts::entryName(dir.self.data())); at != ts::kNoSlot)
                    item.to = static_cast<int>(at);
                writes.push_back(std::move(write));
            }

            // The game sees savedata as one 8 MB card: a save that does not fit on it is not written.
            {
                std::vector<const ts::Dir *> dirs;
                std::vector<const ts::Layout *> where;
                for (const ts::LoadedSlot *s : ts::cardOrder(have))
                {
                    dirs.push_back(&s->dir);
                    where.push_back(&s->info.layout);
                }
                const size_t first = dirs.size();
                std::vector<size_t> index;
                for (size_t i = 0; i < writes.size(); ++i)
                    if (result.items[writes[i].item].status == "imported")
                    {
                        index.push_back(i);
                        dirs.push_back(&writes[i].dir);
                        where.push_back(nullptr);
                    }
                const ts::Built card = ts::buildCard(dirs, &where);
                std::set<size_t> full;
                for (size_t k = 0; k < index.size(); ++k)
                    if (!card.placed[first + k])
                        full.insert(index[k]);
                std::vector<Write> fits;
                for (size_t i = 0; i < writes.size(); ++i)
                {
                    if (!full.count(i))
                    {
                        fits.push_back(std::move(writes[i]));
                        continue;
                    }
                    Item &item = result.items[writes[i].item];
                    item.status = "skipped";
                    item.reason = "the card is full. The game has room for 8 MB of saves. Move saves you no longer need out of the savedata folder, then import again.";
                    item.to = -1;
                }
                writes = std::move(fits);
            }
            for (const Write &w : writes)
                if (const std::string &hash = source.saves[w.item].cardHash; !hash.empty())
                    marked.push_back("dir " + hash + " " + w.file + (result.items[w.item].status == "aside" ? " parked\n" : "\n"));
            if (writes.empty())
                return true;

            ec.clear();
            if (const bool any = !list(folder, ec).empty(); any || (ec && ec != std::errc::no_such_file_or_directory))
            {
                std::string why;
                const auto set = saves::backup(root, "_before-import", why);
                if (!set)
                {
                    error = "Nothing was imported: your saves could not be backed up first (" + why + ").";
                    return false;
                }
                result.backup = set->name;
            }
            fs::create_directories(folder, ec);
            if (ec)
            {
                error = "Nothing was imported: " + utf8(folder) + " could not be made (" + ec.message() + ").";
                return false;
            }
            Rollback rollback;
            for (const Write &w : writes)
            {
                const fs::path target = folder / pathFromUtf8(w.file);
                std::string why = "a file of that name has appeared";
                if (exists(w.file) || !ts::writeAtomic(target, w.bytes, why))
                {
                    error = "Nothing was imported: " + w.file + " could not be written (" + why + ").";
                    return false;
                }
                rollback.files.push_back(target);
                if (result.items[w.item].status == "aside")
                {
                    const std::string note = parkedNote(source.saves[w.item].name, sourceName, source.saves[w.item].modified, now);
                    const fs::path path = folder / pathFromUtf8(w.file.substr(0, w.file.size() - ts::kParkedExt.size()) + ".json");
                    if (ts::writeAtomic(path, Bytes(note.begin(), note.end()), why)) // only a label on the page
                        rollback.files.push_back(path);
                }
                else if (const std::string info = ts::jsonFileFor(w.file); !info.empty())
                {
                    rollback.files.push_back(folder / pathFromUtf8(info));
                    ts::writeInfo(folder, w.file, w.dir, now);
                }
            }
            rollback.files.clear(); // all in: what follows cannot undo it

            // The game merges memcards\Mcd001.ps2 by itself when it starts (SaveStore::importIfNeeded): these saves of it are in already.
            if (!marked.empty())
            {
                const fs::path marker = folder / pathFromUtf8(ts::kImportMarker);
                Bytes text;
                std::string why;
                if (!exists(std::string(ts::kImportMarker)) || ts::readFile(marker, text, kMaxMarker, why))
                {
                    if (!text.empty() && text.back() != '\n')
                        text.push_back('\n');
                    const std::string old(text.begin(), text.end());
                    for (const std::string &line : marked)
                        if (old.find(line.substr(0, 4u + 64u)) == std::string::npos)
                            text.insert(text.end(), line.begin(), line.end());
                    if (text.size() < kMaxMarker)
                        ts::writeAtomic(marker, text, why);
                }
            }
            return true;
        }
    }

    bool TOA_SAVE_IMPORT_RUN(const fs::path &path, const fs::path &root, Result &result, std::string &error)
    {
        result = Result{};
        Source source;
        const FileInfo info = fileInfo(path);
        std::error_code ec;
        if (info.directory)
        {
            if (!readFolder(path, source, error))
                return false;
        }
        else if (!fs::is_regular_file(path, ec))
        {
            error = utf8(path) + " cannot be read.";
            return false;
        }
        else
        {
            const auto geometry = geometryOf(info.size);
            Bytes bytes;
            std::string why;
            if (!geometry && info.size > kMaxSaveBytes * 2u)
            {
                error = "It is not a PS2 memory card (.ps2 of 8, 16, 32 or 64 MB) or a .psu save.";
                return false;
            }
            if (!ts::readFile(path, bytes, geometry ? info.size : kMaxSaveBytes * 2u, why))
            {
                error = utf8(path) + " cannot be read (" + why + ").";
                return false;
            }
            if (geometry && bytes.size() == info.size)
            {
                if (!readCard(bytes, *geometry, source, error))
                    return false;
            }
            else if (psu(bytes))
                readPsu(bytes, source);
            else
            {
                error = "It is not a PS2 memory card (.ps2 of 8, 16, 32 or 64 MB) or a .psu save.";
                return false;
            }
        }
        result.others = source.others;
        result.cardInFolder = source.cardInFolder && source.saves.empty();
        return source.saves.empty() || store(source, utf8(path.filename()), root, result, error);
    }

    std::string TOA_SAVE_IMPORT_AUTOSAVE(const fs::path &folder)
    {
        return ts::autosave::autosaveOwns(folder) ? utf8(ts::autosave::slotPath(folder).filename()) : std::string();
    }

#ifndef TOA_SAVE_IMPORT_JP
    bool run(const fs::path &source, const fs::path &root, const Release &release, Result &result, std::string &error)
    {
        return (&release == &jpRelease() ? runJp : runUsa)(source, root, result, error);
    }

    std::string autosaveFile(const fs::path &folder, const Release &release)
    {
        return (&release == &jpRelease() ? autosaveFileJp : autosaveFileUsa)(folder);
    }
#endif
}
