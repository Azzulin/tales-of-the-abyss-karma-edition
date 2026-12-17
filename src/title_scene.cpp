#include "title_scene.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"
#include "render/title_logo.h"

namespace toa::title_scene
{
#if !(defined(TOA_REGION_JP) && TOA_REGION_JP)
namespace
{

// The game's addresses (USA; docs/findings/title_scene.md in the owner's earlier port, toa-recomp).
namespace sym
{
constexpr uint32_t gp_game_data = TOA_A(0x5D7808u);   // *(gp - 0x5CE8): the game's system object
constexpr uint32_t gp_map_table = TOA_A(0x5D7B10u);   // *(gp - 0x59E0): 650 entries of 0x14 bytes, file name first
constexpr uint32_t gp_cast_reload = TOA_A(0x5D7D44u); // gp - 0x57AC, u8: the next map setup loads the cast's models again
constexpr uint32_t main_map_setup = TOA_A(0x217380u);          // (field scene): loads the map numbered system + 0x3C4
constexpr uint32_t main_character_place = TOA_A(0x20B2A0u);    // (character): model to position and angles, animation one step
constexpr uint32_t main_character_draw = TOA_A(0x20B080u);     // (character)
constexpr uint32_t main_character_destroy = TOA_A(0x20B5F0u);  // (character)
constexpr uint32_t main_character_attach = TOA_A(0x20BA70u);   // (character, model): the model and its own motion
constexpr uint32_t main_resource_pack = TOA_A(0x293630u);      // (resources, number, 0): the loaded file of a resource number
constexpr uint32_t main_pack_model = TOA_A(0x296260u);         // (pack, low byte of the number): the model in it
constexpr uint32_t main_pack_motion = TOA_A(0x2962C0u);        // (pack, entry): a motion; 2 standing, 4 walking, 5 running
constexpr uint32_t main_object_set_motion = TOA_A(0x212860u);  // (object, motion, frames of blend, ...)
constexpr uint32_t main_music_play = TOA_A(0x337940u);         // (number in the table at 0x540A20)
constexpr uint32_t main_music_stop = TOA_A(0x337950u);         // (): fades what plays
constexpr uint32_t main_camera_look_at = TOA_A(0x32D6C0u);     // (position, target, up or 0)
constexpr uint32_t main_im2d_primitive = TOA_A(0x1BD2A8u);     // RwIm2D (type, vertices, count)
constexpr uint32_t main_resources = TOA_A(0x5E5400u);          // data: what the resource functions take
constexpr uint32_t main_cast_costumes = TOA_A(0x539990u);      // data: per cast member, a table of file names, one per costume
constexpr uint32_t main_cast_models = TOA_A(0x5F4DF0u);        // data: resource numbers of Luke, Tear, Jade, Anise, Guy, Natalia, Asch
} // namespace sym

// The map table: 650 entries of 0x14 bytes, the file's name first. The title is one of them.
constexpr uint32_t kMaps = 650u;
constexpr uint32_t kMapSize = 0x14u;
constexpr uint32_t kTitleMap = 648u;
constexpr uint32_t kCurrentMap = 0x3C4u; // in the game data

// The scene.
constexpr const char *kSong = "0x5C";     // "meaning of birth"
constexpr const char *kLukeModel = "0";   // his costume with short hair
constexpr const char *kMap = "gle_d00"; // Tataroo Valley by night
constexpr const char *kCamera = "-338,421,-453,-1405,352,-884";
constexpr const char *kLuke = "-1003,199,-567,238", *kAschSpot = "-951,194,-651,238";

PS2Runtime::RecompiledFunction g_setup = nullptr;
std::string g_map;
std::atomic<bool> g_wanted{true};
bool g_fixed = false;       // by an environment variable
bool g_shown = false;       // what the title has now; the game's thread
uint32_t g_ownName = 0u;    // the title map's own file name

struct View
{
    float position[3];
    float target[3];
};
PS2Runtime::RecompiledFunction g_camera = nullptr;
std::vector<View> g_views;
PS2Runtime::RecompiledFunction g_place = nullptr, g_draw = nullptr, g_attach = nullptr, g_pack = nullptr, g_packModel = nullptr, g_packMotion = nullptr,
                              g_setMotion = nullptr;
uint32_t g_aschPack = 0u;
PS2Runtime::RecompiledFunction g_destroy = nullptr, g_musicPlay = nullptr, g_musicStop = nullptr;
uint32_t g_song = 0u, g_lukeModel = ~0u;
bool g_playing = false;
constexpr uint32_t kCostumes = 11u; // Luke's
uint32_t g_costumes[kCostumes] = {};  // their file names while the title has another
bool g_dressed = false;
uint32_t g_framesEach = 20u, g_frame = 0u;

// A character on the map: the scene's object holds it at +0x118, and four more for what it carries. Asch takes the last of
// those: the game frees it with the rest. Its bone number, -1, keeps the game from placing it in Luke's hand.
constexpr uint32_t kCarried = 4u - 1u;
constexpr uint32_t kCharacterSize = 0x110u;
constexpr uint32_t kToAsch = kCharacterSize * (1u + kCarried);          // from Luke's character
constexpr uint32_t kToCharacter = 0x118u; // in the object
constexpr uint32_t kToAschBone = kToCharacter - (0x98u + 2u * kCarried);      // before it
constexpr uint32_t kToNumber = kToCharacter - 0x7Cu; // before it: the resource number of the object's model
constexpr uint32_t kModel = 0x54u;
constexpr uint32_t kLight = 0x24u; // three floats, taken from the map's light
constexpr uint32_t kLook = 0x8Cu; // u8: how it is lit and drawn
constexpr uint32_t kStanding = 2u; // in a model's pack
constexpr uint32_t kAsch = 6u;    // in the cast
struct Spot
{
    bool used;
    float position[3];
    float angle;
};
Spot g_lukeSpot{}, g_aschSpot{};

// Calls made one after another from a hook. A guest call may be interrupted and resumed, and then it returns through its
// return address: the hooked function's own entry, which comes back here.
struct Sequence
{
    uint32_t entry;
    uint32_t luke = 0u;
    uint32_t back = 0u;
    int step = 0;
};
Sequence g_placing{sym::main_character_place}, g_drawing{sym::main_character_draw}, g_leaving{sym::main_character_destroy};

uint32_t read32(const uint8_t *rdram, uint32_t address)
{
    uint32_t value = 0u;
    address &= PS2_RAM_MASK;
    if (address <= PS2_RAM_SIZE - sizeof(value))
        std::memcpy(&value, rdram + address, sizeof(value));
    return value;
}

void write32(uint8_t *rdram, uint32_t address, uint32_t value)
{
    address &= PS2_RAM_MASK;
    if (address <= PS2_RAM_SIZE - sizeof(value))
        std::memcpy(rdram + address, &value, sizeof(value));
}

bool named(const uint8_t *rdram, uint32_t address, const std::string &name)
{
    address &= PS2_RAM_MASK;
    return address != 0u && address + name.size() < PS2_RAM_SIZE &&
           std::memcmp(rdram + address, name.c_str(), name.size() + 1u) == 0;
}

bool atTitle(const uint8_t *rdram)
{
    return g_shown && read32(rdram, read32(rdram, sym::gp_game_data) + kCurrentMap) == kTitleMap;
}

// Luke's costume at the title: its file name stands in for all of his, as the game picks one only later. On leaving, they
// are put back and the cast is loaded again.
void dressLuke(uint8_t *rdram, bool title)
{
    const uint32_t names = read32(rdram, sym::main_cast_costumes);
    if (title == g_dressed || names == 0u)
        return;
    if (title)
        for (uint32_t i = 0; i < kCostumes; ++i)
            g_costumes[i] = read32(rdram, names + i * 4u);
    for (uint32_t i = 0; i < kCostumes; ++i)
        write32(rdram, names + i * 4u, g_costumes[title ? g_lukeModel : i]);
    g_dressed = title;
    rdram[sym::gp_cast_reload & PS2_RAM_MASK] = 1u;
}

// Loads the current map's files. The title's entry gets the other map's name; its number stays, which the title's code asks for.
void setup(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    if (ctx->pc != sym::main_map_setup)
    {
        g_setup(rdram, ctx, runtime);
        return;
    }
    const uint32_t table = read32(rdram, sym::gp_map_table);
    if (table != 0u && read32(rdram, read32(rdram, sym::gp_game_data) + kCurrentMap) == kTitleMap)
    {
        const uint32_t entry = table + kTitleMap * kMapSize;
        if (g_ownName == 0u)
            g_ownName = read32(rdram, entry);
        g_shown = g_wanted.load(std::memory_order_relaxed);
        toa::render::setTitleLogo(g_shown);
        uint32_t found = 0u;
        for (uint32_t map = 0; map < kMaps && found == 0u; ++map)
            if (const uint32_t name = read32(rdram, table + map * kMapSize); named(rdram, name, g_map))
                found = name;
        if (found == 0u)
            std::fprintf(stderr, "[title] TOA_TITLE_MAP: no map called %s\n", g_map.c_str());
        write32(rdram, entry, g_shown && found != 0u ? found : g_ownName);
    }
    if (g_lukeModel < kCostumes)
        dressLuke(rdram, atTitle(rdram));
    g_setup(rdram, ctx, runtime);
}

bool isLuke(const uint8_t *rdram, uint32_t character)
{
    const uint32_t number = read32(rdram, character - kToNumber);
    return number != 0u && number == read32(rdram, sym::main_cast_models) && read32(rdram, character + kModel) != 0u;
}

void put(uint8_t *rdram, uint32_t character, const Spot &spot)
{
    if (!spot.used)
        return;
    const float values[6] = {spot.position[0], spot.position[1], spot.position[2], 0.0f, spot.angle, 0.0f};
    std::memcpy(rdram + (character & PS2_RAM_MASK), values, sizeof(values));
}

// False when the call was interrupted: it comes back through the sequence's entry.
bool call(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime, Sequence &sequence, uint32_t address,
          PS2Runtime::RecompiledFunction function, uint32_t a0, uint32_t a1)
{
    ++sequence.step;
    SET_GPR_U32(ctx, 4, a0);
    SET_GPR_U32(ctx, 5, a1);
    SET_GPR_U32(ctx, 6, 0u);
    SET_GPR_U32(ctx, 7, 1u);
    SET_GPR_U32(ctx, 8, 0u);
    SET_GPR_U32(ctx, 9, 0u);
    SET_GPR_U32(ctx, 31, sequence.entry);
    ctx->pc = address;
    function(rdram, ctx, runtime);
    return ctx->pc == sequence.entry;
}

void finish(R5900Context *ctx, Sequence &sequence)
{
    sequence.step = 0;
    SET_GPR_U32(ctx, 31, sequence.back);
    ctx->pc = sequence.back;
}

// (character): Luke's turn places Asch too.
void place(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    Sequence &s = g_placing;
    if (s.step == 0)
    {
        const uint32_t character = getRegU32(ctx, 4);
        if (ctx->pc != s.entry || !atTitle(rdram) || !isLuke(rdram, character))
        {
            g_place(rdram, ctx, runtime);
            return;
        }
        s.luke = character;
        s.back = getRegU32(ctx, 31);
        put(rdram, character, g_lukeSpot);
        if (!call(rdram, ctx, runtime, s, sym::main_character_place, g_place, character, 0u))
            return;
    }
    const uint32_t asch = s.luke + kToAsch;
    const uint32_t number = read32(rdram, sym::main_cast_models + kAsch * 4u);
    if (s.step == 1)
    {
        if (!g_aschSpot.used || number == 0u)
        {
            finish(ctx, s);
            return;
        }
        if (read32(rdram, asch + kModel) != 0u)
            s.step = 6;
        else if (!call(rdram, ctx, runtime, s, sym::main_resource_pack, g_pack, sym::main_resources, number))
            return;
    }
    if (s.step == 2)
    {
        g_aschPack = getRegU32(ctx, 2);
        if (!call(rdram, ctx, runtime, s, sym::main_pack_model, g_packModel, g_aschPack, number & 0xFFu))
            return;
    }
    if (s.step == 3 && !call(rdram, ctx, runtime, s, sym::main_character_attach, g_attach, asch, getRegU32(ctx, 2)))
        return;
    if (s.step == 4 && !call(rdram, ctx, runtime, s, sym::main_pack_motion, g_packMotion, g_aschPack, kStanding))
        return;
    if (s.step == 5 && !call(rdram, ctx, runtime, s, sym::main_object_set_motion, g_setMotion, asch - kToCharacter, getRegU32(ctx, 2)))
        return;
    if (s.step == 6)
    {
        if (g_song == 0u || g_playing)
            ++s.step;
        else
        {
            g_playing = true;
            if (!call(rdram, ctx, runtime, s, sym::main_music_play, g_musicPlay, g_song, 0u))
                return;
        }
    }
    if (s.step == 7)
    {
        const int16_t none = -1;
        std::memcpy(rdram + ((s.luke - kToAschBone) & PS2_RAM_MASK), &none, sizeof(none));
        rdram[(asch + kLook) & PS2_RAM_MASK] = rdram[(s.luke + kLook) & PS2_RAM_MASK];
        std::memcpy(rdram + ((asch + kLight) & PS2_RAM_MASK), rdram + ((s.luke + kLight) & PS2_RAM_MASK), 3u * sizeof(float));
        put(rdram, asch, g_aschSpot);
        if (!call(rdram, ctx, runtime, s, sym::main_character_place, g_place, asch, 0u))
            return;
    }
    finish(ctx, s);
}

// (character): Luke goes when the title is left.
void destroy(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    Sequence &s = g_leaving;
    if (s.step == 0)
    {
        const uint32_t character = getRegU32(ctx, 4);
        if (ctx->pc != s.entry || !g_playing || !isLuke(rdram, character))
        {
            g_destroy(rdram, ctx, runtime);
            return;
        }
        s.luke = character;
        s.back = getRegU32(ctx, 31);
        g_playing = false;
        if (g_lukeModel < kCostumes)
            dressLuke(rdram, false);
        if (!call(rdram, ctx, runtime, s, sym::main_music_stop, g_musicStop, 0u, 0u))
            return;
    }
    if (s.step == 1 && !call(rdram, ctx, runtime, s, sym::main_character_destroy, g_destroy, s.luke, 0u))
        return;
    finish(ctx, s);
}

// (character)
void draw(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    Sequence &s = g_drawing;
    if (s.step == 0)
    {
        const uint32_t character = getRegU32(ctx, 4);
        if (ctx->pc != s.entry || !g_aschSpot.used || !atTitle(rdram) || !isLuke(rdram, character) || read32(rdram, character + kToAsch + kModel) == 0u)
        {
            g_draw(rdram, ctx, runtime);
            return;
        }
        s.luke = character;
        s.back = getRegU32(ctx, 31);
        if (!call(rdram, ctx, runtime, s, sym::main_character_draw, g_draw, character, 0u))
            return;
    }
    if (s.step == 1 && !call(rdram, ctx, runtime, s, sym::main_character_draw, g_draw, s.luke + kToAsch, 0u))
        return;
    finish(ctx, s);
}

// The title's 2D, in the game's 512x448: the logo goes up and gets smaller, the menu's lines go down, the people stand between.
constexpr uint32_t kVertexSize = 0x40u; // x and y first
constexpr float kLogoScale = 0.56f, kLogoTop = 20.0f, kLogoNewTop = 8.0f, kMiddle = 256.0f, kMenuDown = 12.0f, kMenuRight = 118.0f;
PS2Runtime::RecompiledFunction g_primitive = nullptr;

// (type, vertices, count)
void primitive(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    const uint32_t vertices = getRegU32(ctx, 5) & PS2_RAM_MASK;
    if (ctx->pc != sym::main_im2d_primitive || getRegU32(ctx, 6) != 4u || vertices > PS2_RAM_SIZE - 4u * kVertexSize || !atTitle(rdram))
    {
        g_primitive(rdram, ctx, runtime);
        return;
    }
    float own[4][2], low[2] = {1e9f, 1e9f}, high[2] = {-1e9f, -1e9f};
    for (uint32_t i = 0; i < 4u; ++i)
    {
        std::memcpy(own[i], rdram + vertices + i * kVertexSize, sizeof(own[i]));
        for (int axis = 0; axis < 2; ++axis)
        {
            low[axis] = std::min(low[axis], own[i][axis]);
            high[axis] = std::max(high[axis], own[i][axis]);
        }
    }
    const float width = high[0] - low[0], height = high[1] - low[1];
    const bool logo = width > 380.0f && width < 440.0f && height > 440.0f;
    const bool line = width > 195.0f && width < 215.0f && height > 25.0f && height < 35.0f && low[1] > 285.0f;
    if (!logo && !line)
    {
        g_primitive(rdram, ctx, runtime);
        return;
    }
    for (uint32_t i = 0; i < 4u; ++i)
    {
        const float moved[2] = {logo ? kMiddle + (own[i][0] - kMiddle) * kLogoScale : own[i][0] + kMenuRight,
                                logo ? kLogoNewTop + (own[i][1] - kLogoTop) * kLogoScale : own[i][1] + kMenuDown};
        std::memcpy(rdram + vertices + i * kVertexSize, moved, sizeof(moved));
    }
    g_primitive(rdram, ctx, runtime);
    for (uint32_t i = 0; i < 4u; ++i)
        std::memcpy(rdram + vertices + i * kVertexSize, own[i], sizeof(own[i]));
}

// An option, or what the scene has.
const char *option(const char *name, const char *scene)
{
    const char *value = std::getenv(name);
    return value && *value ? value : scene;
}

Spot readSpot(const char *text)
{
    Spot spot{};
    spot.used = text && std::sscanf(text, "%f,%f,%f,%f", &spot.position[0], &spot.position[1], &spot.position[2], &spot.angle) == 4;
    return spot;
}

// (position, target, up or 0)
void camera(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    if (ctx->pc == sym::main_camera_look_at && atTitle(rdram))
    {
        const View &view = g_views[(g_frame++ / g_framesEach) % g_views.size()];
        const uint32_t position = getRegU32(ctx, 4) & PS2_RAM_MASK, target = getRegU32(ctx, 5) & PS2_RAM_MASK;
        if (position <= PS2_RAM_SIZE - sizeof(view.position) && target <= PS2_RAM_SIZE - sizeof(view.target))
        {
            // The game's own camera goes on from its last values: they are put back.
            View own;
            std::memcpy(own.position, rdram + position, sizeof(own.position));
            std::memcpy(own.target, rdram + target, sizeof(own.target));
            std::memcpy(rdram + position, view.position, sizeof(view.position));
            std::memcpy(rdram + target, view.target, sizeof(view.target));
            g_camera(rdram, ctx, runtime);
            std::memcpy(rdram + position, own.position, sizeof(own.position));
            std::memcpy(rdram + target, own.target, sizeof(own.target));
            return;
        }
    }
    g_camera(rdram, ctx, runtime);
}

void readViews(const char *text)
{
    View view{};
    int length = 0;
    while (std::sscanf(text, "%f,%f,%f,%f,%f,%f%n", &view.position[0], &view.position[1], &view.position[2], &view.target[0],
                       &view.target[1], &view.target[2], &length) == 6)
    {
        g_views.push_back(view);
        text += length;
        if (*text != ';')
            return;
        ++text;
    }
}

} // namespace

void setKarma(bool on)
{
    if (!g_fixed)
        g_wanted.store(on, std::memory_order_relaxed);
}

bool karma()
{
    return g_wanted.load(std::memory_order_relaxed);
}

void install(PS2Runtime &runtime)
{
    const char *map = std::getenv("TOA_TITLE_MAP");
    const bool scene = !(map && *map);
    if (scene)
        map = kMap;
    if (const char *title = option("TOA_TITLE", scene ? nullptr : "karma"))
    {
        g_fixed = true;
        g_wanted = std::string(title) != "original";
    }
    if (const char *karma = std::getenv("TOA_TITLE_KARMA"); !g_fixed && karma && *karma)
        g_wanted = std::string(karma) != "0";
    g_map = map;
    g_setup = runtime.lookupFunction(sym::main_map_setup);
    if (!g_setup || !runtime.replaceFunction(sym::main_map_setup, &setup))
        std::fprintf(stderr, "[title] title scene: its hook is missing\n");

    g_song = static_cast<uint32_t>(std::strtoul(option("TOA_TITLE_SONG", scene ? kSong : "0"), nullptr, 0));
    g_lukeModel = static_cast<uint32_t>(std::strtoul(option("TOA_TITLE_LUKE_MODEL", scene ? kLukeModel : "-1"), nullptr, 0));
    g_lukeSpot = readSpot(option("TOA_TITLE_LUKE", scene ? kLuke : nullptr));
    g_aschSpot = readSpot(option("TOA_TITLE_ASCH", scene ? kAschSpot : nullptr));
    if (g_lukeSpot.used || g_aschSpot.used)
    {
        g_place = runtime.lookupFunction(sym::main_character_place);
        g_draw = runtime.lookupFunction(sym::main_character_draw);
        g_attach = runtime.lookupFunction(sym::main_character_attach);
        g_pack = runtime.lookupFunction(sym::main_resource_pack);
        g_packModel = runtime.lookupFunction(sym::main_pack_model);
        g_packMotion = runtime.lookupFunction(sym::main_pack_motion);
        g_setMotion = runtime.lookupFunction(sym::main_object_set_motion);
        g_destroy = runtime.lookupFunction(sym::main_character_destroy);
        g_musicPlay = runtime.lookupFunction(sym::main_music_play);
        g_musicStop = runtime.lookupFunction(sym::main_music_stop);
        if (!g_destroy || !g_musicPlay || !g_musicStop || !runtime.replaceFunction(sym::main_character_destroy, &destroy) ||
            !g_packMotion || !g_setMotion || !g_place || !g_draw || !g_attach || !g_pack || !g_packModel || !runtime.replaceFunction(sym::main_character_place, &place) ||
            !runtime.replaceFunction(sym::main_character_draw, &draw))
            std::fprintf(stderr, "[title] title scene: its character hooks are missing\n");
        g_primitive = runtime.lookupFunction(sym::main_im2d_primitive);
        if (!g_primitive || !runtime.replaceFunction(sym::main_im2d_primitive, &primitive))
            std::fprintf(stderr, "[title] title scene: its 2D hook is missing\n");
    }

    if (const char *views = option("TOA_TITLE_CAMERA", scene ? kCamera : nullptr))
        readViews(views);
    if (const char *frames = std::getenv("TOA_TITLE_CAMERA_FRAMES"); frames && std::atoi(frames) > 0)
        g_framesEach = static_cast<uint32_t>(std::atoi(frames));
    if (!g_views.empty())
    {
        g_camera = runtime.lookupFunction(sym::main_camera_look_at);
        if (!g_camera || !runtime.replaceFunction(sym::main_camera_look_at, &camera))
            std::fprintf(stderr, "[title] title scene: its camera hook is missing\n");
    }
    std::fprintf(stderr, "[title] %s title screen%s (map %s)\n", g_wanted ? "Karma Edition" : "original",
                 g_fixed ? ", fixed for this run" : "", g_map.c_str());
}
#else
void install(PS2Runtime &) { std::fprintf(stderr, "[title] the Karma Edition title screen is for the USA release only\n"); }
void setKarma(bool) {}
bool karma() { return false; }
#endif

} // namespace toa::title_scene
