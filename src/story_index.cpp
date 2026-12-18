#include "story_index.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>
#include <set>
#include <thread>
#include <tuple>
#include <unordered_map>

#include "battle_files.h"

namespace toa::story_index
{
namespace
{
constexpr uint32_t kVersion = 2u;
constexpr int64_t kUnknown = INT64_MIN, kStoryAddress = INT64_MIN + 1;
constexpr uint32_t kStoryVar = 0x88u, kFirstStep = 1001000u;
constexpr uint32_t kChangeMap = 0x403u; // (map, x, y, z, facing); to the world map (8000, entrance, 0, 0, 0)
constexpr uint32_t kChangeWorld = 0x4AEu; // (8002, entrance, ...): to another layer of the world map, as from the Meggiora Highlands
bool leaves(uint32_t op) { return op == kChangeMap || op == kChangeWorld; }

struct Op
{
    uint32_t op, a, b, c;
};

// One map's script. Header: +0x28 functions, +0x30 their table (40 bytes each: +4 arguments, +0x10 offset in the code, +0x14
// instructions, +0x20 trigger, +0x24 the trigger's id), +0x48 the code, +0x50 its end (the strings).
class Script
{
public:
    struct Function
    {
        uint32_t arguments, first, count, trigger, id;
    };
    std::vector<Function> functions;
    std::vector<Op> code;

    bool load(const std::vector<uint8_t> &d)
    {
        auto u32 = [&](size_t at) {
            uint32_t v = 0u;
            if (at + 4u <= d.size())
                std::memcpy(&v, &d[at], 4u);
            return v;
        };
        if (d.size() < 0x60u || std::memcmp(d.data(), "SB7", 3) != 0)
            return false;
        const uint32_t count = u32(0x28u), table = u32(0x30u), begin = u32(0x48u), end = std::min<uint32_t>(u32(0x50u), static_cast<uint32_t>(d.size()));
        if (count > 20000u || begin >= end)
            return false;
        for (uint32_t i = 0; i < count; ++i)
        {
            const size_t f = table + size_t{i} * 40u;
            functions.push_back({u32(f + 4u), u32(f + 0x10u) / 16u, u32(f + 0x14u), u32(f + 0x20u), u32(f + 0x24u)});
        }
        for (uint32_t at = begin; at + 16u <= end; at += 16u)
            code.push_back({u32(at), u32(at + 4u), u32(at + 8u), u32(at + 12u)});
        return true;
    }
};

bool storyPush(const Op &x) { return x.op == 0u && x.a == kStoryVar && x.b == 1u && x.c == 0x22u; }
bool storyAddress(const Op &x) { return x.op == 1u && x.a == kStoryVar && x.b == 1u && x.c == 0x22u; }

struct Effect
{
    bool step;     // sets the story's step (from -> to), else changes the map (to)
    int64_t from, to;
    auto operator<=>(const Effect &) const = default;
};
struct Outcome
{
    std::set<Effect> effects;
    std::set<int64_t> ends; // the step afterwards
};

// Follows a script at a given step. Only comparisons with the step are decided; at any other condition both ways are taken.
class Walker
{
public:
    explicit Walker(const Script &script) : m(script), m_reach(script.functions.size()) {}

    struct Reach
    {
        bool known = false, acts = false;
        std::set<uint32_t> functions;
        std::vector<int64_t> steps; // the steps it names
    };
    const Reach &reach(uint32_t f)
    {
        Reach &r = m_reach[f];
        if (r.known)
            return r;
        r.known = true;
        std::vector<uint32_t> open{f};
        std::set<int64_t> steps;
        while (!open.empty())
        {
            const uint32_t g = open.back();
            open.pop_back();
            if (g >= m.functions.size() || !r.functions.insert(g).second)
                continue;
            const Script::Function &w = m.functions[g];
            for (uint32_t i = w.first; i < w.first + w.count && i < m.code.size(); ++i)
            {
                const Op &x = m.code[i];
                if (x.op == 0x10u)
                    open.push_back(x.c / 40u);
                else if (x.op == 2u && x.a == 1u && x.b >= 1000000u && x.b < 5000000u)
                    steps.insert(x.b);
                else if (leaves(x.op) || storyAddress(x))
                    r.acts = true;
            }
        }
        r.steps.assign(steps.begin(), steps.end());
        return r;
    }

    const Outcome &run(uint32_t f, int64_t step, uint32_t depth = 0u)
    {
        static const Outcome nothing;
        const std::pair<uint32_t, int64_t> key{f, step};
        if (const auto it = m_done.find(key); it != m_done.end())
            return it->second;
        if (f >= m.functions.size() || depth > 40u || !reach(f).acts)
        {
            Outcome &o = m_done[key];
            o.ends.insert(step);
            return o;
        }
        m_done[key].ends.insert(step); // a call back into itself sees this
        Outcome out;
        struct State
        {
            uint32_t pc;
            std::vector<int64_t> stack;
            int64_t step, subject;
            auto operator<=>(const State &) const = default;
        };
        const Script::Function &w = m.functions[f];
        std::vector<State> open{{0u, {}, step, kUnknown}};
        std::set<State> seen;
        while (!open.empty() && seen.size() < 40000u)
        {
            State s = std::move(open.back());
            open.pop_back();
            if (!seen.insert(s).second)
                continue;
            auto pop = [&]() -> int64_t {
                if (s.stack.empty())
                    return kUnknown;
                const int64_t v = s.stack.back();
                s.stack.pop_back();
                return v;
            };
            auto known = [](int64_t v) { return v != kUnknown && v != kStoryAddress; };
            while (true)
            {
                if (s.pc >= w.count || w.first + s.pc >= m.code.size())
                {
                    out.ends.insert(s.step);
                    break;
                }
                const Op &x = m.code[w.first + s.pc++];
                if (x.op == 0u)
                    s.stack.push_back(storyPush(x) ? s.step : kUnknown);
                else if (x.op == 1u)
                    s.stack.push_back(storyAddress(x) ? kStoryAddress : kUnknown);
                else if (x.op == 2u)
                    s.stack.push_back(x.a == 1u ? static_cast<int32_t>(x.b) : kUnknown);
                else if (x.op == 3u)
                    s.stack.clear();
                else if (x.op == 4u) // assignment
                {
                    const int64_t v = pop(), where = pop();
                    if (where == kStoryAddress && known(v))
                    {
                        if (v != s.step)
                            out.effects.insert({true, s.step, v});
                        s.step = v;
                    }
                    s.stack.push_back(v);
                }
                else if (x.op >= 5u && x.op <= 9u)
                    pop(), pop(), s.stack.push_back(kUnknown);
                else if (x.op == 0xAu)
                {
                    const int64_t v = pop();
                    s.stack.push_back(known(v) ? -v : kUnknown);
                }
                else if (x.op == 0xBu) // comparisons as in the interpreter (0x21DE00): 24 ==, 25 !=, 26 >, 27 >=, 28 <, 29 <=
                {
                    const int64_t b = pop(), a = pop();
                    int64_t r = kUnknown;
                    if (known(a) && known(b))
                        switch (x.a)
                        {
                        case 0x24u: r = a == b; break;
                        case 0x25u: r = a != b; break;
                        case 0x26u: r = a > b; break;
                        case 0x27u: r = a >= b; break;
                        case 0x28u: r = a < b; break;
                        case 0x29u: r = a <= b; break;
                        default: break;
                        }
                    s.stack.push_back(r);
                }
                else if (x.op == 0xCu) // return
                {
                    out.ends.insert(s.step);
                    break;
                }
                else if (x.op == 0xDu)
                {
                    s.pc = x.c / 16u;
                    if (!seen.insert(s).second)
                        break;
                }
                else if (x.op == 0xEu || x.op == 0xFu) // jump when false, or when true (b = 1)
                {
                    const int64_t v = pop();
                    if (!known(v))
                    {
                        State other = s;
                        other.pc = x.c / 16u;
                        open.push_back(std::move(other));
                    }
                    else if ((v != 0) == (x.b == 1u))
                        s.pc = x.c / 16u;
                }
                else if (x.op == 0x10u)
                {
                    const uint32_t g = x.c / 40u;
                    for (uint32_t i = 0; g < m.functions.size() && i < m.functions[g].arguments; ++i)
                        pop();
                    const Outcome called = run(g, s.step, depth + 1u);
                    out.effects.insert(called.effects.begin(), called.effects.end());
                    s.stack.push_back(kUnknown);
                    for (auto it = called.ends.begin(); it != called.ends.end(); ++it)
                        if (it != called.ends.begin())
                        {
                            State other = s;
                            other.step = *it;
                            open.push_back(std::move(other));
                        }
                    if (!called.ends.empty())
                        s.step = *called.ends.begin();
                }
                else if (x.op == 0x12u) // a switch: its subject, the cases, the end
                    s.subject = pop();
                else if (x.op == 0x13u)
                    s.subject = kUnknown;
                else if (x.op == 0x14u)
                {
                    const int64_t v = pop();
                    s.stack.push_back(known(v) && known(s.subject) ? int64_t{v == s.subject} : kUnknown);
                }
                else if (x.op == 0x15u)
                {
                    const int64_t b = pop(), a = pop();
                    s.stack.push_back(known(a) && known(b) && known(s.subject) ? int64_t{a <= s.subject && s.subject <= b} : kUnknown);
                }
                else if (x.op >= 0x3EDu) // a command of the game
                {
                    std::vector<int64_t> arguments(std::min<uint32_t>(x.a, 32u), kUnknown);
                    for (size_t i = arguments.size(); i-- > 0u;)
                        arguments[i] = pop();
                    if (leaves(x.op) && !arguments.empty() && known(arguments[0]))
                        out.effects.insert({false, 0, arguments[0]});
                    s.stack.push_back(kUnknown);
                }
                else if (x.op != 0x16u)
                    s.stack.push_back(kUnknown);
                if (s.stack.size() > 12u)
                    s.stack.erase(s.stack.begin(), s.stack.end() - 12);
            }
        }
        if (out.ends.empty())
            out.ends.insert(step);
        return m_done[key] = std::move(out);
    }

private:
    const Script &m;
    std::vector<Reach> m_reach;
    std::map<std::pair<uint32_t, int64_t>, Outcome> m_done;
};

std::atomic<const Index *> g_index{nullptr};

// The map package (SLZ) holds a table (FPS2: +4 entries, +0x38 {offset, size, extension}); the script is its "sb7".
bool scriptOf(const std::string &package, Script &out)
{
    std::vector<uint8_t> packed, data;
    if (!battle_files::readFrom("TO7MAP.CVM", package + ".PKB", packed) || !battle_files::unpack(packed, data) || data.size() < 0x40u ||
        std::memcmp(data.data(), "FPS2", 4) != 0)
        return false;
    uint32_t count = 0u;
    std::memcpy(&count, &data[4], 4u);
    for (uint32_t i = 0; i < count && 0x38u + (i + 1u) * 12u <= data.size(); ++i)
    {
        uint32_t at = 0u, size = 0u;
        std::memcpy(&at, &data[0x38u + i * 12u], 4u);
        std::memcpy(&size, &data[0x3Cu + i * 12u], 4u);
        if (std::memcmp(&data[0x40u + i * 12u], "sb7", 3) == 0 && size != 0u && at < data.size() && size <= data.size() - at)
            return out.load(std::vector<uint8_t>(data.begin() + at, data.begin() + at + size));
    }
    return false;
}

struct Sets // everything that sets a step, with how often it would
{
    Goal goal;
    uint32_t step;
};

void walk(int32_t map, const Script &script, const std::vector<uint32_t> &steps, std::vector<Sets> &sets, std::vector<Exit> &exits)
{
    Walker walker(script);
    std::set<uint32_t> inner;
    for (uint32_t i = 0; i < script.functions.size(); ++i)
        if (script.functions[i].trigger != 0u)
            inner.insert(walker.reach(i).functions.begin(), walker.reach(i).functions.end());
    for (uint32_t i = 0; i < script.functions.size(); ++i)
    {
        const Script::Function &f = script.functions[i];
        // Without a trigger: what runs when the map is entered. Not what others call, nor what the engine calls with arguments.
        if ((f.trigger == 0u && (inner.contains(i) || f.arguments != 0u)) || f.trigger > 3u || !walker.reach(i).acts)
            continue;
        const std::vector<int64_t> &named = walker.reach(i).steps;
        std::map<std::pair<size_t, bool>, std::set<Effect>> cells; // between two named steps nothing changes
        std::vector<std::set<Effect>> at(steps.size());
        std::set<int64_t> targets;
        bool always = true;
        for (size_t k = 0; k < steps.size(); ++k)
        {
            const size_t cell = std::lower_bound(named.begin(), named.end(), steps[k]) - named.begin();
            const std::pair<size_t, bool> key{cell, cell < named.size() && named[cell] == steps[k]};
            const auto it = cells.find(key);
            at[k] = it != cells.end() && std::none_of(it->second.begin(), it->second.end(), [](const Effect &e) { return e.step; })
                        ? it->second
                        : walker.run(i, steps[k]).effects;
            cells[key] = at[k];
            bool any = false;
            for (const Effect &e : at[k])
                if (e.step)
                    any = true, targets.insert(e.to);
            always = always && any;
        }
        always = always && targets.size() == 1u; // sets one step whatever the story says: not how it goes on
        std::map<int64_t, std::pair<uint32_t, uint32_t>> ways;
        for (size_t k = 0; k < steps.size(); ++k)
            for (const Effect &e : at[k])
                if (e.step && !always && e.from == steps[k] && e.to > e.from)
                    sets.push_back({{map, static_cast<uint8_t>(f.trigger), static_cast<uint16_t>(f.id), static_cast<uint32_t>(e.to)}, steps[k]});
                else if (!e.step)
                    ways.emplace(e.to, std::pair{steps[k], steps[k]}).first->second.second = steps[k];
        if (f.trigger != 0u)
            for (const auto &[to, range] : ways)
                exits.push_back({map, static_cast<uint8_t>(f.trigger), static_cast<uint16_t>(f.id), static_cast<int32_t>(to), range.first, range.second});
    }
}

void places(std::vector<Place> &out) // FD_COLI_DATA.CB7: 212 bytes an entrance, name +0, id +0x80, position +0x8C
{
    std::vector<uint8_t> d;
    if (!battle_files::readFrom("TO7FIELD.CVM", "FD_COLI_DATA.CB7", d))
        return;
    for (size_t at = 0; at + 212u <= d.size(); at += 212u)
    {
        Place p;
        uint32_t id = 0u;
        std::memcpy(&id, &d[at + 0x80u], 4u);
        std::memcpy(&p.x, &d[at + 0x8Cu], 4u);
        std::memcpy(&p.y, &d[at + 0x90u], 4u);
        std::memcpy(&p.z, &d[at + 0x94u], 4u);
        p.id = static_cast<uint16_t>(id);
        const char *name = reinterpret_cast<const char *>(&d[at]);
        p.name.assign(name, strnlen(name, 0x40u));
        if (id != 0u && id < 0x4000u)
            out.push_back(std::move(p));
    }
}

void make(const std::vector<std::string> &names, Index &index)
{
    std::map<int32_t, Script> scripts;
    auto upper = [](std::string s) {
        for (char &c : s)
            c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        return s;
    };
    for (size_t i = 30; i < names.size(); ++i)
        if (Script s; !names[i].empty() && scriptOf(upper(names[i]), s))
            scripts.emplace(static_cast<int32_t>(i), std::move(s));
    static constexpr std::pair<const char *, int32_t> kFields[] = {{"FIELD00.SB7", 8000}, {"FIELD01.SB7", 8002}, {"FIELD02.SB7", 8003}, {"FIELD03.SB7", 8004}};
    for (const auto &[file, map] : kFields)
    {
        std::vector<uint8_t> d;
        if (Script s; battle_files::readFrom("TO7ROOT.CVM", file, d) && s.load(d))
            scripts.emplace(map, std::move(s));
    }
    std::set<uint32_t> all;
    std::map<uint32_t, std::set<int32_t>> setters;
    for (const auto &[map, s] : scripts)
        for (size_t i = 0; i + 2u < s.code.size(); ++i)
            if (storyAddress(s.code[i]) && s.code[i + 1].op == 2u && s.code[i + 2].op == 4u && s.code[i + 1].b >= kFirstStep && s.code[i + 1].b < 5000000u)
            {
                all.insert(s.code[i + 1].b);
                setters[s.code[i + 1].b].insert(map);
            }
    const std::vector<uint32_t> steps(all.begin(), all.end());
    std::vector<Sets> sets;
    for (const auto &[map, s] : scripts)
        walk(map, s, steps, sets, index.exits);
    // The way on from a step: the smallest one reached from it. A scene that would play over many steps is only the way on when
    // nothing nearer is; else the place that sets the next step (its scene follows by itself, after a battle or another scene).
    std::map<std::tuple<int32_t, uint8_t, uint16_t, uint32_t>, uint32_t> width;
    auto key = [](const Goal &g) { return std::tuple{g.map, g.trigger, g.id, g.next}; };
    for (const Sets &s : sets)
        ++width[key(s.goal)];
    std::map<uint32_t, std::vector<Goal>> by;
    for (const Sets &s : sets)
        by[s.step].push_back(s.goal);
    for (size_t k = 0; k < steps.size(); ++k)
    {
        std::vector<Goal> &from = by[steps[k]], &to = index.goals[steps[k]];
        uint32_t next = UINT32_MAX;
        bool narrow = false;
        for (const Goal &g : from)
            next = std::min(next, g.next);
        for (const Goal &g : from)
            narrow = narrow || (g.next == next && width[key(g)] <= 12u);
        if (next != UINT32_MAX && (narrow || k + 1u >= steps.size() || steps[k + 1u] >= next))
        {
            for (const Goal &g : from)
                if (g.next == next && std::find(to.begin(), to.end(), g) == to.end())
                    to.push_back(g);
        }
        else if (k + 1u < steps.size())
            for (int32_t map : setters[steps[k + 1u]])
                if (map != 649) // the stage of scripted battles
                    to.push_back({map, Arrival, 0u, steps[k + 1u]});
    }
    places(index.places);
}

template <typename T> void put(std::ofstream &f, const T &v) { f.write(reinterpret_cast<const char *>(&v), sizeof v); }
template <typename T> bool take(std::ifstream &f, T &v) { return static_cast<bool>(f.read(reinterpret_cast<char *>(&v), sizeof v)); }

void save(const std::filesystem::path &path, const Index &index)
{
    const std::filesystem::path partial = path.string() + ".tmp";
    {
        std::ofstream f(partial, std::ios::binary);
        put(f, kVersion);
        put(f, static_cast<uint32_t>(index.goals.size()));
        for (const auto &[step, goals] : index.goals)
        {
            put(f, step);
            put(f, static_cast<uint32_t>(goals.size()));
            for (const Goal &g : goals)
                put(f, g.map), put(f, g.trigger), put(f, g.id), put(f, g.next);
        }
        put(f, static_cast<uint32_t>(index.exits.size()));
        for (const Exit &e : index.exits)
            put(f, e.map), put(f, e.trigger), put(f, e.id), put(f, e.to), put(f, e.first), put(f, e.last);
        put(f, static_cast<uint32_t>(index.places.size()));
        for (const Place &p : index.places)
        {
            put(f, p.id), put(f, p.x), put(f, p.y), put(f, p.z);
            put(f, static_cast<uint32_t>(p.name.size()));
            f.write(p.name.data(), static_cast<std::streamsize>(p.name.size()));
        }
        put(f, kVersion);
        if (!f)
            return;
    }
    std::error_code error;
    std::filesystem::rename(partial, path, error);
}

bool load(const std::filesystem::path &path, Index &index)
{
    std::ifstream f(path, std::ios::binary);
    uint32_t version = 0u, n = 0u, m = 0u;
    if (!f || !take(f, version) || version != kVersion || !take(f, n) || n > 10000u)
        return false;
    for (uint32_t i = 0; i < n; ++i)
    {
        uint32_t step = 0u;
        if (!take(f, step) || !take(f, m) || m > 10000u)
            return false;
        std::vector<Goal> &goals = index.goals[step];
        goals.resize(m);
        for (Goal &g : goals)
            take(f, g.map), take(f, g.trigger), take(f, g.id), take(f, g.next);
    }
    if (!take(f, n) || n > 100000u)
        return false;
    index.exits.resize(n);
    for (Exit &e : index.exits)
        take(f, e.map), take(f, e.trigger), take(f, e.id), take(f, e.to), take(f, e.first), take(f, e.last);
    if (!take(f, n) || n > 10000u)
        return false;
    index.places.resize(n);
    for (Place &p : index.places)
    {
        if (!take(f, p.id) || !take(f, p.x) || !take(f, p.y) || !take(f, p.z) || !take(f, m) || m > 1000u)
            return false;
        p.name.resize(m);
        f.read(p.name.data(), m);
    }
    return take(f, version) && version == kVersion;
}
} // namespace

int32_t worldScript(int32_t map) { return map == 8001 ? 8000 : map; }

void start(std::filesystem::path cache, std::vector<std::string> names)
{
    std::thread([cache = std::move(cache), names = std::move(names)] {
        auto index = std::make_unique<Index>();
        const auto begin = std::chrono::steady_clock::now();
        const bool kept = load(cache, *index);
        if (!kept)
        {
            *index = {};
            make(names, *index);
            if (index->goals.empty())
            {
                std::fprintf(stderr, "[guide] the story's scripts could not be read: no markers\n");
                return;
            }
            save(cache, *index);
        }
        std::fprintf(stderr, "[guide] index %s in %.1f s: %zu steps, %zu ways between maps, %zu places\n", kept ? "read" : "made",
                     std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count(), index->goals.size(), index->exits.size(),
                     index->places.size());
        g_index.store(index.release(), std::memory_order_release); // for the rest of the run
    }).detach();
}

const Index *get() { return g_index.load(std::memory_order_acquire); }
} // namespace toa::story_index
