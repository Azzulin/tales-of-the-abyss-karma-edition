#include "guide.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <queue>
#include <set>

#include "feature_switch.h"
#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"
#include "story_index.h"
#include "story_memory.h"

extern const uint32_t g_ps2RecompiledFunctionTableBase_field;
extern const uint32_t g_ps2RecompiledFunctionTableEnd_field;
extern PS2Runtime::RecompiledFunction g_ps2RecompiledFunctionTable_field[];

namespace toa::guide
{
namespace
{
std::mutex g_mutex;
View g_view;
} // namespace
std::vector<std::string> g_placeNames; // by map; written once, before g_namesKnown
std::atomic<bool> g_namesKnown{false};
std::string placeName(int32_t map)
{
    if (map >= story_index::kWorld)
        return "World map";
    return g_namesKnown.load(std::memory_order_acquire) && map >= 0 && map < static_cast<int32_t>(g_placeNames.size()) ? g_placeNames[map] : std::string();
}
std::atomic<bool> g_openJournal{false}; // the button was pressed (guide_ui.cpp opens it)

View view()
{
    const std::lock_guard<std::mutex> lock(g_mutex);
    return g_view;
}

#if !(defined(TOA_REGION_JP) && TOA_REGION_JP)
namespace
{
constexpr uint32_t kFrame = TOA_A(0x32E140u);  // Sys_UpdateFrameTiming, once a game frame (field60.cpp)
constexpr uint32_t kPlayer = TOA_A(0x21BAF0u); // (player): looks for triggers under the party; every frame they can walk
constexpr uint32_t kWorldParty = TOA_A(0x685FF0u); // the world map's mover of the party
constexpr uint32_t kSysPtr = TOA_A(0x5D802Cu), kGamePtr = TOA_A(0x5D7808u), kPadsPtr = TOA_A(0x5D8078u);
constexpr uint32_t kMap = TOA_A(0x5D7AE0u), kScenePtr = TOA_A(0x5D7AE4u), kMapNames = TOA_A(0x5D7B10u), kVariables = TOA_A(0x5F4FC0u);
constexpr uint32_t kWorldPtr = TOA_A(0x5D9008u), kWorldPosition = 0x574u;
// The world map's 150 pieces on the screen (drawn by 0x66ACF0): +9 what, +0xB drawn, +0x10/+0x14 x/y, +0x3B alpha,
// +0x30 to +0x58 the texture's corners, +0x60 scale. The maps' texture is the whole world, which goes round.
constexpr uint32_t kPieces = 0x6D11Cu, kPieceSize = 0xA8u, kPieceCount = 150u, kRoundMap = 0x12u, kWholeMap = 0x13u;
constexpr float kWorldSize = 108800.0f;
constexpr uint32_t kSynopsis = TOA_A(0x5406D0u); // the Synopsis: {title, condition, parts {., ., first step, last, text}...}
constexpr uint32_t kMaps = 650u, kModeField = 6u, kModeWorld = 9u;
// The scene: its trigger table (+8: 80 entries of 52 bytes: type, id, +0xC shape, +0xD off, +0x18 points) and its objects.
constexpr uint32_t kTriggers = 0x25Cu, kObjects = 0xC0u, kTriggerCount = 80u, kTriggerSize = 52u;

uint8_t *g_rdram = nullptr;
PS2Runtime::RecompiledFunction g_frame = nullptr, g_player = nullptr, g_worldParty = nullptr;
uint32_t g_playerObject = 0u, g_button = 0x0200u; // L3
uint32_t g_sincePlayer = 1000u, g_sinceWorld = 1000u; // game frames
bool g_log = false, g_started = false;
std::filesystem::path g_dataDir;

uint32_t r32(uint32_t a)
{
    uint32_t v;
    std::memcpy(&v, g_rdram + (a & PS2_RAM_MASK), 4u);
    return v;
}
int32_t s16(uint32_t a)
{
    int16_t v;
    std::memcpy(&v, g_rdram + (a & PS2_RAM_MASK), 2u);
    return v;
}
float rf(uint32_t a)
{
    float v;
    std::memcpy(&v, g_rdram + (a & PS2_RAM_MASK), 4u);
    return v;
}
bool pointer(uint32_t a) { return a >= 0x100000u && a < PS2_RAM_SIZE - 0x1000u; }
std::string text(uint32_t a, size_t most)
{
    std::string s;
    for (; pointer(a) && s.size() < most && g_rdram[a & PS2_RAM_MASK] != 0u; ++a)
        s += static_cast<char>(g_rdram[a & PS2_RAM_MASK]);
    return s;
}
std::string trimmed(std::string s)
{
    const size_t a = s.find_first_not_of(" \n\r\t"), b = s.find_last_not_of(" \n\r\t");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1u);
}

std::string mapName(int32_t map)
{
    const uint32_t table = r32(kMapNames);
    if (map >= story_index::kWorld || map < 0)
        return "the world map";
    if (!pointer(table) || map >= static_cast<int32_t>(kMaps))
        return {};
    std::string s = text(r32(table + static_cast<uint32_t>(map) * 20u + 4u), 80u);
    for (size_t at = s.find("  "); at != std::string::npos; at = s.find("  "))
        s.erase(at, 1u);
    return s;
}

uint32_t storyStep()
{
    const uint32_t variables = r32(kVariables);
    return pointer(variables) ? r32(variables + 0x88u * 8u + 4u) : 0u;
}

// ---- The way from a map to a goal: the fewest maps, the world map counting as three.
struct Way
{
    bool found = false;
    std::vector<int32_t> maps;             // from the first stop after here to the goal
    std::vector<story_index::Exit> exits;  // of this map, to the first stop
    uint32_t cost = 0u;
};
Way wayTo(const story_index::Index &index, int32_t from, int32_t to, uint32_t step)
{
    using story_index::worldScript;
    Way way;
    from = worldScript(from);
    to = worldScript(to);
    if (from == to)
        return way.found = true, way;
    std::multimap<int32_t, const story_index::Exit *> out;
    for (const story_index::Exit &e : index.exits)
        if (e.first <= step && step <= e.last)
            out.emplace(e.map, &e);
    std::map<int32_t, std::pair<uint32_t, int32_t>> best{{from, {0u, from}}}; // cost, the map before
    std::priority_queue<std::pair<uint32_t, int32_t>, std::vector<std::pair<uint32_t, int32_t>>, std::greater<>> open;
    open.push({0u, from});
    while (!open.empty())
    {
        const auto [cost, map] = open.top();
        open.pop();
        if (cost > best[map].first)
            continue;
        if (map == to)
            break;
        const auto [a, b] = out.equal_range(map);
        for (auto it = a; it != b; ++it)
        {
            const int32_t next = worldScript(it->second->to);
            const uint32_t c = cost + (next >= story_index::kWorld ? 3u : 1u);
            if (const auto known = best.find(next); known == best.end() || c < known->second.first)
                best[next] = {c, map}, open.push({c, next});
        }
    }
    if (!best.contains(to))
        return way;
    way.found = true;
    way.cost = best[to].first;
    for (int32_t map = to; map != from; map = best[map].second)
        way.maps.insert(way.maps.begin(), map);
    const auto [a, b] = out.equal_range(from);
    for (auto it = a; it != b; ++it)
        if (worldScript(it->second->to) == way.maps.front())
            way.exits.push_back(*it->second);
    return way;
}

// ---- What the story asks for now.
struct Plan
{
    bool made = false;
    uint32_t step = 0u;
    int32_t map = -1;
    std::vector<story_index::Goal> here; // goals on this map
    std::vector<story_index::Exit> exits; // else the ways towards the nearest goal
    std::string label;
};
Plan g_plan;
std::shared_ptr<const Story> g_story;

const story_index::Place *placeOf(const story_index::Index &index, uint32_t id)
{
    for (const story_index::Place &p : index.places)
        if (p.id == id)
            return &p;
    return nullptr;
}

std::vector<Chapter> chapters(uint32_t step)
{
    std::vector<Chapter> out;
    struct Raw
    {
        Chapter chapter;
        bool timed, begun;
    };
    std::vector<Raw> all;
    for (uint32_t i = 0; i < 200u; ++i)
    {
        const uint32_t at = r32(kSynopsis + 4u * i);
        if (at < kSynopsis - 0x2800u || at >= kSynopsis)
            break;
        Raw raw{{trimmed(text(r32(at), 100u)), {}}, r32(at + 4u) == 0x80000058u, false};
        for (uint32_t p = at + 8u; pointer(r32(p)) && (r32(p + 4u) & 0x80000000u) != 0u && p < at + 0x200u; p += 20u)
        {
            const uint32_t first = r32(p + 8u) & 0x7FFFFFFFu;
            const bool begun = !raw.timed || first <= step;
            if (std::string part = trimmed(text(r32(p + 16u), 4000u)); begun && !part.empty())
                raw.chapter.parts.push_back(std::move(part));
            raw.begun = raw.begun || (raw.timed && begun);
        }
        all.push_back(std::move(raw));
    }
    // The chapters without a step of their own (side condition 0x63) count as begun when a later one has.
    bool later = false;
    for (size_t i = all.size(); i-- > 0u;)
    {
        later = later || all[i].begun;
        if ((all[i].timed ? all[i].begun : later) && !all[i].chapter.parts.empty())
            out.insert(out.begin(), std::move(all[i].chapter));
    }
    return out;
}

void plan(uint32_t step, int32_t map)
{
    const story_index::Index *index = story_index::get();
    if (g_plan.step == step && g_plan.map == map && (g_plan.made || !index))
        return;
    auto story = std::make_shared<Story>();
    story->step = step;
    story->map = map;
    story->here = mapName(map);
    story->chapters = chapters(step);
    g_plan = {};
    g_plan.step = step;
    g_plan.map = map;
    g_plan.made = story->known = index != nullptr;
    if (index)
    {
        const auto goals = index->goals.find(step);
        const story_index::Goal *goal = nullptr;
        Way way;
        for (size_t i = 0; goals != index->goals.end() && i < goals->second.size(); ++i)
        {
            const story_index::Goal &g = goals->second[i];
            if (story_index::worldScript(g.map) == story_index::worldScript(map))
                g_plan.here.push_back(g);
            Way w = wayTo(*index, map, g.map, step);
            if (!goal || (w.found && (!way.found || w.cost < way.cost)))
                goal = &g, way = std::move(w);
        }
        // A goal the maps do not lead to (one goes there in a scene, or by air): at least out to the world map.
        if (goal && !way.found && map < story_index::kWorld)
            if (Way w = wayTo(*index, map, story_index::kWorld, step); w.found)
                way = std::move(w);
        if (goal)
        {
            const bool world = goal->map >= story_index::kWorld;
            const story_index::Place *place = world ? placeOf(*index, goal->id) : nullptr;
            const std::string where = place ? place->name : mapName(goal->map);
            const bool arrived = !g_plan.here.empty();
            static const bool markers = switchedOn("TOA_MARKERS"); // else nothing is marked
            if (place)
                story->objective = "Go to " + where;
            else if (world)
                story->objective = "Travel on across the world map";
            else if (goal->trigger == story_index::Talk)
                story->objective = (arrived ? story->here + ": speak with " : "Go to " + where + " and speak with ") + (markers ? "the marked person" : arrived ? "someone here" : "someone there");
            else if (arrived && goal->trigger != story_index::Arrival)
                story->objective = story->here + (markers ? ": go to the marked place" : ": the story goes on somewhere here");
            else
                story->objective = arrived ? story->here + ": the story goes on here" : "Go to " + where;
            for (int32_t m : way.maps)
                if (m >= story_index::kWorld && map >= story_index::kWorld)
                    continue; // another layer of the world map: to the player the same one
                else if (std::string n = m >= story_index::kWorld ? "World map" : mapName(m); !n.empty() && (story->route.empty() || story->route.back() != n))
                    story->route.push_back(std::move(n));
            if (!arrived)
                g_plan.exits = way.exits;
            g_plan.label = arrived ? (place ? where : std::string()) : story->route.empty() ? where : story->route.front();
        }
        if (g_log)
            std::fprintf(stderr, "[guide] map %d step %u: %s (%zu here, %zu ways, %zu stops)\n", map, step, story->objective.c_str(), g_plan.here.size(),
                         g_plan.exits.size(), story->route.size());
    }
    g_story = std::move(story);
}

// ---- Where a trigger is on the map.
struct Point
{
    bool found = false;
    float x = 0.0f, y = 0.0f, z = 0.0f;
};
Point areaAt(uint32_t scene, uint32_t id)
{
    const uint32_t table = r32(scene + kTriggers);
    if (!pointer(table))
        return {};
    for (uint32_t i = 0; i < kTriggerCount; ++i)
    {
        const uint32_t e = table + 8u + i * kTriggerSize;
        if (r32(e) == 0x80808080u || r32(e + 4u) != id)
            continue;
        static constexpr uint32_t kPoints[4] = {2u, 3u, 4u, 1u};
        const uint32_t n = kPoints[g_rdram[(e + 0xCu) & PS2_RAM_MASK] & 3u];
        Point p{true};
        for (uint32_t k = 0; k < n; ++k)
            p.x += s16(e + 0x18u + 6u * k), p.y += s16(e + 0x1Au + 6u * k), p.z += s16(e + 0x1Cu + 6u * k);
        p.x /= n, p.y /= n, p.z /= n;
        p.y += 90.0f;
        return p;
    }
    return {};
}
Point objectAt(uint32_t scene, uint32_t id)
{
    const uint32_t manager = r32(scene + kObjects), list = pointer(manager) ? r32(manager) : 0u;
    uint32_t node = pointer(list) ? r32(list + 4u) : 0u; // {object, order, previous, next}
    for (uint32_t i = 0; pointer(node) && i < 400u; ++i, node = r32(node + 0xCu))
        if (const uint32_t o = r32(node); pointer(o) && r32(o + 0x14u) == id)
            return {true, rf(o + 0x18u), rf(o + 0x1Cu) + 190.0f, rf(o + 0x20u)};
    return {};
}
Point triggerAt(uint32_t scene, uint8_t trigger, uint32_t id)
{
    if (trigger == story_index::Arrival)
        return {};
    const Point a = trigger == story_index::Area ? areaAt(scene, id) : objectAt(scene, id);
    return a.found ? a : trigger == story_index::Area ? objectAt(scene, id) : areaAt(scene, id);
}

// The side quests: the state they depend on, looked at twice a second, and the places of the open ones on this map.
void sides(View &v, uint32_t scene, bool world, float x, float z)
{
    static uint32_t frames = 0u;
    if (frames++ % 30u == 0u)
    {
        quest_journal::State state;
        state.step = storyStep();
        state.map = static_cast<int32_t>(r32(kMap));
        const uint32_t G = r32(kGamePtr), variables = r32(kVariables);
        state.flags.assign(g_rdram + ((G + 0x58u) & PS2_RAM_MASK), g_rdram + ((G + 0x58u) & PS2_RAM_MASK) + 0x260u);
        for (uint32_t i = 0; i < 0x200u; ++i)
            state.variables.push_back(static_cast<int32_t>(r32(variables + 8u * i + 4u)));
        for (uint32_t c = 0; c < 7u; ++c)
            state.titles.push_back(r32(G + 0x690u + c * 0x350u + 0x14u));
        state.recipes = r32(G + 0x2110u);
        state.items.assign(g_rdram + ((G + 0x3DFu) & PS2_RAM_MASK), g_rdram + ((G + 0x3DFu) & PS2_RAM_MASK) + 632u);
        quest_journal::update(state);
    }
    v.sides = quest_journal::get();
    if (!v.sides || (!world && !pointer(scene)))
        return;
    const int32_t map = story_index::worldScript(static_cast<int32_t>(r32(kMap)));
    const story_index::Index *index = story_index::get();
    static int32_t lookedAt = -1;
    static uint32_t since = 0u; // frames on this map: what is on it comes in the first ones
    since = lookedAt == map ? since + 1u : 0u;
    lookedAt = map;
    const bool looked = since == 60u;
    for (size_t i = 0; i < v.sides->size(); ++i)
    {
        const quest_journal::Quest &q = (*v.sides)[i];
        if (q.status != quest_journal::Status::Open)
            continue;
        for (const quest_journal::Where &w : q.where)
        {
            if (w.map != map || w.trigger == story_index::Arrival)
                continue;
            Point p;
            if (!world)
                p = triggerAt(scene, w.trigger, w.id);
            else if (const story_index::Place *place = index ? placeOf(*index, w.id) : nullptr)
                p = {true, place->x, place->y + 900.0f, place->z};
            if (g_log && looked)
                std::fprintf(stderr, "[guide] here: %s %u:%u %s %.0f %.0f %.0f\n", q.text->title, w.trigger, w.id, p.found ? "at" : "not placed", p.x, p.y, p.z);
            if (p.found)
                v.sidesHere.push_back({static_cast<uint16_t>(i), {p.x, p.y, p.z}, std::hypot(p.x - x, p.z - z)});
        }
    }
}

// The places with open side quests inside, for the maps of the world: the way in is the world map's own.
void towns(View &v)
{
    static std::shared_ptr<const quest_journal::List> made;
    static int32_t madeOn = -1;
    static std::vector<View::Town> kept;
    const story_index::Index *index = story_index::get();
    const int32_t map = story_index::worldScript(static_cast<int32_t>(r32(kMap)));
    if (v.sides && index && (v.sides != made || map != madeOn))
    {
        made = v.sides, madeOn = map;
        kept.clear();
        const uint32_t step = storyStep();
        std::map<std::string, std::set<const quest_journal::Quest *>> open; // by area
        for (const quest_journal::Quest &q : *v.sides)
            if (q.status == quest_journal::Status::Open)
                for (const quest_journal::Where &w : q.where)
                    if (w.map >= 0 && w.map < static_cast<int32_t>(index->areas.size()))
                        open[index->areas[w.map]].insert(&q);
        for (const story_index::Exit &e : index->exits)
        {
            if (e.map != map || step < e.first || step > e.last || e.to < 0 || e.to >= static_cast<int32_t>(index->areas.size()))
                continue;
            const auto it = open.find(index->areas[e.to]);
            const story_index::Place *place = it == open.end() ? nullptr : placeOf(*index, e.id);
            if (!place)
                continue;
            kept.push_back({place->x, place->z, static_cast<uint32_t>(it->second.size())});
            if (g_log)
                std::fprintf(stderr, "[guide] on the world map: %s, %zu side quests\n", place->name.c_str(), it->second.size());
            open.erase(it); // one way in is enough
        }
    }
    v.towns = kept;
}

// Where the game's maps of the world are on the screen, whatever their zoom.
void maps(View &v, float x, float z)
{
    const uint32_t pieces = r32(kWorldPtr) + kPieces;
    for (uint32_t i = 0; i < kPieceCount; ++i)
    {
        const uint32_t e = pieces + i * kPieceSize;
        const uint32_t what = g_rdram[(e + 9u) & PS2_RAM_MASK], alpha = g_rdram[(e + 0x3Bu) & PS2_RAM_MASK];
        if ((what != kRoundMap && what != kWholeMap) || g_rdram[(e + 0xBu) & PS2_RAM_MASK] != 1u || alpha == 0u)
            continue;
        View::Map &m = what == kRoundMap ? v.round : v.whole;
        m.alpha = std::min(1.0f, static_cast<float>(alpha) / 128.0f);
        m.x = rf(e + 0x10u), m.y = rf(e + 0x14u);
        // At scale 1 half of the world is 102.4 by 119.5 of the screen; the whole map is the same picture uncut, twice that.
        const float sx = rf(e + 0x60u), sy = rf(e + 0x64u);
        float part = 1.0f; // the zoom: how much of the half the corners leave
        if (what == kRoundMap)
            part = std::abs(rf(e + 0x3Cu) - rf(e + 0x30u)) / 0.5f;
        if (!(part > 0.01f && part < 4.0f))
            part = 1.0f;
        m.perX = 204.8f * sx / kWorldSize / part;
        m.perY = 238.93f * sy / kWorldSize / part;
        if (what == kRoundMap)
            m.worldX = x, m.worldZ = z;
    }
}

void update()
{
    ++g_sincePlayer;
    ++g_sinceWorld;
    const uint32_t G = r32(kGamePtr), mode = pointer(G) ? r32(G + 0x3ACu) & 0xFFu : 0u, step = storyStep();
    View v;
    // Nothing of the story while a side story's memory is lived: its step is of another day (story_memory.cpp).
    const bool told = step >= 1001000u && step < 5000000u && (mode == kModeField || mode == kModeWorld || mode == 8u) && !story_memory::active();
    if (told && !g_started && pointer(r32(kMapNames)))
    {
        g_started = true;
        std::vector<std::string> names(kMaps);
        for (uint32_t i = 0; i < kMaps; ++i)
            names[i] = text(r32(r32(kMapNames) + 20u * i), 32u);
        for (uint32_t i = 0; i < kMaps; ++i)
            g_placeNames.push_back(mapName(static_cast<int32_t>(i)));
        g_namesKnown.store(true, std::memory_order_release);
        story_index::start(g_dataDir / "guide.idx", std::move(names));
    }
    const bool field = mode == kModeField && g_sincePlayer <= 2u, world = mode == kModeWorld && g_sinceWorld <= 2u;
    if (told && (field || world))
    {
        const int32_t map = static_cast<int32_t>(r32(kMap));
        plan(step, map);
        v.roaming = true;
        v.world = world;
        const uint32_t scene = r32(kScenePtr), sys = r32(kSysPtr), camera = pointer(sys) ? r32(sys + 0x74u) : 0u;
        if (pointer(camera))
            for (uint32_t i = 0; i < 16u; ++i)
                v.camera[i] = rf(camera + 0x20u + 4u * i);
        const uint32_t where = world ? r32(kWorldPtr) + kWorldPosition : g_playerObject + 0x18u;
        const float x = rf(where), y = rf(where + 4u), z = rf(where + 8u);
        float nearest = 1e30f;
        const story_index::Index *index = story_index::get();
        auto offer = [&](Mark mark, uint8_t trigger, uint32_t id) {
            Point p;
            if (world)
            {
                if (const story_index::Place *place = index ? placeOf(*index, id) : nullptr)
                    p = {true, place->x, place->y + 900.0f, place->z};
            }
            else if (pointer(scene))
                p = triggerAt(scene, trigger, id);
            const float d = std::hypot(p.x - x, p.z - z);
            if (!p.found || d >= nearest)
                return;
            nearest = d;
            v.mark = mark;
            v.at[0] = p.x, v.at[1] = p.y, v.at[2] = p.z;
            v.distance = d;
        };
        (void)y;
        for (const story_index::Goal &g : g_plan.here)
            offer(g.trigger == story_index::Talk ? Mark::Talk : Mark::Spot, g.trigger, g.id);
        if (g_plan.here.empty())
            for (const story_index::Exit &e : g_plan.exits)
                offer(Mark::Way, e.trigger, e.id);
        v.label = g_plan.label;
        sides(v, scene, world, x, z);
        if (world)
            towns(v), maps(v, x, z);
        const uint32_t pads = r32(kPadsPtr);
        static const bool journal = switchedOn("TOA_JOURNAL"); // off: the button is the game's
        if (journal && pointer(pads) && (r32(pads + 0x40u) & g_button) != 0u)
            g_openJournal.store(true, std::memory_order_release);
    }
    v.story = told ? g_story : nullptr;
    const std::lock_guard<std::mutex> lock(g_mutex);
    g_view = std::move(v);
}

void frame(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    if (ctx->pc == kFrame)
    {
        g_rdram = rdram;
        update();
    }
    g_frame(rdram, ctx, runtime);
}
void player(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    if (ctx->pc == kPlayer)
        g_playerObject = getRegU32(ctx, 4), g_sincePlayer = 0u;
    g_player(rdram, ctx, runtime);
}
void worldParty(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    if (ctx->pc == kWorldParty)
        g_sinceWorld = 0u;
    g_worldParty(rdram, ctx, runtime);
}
} // namespace

void install(PS2Runtime &runtime, std::filesystem::path dataDir)
{
    const char *on = std::getenv("TOA_GUIDE"), *log = std::getenv("TOA_GUIDE_LOG");
    if (on && *on == '0')
        return;
    g_log = log && *log == '1';
    g_dataDir = std::move(dataDir);
    g_frame = runtime.lookupFunction(kFrame);
    g_player = runtime.lookupFunction(kPlayer);
    const uint32_t base = g_ps2RecompiledFunctionTableBase_field;
    PS2Runtime::RecompiledFunction *slot =
        kWorldParty >= base && kWorldParty < g_ps2RecompiledFunctionTableEnd_field ? &g_ps2RecompiledFunctionTable_field[(kWorldParty - base) >> 2] : nullptr;
    const bool ok = g_frame && g_player && slot && *slot && runtime.replaceFunction(kFrame, &frame) && runtime.replaceFunction(kPlayer, &player);
    if (ok)
        g_worldParty = *slot, *slot = &worldParty;
    std::fprintf(stderr, ok ? "[guide] on: markers %s, journal %s\n" : "[guide] functions missing: off\n", switchedOn("TOA_MARKERS") ? "on" : "off", switchedOn("TOA_JOURNAL") ? "on (L3)" : "off");
}
#else
void install(PS2Runtime &, std::filesystem::path) {}
#endif
} // namespace toa::guide
