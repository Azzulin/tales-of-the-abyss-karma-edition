#include "port_overlay.h"
#include "../feature_switch.h"

#include "panel_raster.h"

#include "../../launcher/config.h"
#include "../render/live_knobs.h"
#include "../title_scene.h"
#include "../render/native_present.h"
#include "../render/render_device.h"
#include "runtime/gs/gs_backend.h"
#include "runtime/gs/gs_live_backend.h"
#include "runtime/gs/gs_pcsx2_backend.h"
#include "runtime/gs/gs_threaded_backend.h"
#include "runtime/ps2_hold.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace toa::overlay
{
    namespace
    {
        using Clock = std::chrono::steady_clock;
        using ps2x::hold::PanelInput;
        using ps2x::hold::PanelResult;
        namespace hb = ps2x::hold;

        constexpr auto kComboHold = std::chrono::milliseconds(1000); // SELECT + START held this long opens the panel
        constexpr auto kRepeatDelay = std::chrono::milliseconds(400);
        constexpr auto kRepeatEvery = std::chrono::milliseconds(80);
        constexpr auto kRepresentEvery = std::chrono::milliseconds(33); // while held: the last picture again, ~30 Hz
        constexpr auto kNoPresentGiveUp = std::chrono::milliseconds(1500);
        constexpr uint64_t kWhiteId = (uint64_t(1) << 63) | 0x50414E01u; // far above the host's ids, not the FPS line's
        constexpr uint64_t kPanelId = (uint64_t(1) << 63) | 0x50414E02u;
        constexpr uint32_t kDimColor = 0x73000000u; // black at 45 % (alpha in the top byte)

        enum Row : int
        {
            RowFrameRate,
            RowTexUpscale,
            RowSharp,
            RowFps,
            RowScale,
            RowWidescreen,
            RowRenderer,
            RowKarma, // everything Karma Edition adds (feature_switch.h)
            RowTitle, // its title screen (title_scene.h)
            RowCount
        };
        bool isToggle(int r) { return r == RowSharp || r == RowFps || r == RowKarma || r == RowTitle; }

        struct Choice
        {
            std::string label, value; // what the pill says, what toa.ini gets
        };

        struct State
        {
            Start start;
            bool native = false; // the native renderer presents the panel
            bool pcsx2 = false;  // PCSX2 GS presents it (pcsx2gs_set_panel; the library is checked at open)
            bool open = false;
            int selected = 0;
            // the ini's values as the panel shows them (loaded at open), and what the file had then
            config::Sections ini;
            std::vector<Choice> choices[RowCount];
            int value[RowCount] = {};
            int loaded[RowCount] = {};
            bool fps = false;
            int texApplied = -1; // the texture mode the renderer runs (index into choices[RowTexUpscale])
            std::string status;
            bool saveFailed = false;
            // input
            Clock::time_point comboSince{};
            bool comboLatched = false; // opened by the combo: not again until SELECT / START are let go
            uint32_t repeatBit = 0u;
            Clock::time_point repeatAt{};
            // drawing
            bool dirty = true;
            uint32_t drawnW = 0, drawnH = 0;
            uint64_t version = 0;
            std::shared_ptr<const std::vector<uint8_t>> white;
            Clock::time_point openedAt{}, representAt{};
            bool sawArea = false;
        };
        State g;

        const char *valueOr(const config::Sections &ini, const char *section, const char *key, const char *fallback)
        {
            const auto s = ini.find(section);
            if (s == ini.end())
                return fallback;
            const auto k = s->second.find(key);
            return k == s->second.end() ? fallback : k->second.c_str();
        }

        int indexOf(const std::vector<Choice> &choices, const std::string &value)
        {
            for (size_t i = 0; i < choices.size(); ++i)
                if (choices[i].value == value)
                    return static_cast<int>(i);
            return -1;
        }

        // The pill for value, added when the list does not have it (a hand-written 6, an environment-only renderer).
        int pick(std::vector<Choice> &choices, const std::string &value, const std::string &label)
        {
            int i = indexOf(choices, value);
            if (i < 0)
            {
                choices.push_back({label, value});
                i = static_cast<int>(choices.size()) - 1;
            }
            return i;
        }

        // Texture upscaling switches live between off, xBRZ and Hybrid. AI (esrgan) needs its start-time set-up (the
        // network's weights and disk cache, the item picture's guest ticks): a run that did not start with it, or one
        // that did, changes at the next start.
        bool texLive(int value)
        {
            const std::string &v = g.choices[RowTexUpscale][static_cast<size_t>(value)].value;
            return v != "esrgan" && g.start.texUpscale != "esrgan";
        }

        uint32_t rateOf(const std::string &value)
        {
            if (value == "auto")
                return g.start.autoFrameRate ? g.start.autoFrameRate : 60u;
            return value == "120" ? 120u : 60u;
        }

        void loadIni()
        {
            const config::Loaded loaded = config::load(g.start.ini);
            g.ini = loaded.values;
            if (!loaded.error.empty())
                std::fprintf(stderr, "[panel] toa.ini: %s\n", loaded.error.c_str());
            for (auto &c : g.choices)
                c.clear();

            const std::string autoLabel = g.start.autoFrameRate > 60u ? "Auto " + std::to_string(g.start.autoFrameRate) : "Auto";
            g.choices[RowFrameRate] = {{autoLabel, "auto"}, {"60", "60"}, {"120", "120"}};
            g.value[RowFrameRate] = pick(g.choices[RowFrameRate], valueOr(g.ini, "Display", "FrameRate", "auto"), "auto");

            g.choices[RowTexUpscale] = {{"Off", "off"}, {"xBRZ", "xbrz2"}, {"Hybrid", "hybrid2"}};
#if !defined(__APPLE__)
            g.choices[RowTexUpscale].push_back({"AI", "esrgan"}); // the launcher's rule: not on macOS
#endif
            const int texIni = indexOf(g.choices[RowTexUpscale], valueOr(g.ini, "Display", "NativeTexUpscale", "off"));
            g.value[RowTexUpscale] = texIni < 0 ? 0 : texIni;
            if (g.texApplied < 0)
            {
                const int running = indexOf(g.choices[RowTexUpscale], g.start.texUpscale.empty() ? "off" : g.start.texUpscale);
                g.texApplied = running < 0 ? 0 : running;
            }

            g.choices[RowSharp] = {{"Off", "0"}, {"On", "1"}};
            g.value[RowSharp] = std::strcmp(valueOr(g.ini, "Display", "NativePresentSharp", "1"), "0") == 0 ? 0 : 1;
            if (const int live = render::live::presentSharp.load(std::memory_order_relaxed); live >= 0)
                g.value[RowSharp] = live; // the panel's own switch this run

            g.choices[RowFps] = {{"Off", "0"}, {"On", "1"}};
            g.value[RowFps] = g.fps ? 1 : 0;

            g.choices[RowKarma] = {{"Off", "0"}, {"On", "1"}};
            g.value[RowKarma] = std::strcmp(valueOr(g.ini, "Game", "KarmaEdition", "1"), "0") == 0 ? 0 : 1;

            g.choices[RowTitle] = {{"Off", "0"}, {"On", "1"}};
            g.value[RowTitle] = title_scene::karma() ? 1 : 0; // this run's choice (toa.ini, the environment or a pick)

            g.choices[RowScale] = {{"Auto", "auto"}, {"1\xC3\x97", "1"}, {"2\xC3\x97", "2"}, {"3\xC3\x97", "3"}, {"4\xC3\x97", "4"}};
            const std::string scale = valueOr(g.ini, "Display", "Scale", "auto");
            g.value[RowScale] = pick(g.choices[RowScale], scale, scale + "\xC3\x97");

            const std::string ws = valueOr(g.ini, "Display", "Widescreen", "off");
#if defined(TOA_REGION_JP) && TOA_REGION_JP
            // Off and 16:9 only on this disc: another value runs as off (region_jp.h) and stays in toa.ini until a new pick.
            g.choices[RowWidescreen] = {{"Off", "off"}, {"16:9", "16:9"}};
            g.value[RowWidescreen] = ws == "16:9" ? 1 : 0;
#else
            g.choices[RowWidescreen] = {{"Off", "off"}, {"16:9", "16:9"}, {"21:9", "21:9"}, {"32:9", "32:9"}};
            g.value[RowWidescreen] = pick(g.choices[RowWidescreen], ws, ws);
#endif

#if defined(__APPLE__)
            g.choices[RowRenderer] = {{"Native Vulkan", "native-vk"}};
#else
            g.choices[RowRenderer] = {{"Native Vulkan", "native-vk"}, {"PCSX2 GS", "pcsx2"}};
#endif
            // The renderer this run uses, not toa.ini's key: the environment (PS2X_GS_RENDERER) or a fall-back can differ
            // from it. A new pick still goes to toa.ini for the next start.
            std::string active = g.start.renderer == "nativo" ? "builtin" : g.start.renderer;
            if (active == "pcsx2" && !GSPcsx2Backend::Active())
                active = "builtin"; // pcsx2gs.dll / libpcsx2gs.so did not load: the built-in GS runs
            const char *activeLabel = active == "builtin" ? "Software" : active == "native-dx12" ? "Native DX12" : active.c_str();
            g.value[RowRenderer] = pick(g.choices[RowRenderer], active, activeLabel);
            static bool told = false;
            if (!told)
            {
                std::fprintf(stderr, "[panel] renderer row: %s (this run: %s; toa.ini: %s)\n",
                             g.choices[RowRenderer][static_cast<size_t>(g.value[RowRenderer])].label.c_str(), active.c_str(),
                             valueOr(g.ini, "Display", "Renderer", "none"));
                told = true;
            }

            std::copy(std::begin(g.value), std::end(g.value), std::begin(g.loaded));
        }

        PanelModel model()
        {
            PanelModel m;
            m.rows.resize(RowCount);
            const auto fill = [&](int r, const char *label, const char *hint, bool toggle)
            {
                PanelRow &row = m.rows[static_cast<size_t>(r)];
                row.label = label;
                row.hint = hint;
                row.toggle = toggle;
                row.value = g.value[r];
                if (!toggle)
                    for (const Choice &c : g.choices[r])
                        row.options.push_back(c.label);
            };
            fill(RowFrameRate, "Frame rate", "In-between frames on a fast monitor", false);
            fill(RowTexUpscale, "Texture upscaling", "Sharper textures, applied on close", false);
            fill(RowSharp, "Sharp scaling", "", true);
            fill(RowFps, "Frame rate counter", "", true);
            fill(RowScale, "Internal resolution", "", false);
            fill(RowWidescreen, "Widescreen", "Wider view to the sides", false);
            fill(RowRenderer, "Renderer", "", false);
            fill(RowKarma, "Karma Edition", "All it adds; each part: launcher or toa.ini", true);
            fill(RowTitle, "Karma Edition title", "Luke and Asch by night; next time the title opens", true);
            // Frame rate: live above 60; across 60 <-> above 60 the start-time group changes, so it waits for the next start.
            const uint32_t picked = rateOf(g.choices[RowFrameRate][static_cast<size_t>(g.value[RowFrameRate])].value);
            m.rows[RowFrameRate].nextStart = g.pcsx2 ? picked != g.start.frameRate : (picked > 60u) != (g.start.frameRate > 60u);
            m.rows[RowTexUpscale].nextStart = g.value[RowTexUpscale] != g.texApplied && !texLive(g.value[RowTexUpscale]);
            m.rows[RowScale].nextStart = true;
            m.rows[RowWidescreen].nextStart = true;
            m.rows[RowRenderer].nextStart = true;
            m.rows[RowKarma].nextStart = true;
#if defined(TOA_REGION_JP) && TOA_REGION_JP
            for (int r : {RowKarma, RowTitle})
            {
                m.rows[r].disabled = true;
                m.rows[r].note = "USA disc only";
            }
#else
            if (!switchedOn("TOA_KARMA")) // left out of this run
            {
                m.rows[RowTitle].disabled = true;
                m.rows[RowTitle].note = "Karma Edition is off";
            }
#endif
            if (g.pcsx2)
            {
                // PCSX2 GS: its own texture filtering and present pass (the launcher's PCSX2 options)
                m.rows[RowTexUpscale].disabled = true;
                m.rows[RowTexUpscale].note = "Native renderer only";
                m.rows[RowSharp].disabled = true;
                m.rows[RowSharp].note = "Native renderer only";
            }
            if (g.start.renderer == "native-dx12")
            {
                m.rows[RowTexUpscale].disabled = true;
                m.rows[RowTexUpscale].note = "Vulkan only";
                m.rows[RowSharp].disabled = true;
                m.rows[RowSharp].note = "Vulkan only";
            }
            const auto envNote = [&](int r, bool env)
            {
                if (env && m.rows[static_cast<size_t>(r)].note.empty())
                    m.rows[static_cast<size_t>(r)].note = "Set by the environment for this run";
            };
            envNote(RowFrameRate, g.start.envFrameRate);
            envNote(RowTexUpscale, g.start.envTexUpscale);
            envNote(RowSharp, g.start.envSharp);
            envNote(RowFps, g.start.envFps);
            envNote(RowScale, g.start.envScale);
            envNote(RowWidescreen, g.start.envWidescreen);
            envNote(RowRenderer, g.start.envRenderer);
            m.dividerBefore = RowScale;
            m.selected = g.selected;
            m.status = g.status;
            return m;
        }

        void submit(uint32_t areaW, uint32_t areaH)
        {
            const PanelImage image = renderPanel(model(), areaW, areaH);
            if (g.pcsx2)
            {
                if (image.width && image.rgba)
                    GSPcsx2Backend::PanelShow(image.rgba->data(), image.width, image.height, static_cast<int32_t>(image.x),
                                              static_cast<int32_t>(image.y), kDimColor);
                else
                    GSPcsx2Backend::PanelShow(nullptr, 0u, 0u, 0, 0, 0u);
                return;
            }
            if (!image.width || !image.rgba)
            {
                render::panelSubmit(nullptr);
                return;
            }
            auto list = std::make_shared<render::OverlayList>();
            list->displayWidth = static_cast<float>(areaW);
            list->displayHeight = static_cast<float>(areaH);
            if (!g.white)
                g.white = std::make_shared<const std::vector<uint8_t>>(16u, uint8_t(255));
            list->textures.push_back({kWhiteId, 1u, 2u, 2u, g.white});
            list->textures.push_back({kPanelId, ++g.version, image.width, image.height, image.rgba});
            const auto quad = [&](uint64_t texture, float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1,
                                  uint32_t color)
            {
                render::OverlayCommand command{};
                command.clip[0] = 0.0f;
                command.clip[1] = 0.0f;
                command.clip[2] = static_cast<float>(areaW);
                command.clip[3] = static_cast<float>(areaH);
                command.texture = texture;
                command.indexOffset = static_cast<uint32_t>(list->indices.size());
                command.vertexOffset = static_cast<uint32_t>(list->vertices.size());
                command.indexCount = 6u;
                list->vertices.push_back({x0, y0, u0, v0, color});
                list->vertices.push_back({x1, y0, u1, v0, color});
                list->vertices.push_back({x1, y1, u1, v1, color});
                list->vertices.push_back({x0, y1, u0, v1, color});
                for (const uint16_t i : {0, 1, 2, 0, 2, 3})
                    list->indices.push_back(i);
                list->commands.push_back(command);
            };
            quad(kWhiteId, 0.0f, 0.0f, static_cast<float>(areaW), static_cast<float>(areaH), 0.5f, 0.5f, 0.5f, 0.5f, kDimColor);
            const float x = static_cast<float>(image.x), y = static_cast<float>(image.y);
            quad(kPanelId, x, y, x + static_cast<float>(image.width), y + static_cast<float>(image.height), 0.0f, 0.0f, 1.0f, 1.0f,
                 0xFFFFFFFFu);
            if (!render::overlayValid(*list))
            {
                std::fprintf(stderr, "[panel] the panel's overlay is over a limit (%ux%u): not shown\n", image.width, image.height);
                render::panelSubmit(nullptr);
                return;
            }
            render::panelSubmit(std::move(list));
        }

        void represent()
        {
            GSThreadedBackend::RunOnActiveWorker([](GSRasterBackend &backend)
            {
                if (auto *live = dynamic_cast<GSLiveBackend *>(&backend))
                    (void)live->RepresentLast();
            });
        }

        // A change that takes effect now (the rows that are live).
        void applyLive(int row, PanelResult &result)
        {
            const std::string &v = g.choices[row][static_cast<size_t>(g.value[row])].value;
            switch (row)
            {
            case RowFps:
                g.fps = v == "1";
                result.fps = g.fps ? 1 : 0;
                break;
            case RowTitle:
                title_scene::setKarma(v == "1");
                break;
            case RowSharp:
                render::live::presentSharp.store(v == "1" ? 1 : 0, std::memory_order_relaxed);
                break;
            case RowFrameRate:
            {
                const uint32_t rate = rateOf(v);
                if (!g.pcsx2 && g.start.frameRate > 60u && rate > 60u) // PCSX2 GS: its rate is read once at start
                    render::live::frameRate.store(rate, std::memory_order_relaxed);
                break;
            }
            default:
                break; // texture upscaling at close; scale, widescreen and renderer at the next start
            }
        }

        void openPanel(const char *by)
        {
            g.open = true;
            g.selected = 0;
            g.status.clear();
            g.saveFailed = false;
            loadIni();
            g.dirty = true;
            g.drawnW = g.drawnH = 0;
            g.sawArea = false;
            g.openedAt = Clock::now();
            g.representAt = {};
            if (!g.pcsx2)
                render::panelSet(true);
            hb::request(true);
            std::fprintf(stderr, "[panel] opened (%s)\n", by);
        }

        void closePanel()
        {
            // texture upscaling: on the GS thread while the EE is still held (nothing of the game's runs meanwhile)
            // Texture upscaling: on the GS thread in front of the game's next GS work (the EE may not be parked yet when
            // the panel closes during "Pausing...", so nothing here waits for the GS thread).
            const int tex = g.value[RowTexUpscale];
            if (tex != g.loaded[RowTexUpscale] && tex != g.texApplied && texLive(tex)) // changed here, and live
            {
                const std::string mode = g.choices[RowTexUpscale][static_cast<size_t>(tex)].value;
                const int code = mode == "xbrz2" ? 1 : mode == "hybrid2" ? 2 : 0;
                const bool queued = GSThreadedBackend::EnqueueInOrderOnActive([mode, code](GSRasterBackend &backend)
                {
                    auto *live = dynamic_cast<GSLiveBackend *>(&backend);
                    const bool taken = live && live->LiveSetting("texUpscale", code);
                    std::fprintf(stderr, "[panel] texture upscaling %s%s\n", mode.c_str(), taken ? "" : ": not taken by this renderer");
                });
                if (queued)
                    g.texApplied = tex;
            }
            // toa.ini: only the keys the panel changed (the rest of the file, hand-written lines included, stays)
            static const char *const kKeys[RowCount] = {"FrameRate", "NativeTexUpscale", "NativePresentSharp", "FpsCounter", "Scale",
                                                        "Widescreen", "Renderer", "KarmaEdition", "KarmaTitle"};
            std::vector<config::Update> updates;
            for (int r = 0; r < RowCount; ++r)
                if (g.value[r] != g.loaded[r])
                    updates.push_back({r == RowTitle || r == RowKarma ? "Game" : "Display", kKeys[r], g.choices[r][static_cast<size_t>(g.value[r])].value});
            if (!updates.empty())
            {
                std::string error;
                if (config::save(g.start.ini, updates, error))
                    std::fprintf(stderr, "[panel] toa.ini: %zu setting(s) saved\n", updates.size());
                else
                    std::fprintf(stderr, "[panel] toa.ini not saved: %s\n", error.c_str());
            }
            if (g.pcsx2)
                GSPcsx2Backend::PanelShow(nullptr, 0u, 0u, 0, 0, 0u);
            else
                render::panelSet(false);
            hb::request(false);
            g.open = false;
            std::fprintf(stderr, "[panel] closed\n");
        }

        // A direction with the key-repeat rule; true on the press and on each repeat.
        bool step(const PanelInput &in, uint32_t bit, Clock::time_point now)
        {
            if (in.pressed & bit)
            {
                g.repeatBit = bit;
                g.repeatAt = now + kRepeatDelay;
                return true;
            }
            if ((in.down & bit) && g.repeatBit == bit && now >= g.repeatAt)
            {
                g.repeatAt = now + kRepeatEvery;
                return true;
            }
            if (!(in.down & bit) && g.repeatBit == bit)
                g.repeatBit = 0u;
            return false;
        }

        PanelResult tick(const PanelInput &in, bool fpsVisible)
        {
            PanelResult result;
            const Clock::time_point now = Clock::now();
            g.fps = fpsVisible;
            if (!g.open)
            {
                // SELECT + START, nothing else, held for kComboHold (normal play never holds both that long)
                constexpr uint32_t both = hb::kSelect | hb::kStart;
                const bool combo = (in.down & both) == both && (in.down & ~both) == 0u;
                if (!(in.down & both))
                    g.comboLatched = false;
                if (!combo)
                    g.comboSince = {};
                else if (g.comboSince == Clock::time_point{})
                    g.comboSince = now;
                const bool comboDue = combo && !g.comboLatched && now - g.comboSince >= kComboHold;
                if (!(in.pressed & hb::kKey) && !comboDue)
                    return result;
                if (!g.native && !(g.pcsx2 && GSPcsx2Backend::PanelSupported()))
                {
                    static bool said = false;
                    if (!said)
                        std::fprintf(stderr, "[panel] the settings panel needs the native renderer or a PCSX2 GS library with the panel "
                                             "(renderer %s)\n", g.start.renderer.c_str());
                    said = true;
                    return result;
                }
                g.comboLatched = comboDue;
                g.comboSince = {};
                openPanel(comboDue && !(in.pressed & hb::kKey) ? "SELECT + START" : "F1");
            }
            else
            {
                if ((in.pressed & (hb::kBack | hb::kKey)) != 0u)
                {
                    closePanel();
                    return result; // closed: the runtime keeps the pads blocked until every key is let go
                }
                bool changed = false;
                if (step(in, hb::kUp, now))
                {
                    g.selected = (g.selected + RowCount - 1) % RowCount;
                    changed = true;
                }
                if (step(in, hb::kDown, now))
                {
                    g.selected = (g.selected + 1) % RowCount;
                    changed = true;
                }
                int delta = 0;
                if (step(in, hb::kLeft, now))
                    delta = -1;
                if (step(in, hb::kRight, now))
                    delta = 1;
                const int r = g.selected;
                const bool rowDisabled = (g.pcsx2 || g.start.renderer == "native-dx12") && (r == RowTexUpscale || r == RowSharp);
                const int count = static_cast<int>(g.choices[r].size());
                if ((in.pressed & hb::kAccept) && !delta && count > 0)
                    delta = isToggle(r) ? 1 : 0; // x toggles a switch
                if (delta && !rowDisabled && count > 0)
                {
                    const bool toggle = isToggle(r);
                    const int next = toggle ? (g.value[r] + 1) % 2 : std::clamp(g.value[r] + delta, 0, count - 1);
                    if (next != g.value[r])
                    {
                        g.value[r] = next;
                        applyLive(r, result);
                        changed = true;
                    }
                }
                if (r == RowFps || changed)
                    g.value[RowFps] = g.fps ? 1 : 0;
                if (result.fps >= 0)
                    g.value[RowFps] = result.fps;
                g.dirty = g.dirty || changed;
            }

            // what the footer says
            const std::string status = hb::held() ? std::string("saved to toa.ini on close") : std::string("Pausing\xE2\x80\xA6");
            if (status != g.status)
            {
                g.status = status;
                g.dirty = true;
            }
            uint32_t w = 0, h = 0;
            if (g.pcsx2 ? GSPcsx2Backend::PanelArea(w, h) : render::panelArea(w, h))
                g.sawArea = true;
            else if (!g.sawArea && now - g.openedAt > kNoPresentGiveUp && hb::held())
            {
                // held, and still no present reports an area: nothing can show the panel (a failed native renderer)
                std::fprintf(stderr, "[panel] no native present while held: closed\n");
                closePanel();
                return result;
            }
            if (w && h && (g.dirty || w != g.drawnW || h != g.drawnH))
            {
                submit(w, h);
                g.drawnW = w;
                g.drawnH = h;
                g.dirty = false;
                g.representAt = {};
            }
            if (hb::held() && now >= g.representAt)
            {
                represent();
                g.representAt = now + kRepresentEvery;
            }
            result.open = true;
            return result;
        }
    }

    void showHeldPicture() { represent(); }

    void install(const Start &start)
    {
        const char *off = std::getenv("PS2X_PORT_PANEL");
        if (off && *off == '0')
            return;
        g.start = start;
        g.native = start.renderer == "native-vk" || start.renderer == "native-dx12";
        g.pcsx2 = start.renderer == "pcsx2";
        hb::setPanelTick(&tick);
        std::fprintf(stderr, "[panel] ready (F1 / SELECT + START held 1 s): renderer %s, frame rate %u (auto %u), sharp %s, "
                             "texture upscaling %s\n",
                     start.renderer.c_str(), start.frameRate, start.autoFrameRate, start.sharp ? "on" : "off",
                     start.texUpscale.empty() ? "off" : start.texUpscale.c_str());
    }
}
