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
#include "quest_journal.h"

namespace toa::story_index
{
namespace
{
constexpr uint32_t kVersion = 10u;
constexpr int64_t kUnknown = INT64_MIN, kStoryAddress = INT64_MIN + 1;
constexpr uint32_t kStoryVar = 0x88u, kFirstStep = 1001000u;
constexpr uint32_t kChangeMap = 0x403u; // (map, x, y, z, facing); to the world map (8000, entrance, 0, 0, 0)
constexpr uint32_t kChangeWorld = 0x4AEu; // (8002, entrance, ...): to another layer of the world map, as from the Meggiora Highlands
constexpr uint32_t kFieldCommand = 0x4B9u; // the world map's own command; (1, 8002, entrance, ...): to another layer, as into the Meggiora Highlands
bool layer(int64_t v) { return v >= kWorld && v <= 8004; }
bool leaves(uint32_t op) { return op == kChangeMap || op == kChangeWorld; }

// One map's script. Header: +0x28 functions, +0x30 their table (40 bytes each: +0 not 0 for the map's main function, +4 arguments, +0x10 offset in the code, +0x14
// instructions, +0x20 trigger, +0x24 the trigger's id), +0x48 the code, +0x50 its end (the strings).
class Script
{
public:
    struct Function
    {
        uint32_t main, arguments, first, count, trigger, id;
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
            functions.push_back({u32(f), u32(f + 4u), u32(f + 0x10u) / 16u, u32(f + 0x14u), u32(f + 0x20u), u32(f + 0x24u)});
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
                else if (x.op == 2u && x.a == 1u && x.b == 1u && i + 1u < w.first + w.count && i + 1u < m.code.size() && m.code[i + 1u].op == 2u &&
                         m.code[i + 1u].a == 1u && layer(m.code[i + 1u].b)) // kFieldCommand's beginning
                    r.acts = true;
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
                else if (x.op == 0xBu) // comparisons as in the interpreter (0x21DE00): 24 ==, 25 !=, 26 <, 27 <=, 28 >, 29 >=
                {
                    const int64_t b = pop(), a = pop();
                    int64_t r = kUnknown;
                    if (known(a) && known(b))
                        switch (x.a)
                        {
                        case 0x24u: r = a == b; break;
                        case 0x25u: r = a != b; break;
                        case 0x26u: r = a < b; break;
                        case 0x27u: r = a <= b; break;
                        case 0x28u: r = a > b; break;
                        case 0x29u: r = a >= b; break;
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
                else if (x.op == 0xEu || x.op == 0xFu) // jump when false, when true; b = 1 (a chain of "and", "or") leaves the value for the next
                {
                    const int64_t v = pop();
                    auto jump = [&](State &to) {
                        to.pc = x.c / 16u;
                        if (x.b == 1u)
                            to.stack.push_back(x.op == 0xFu);
                    };
                    if (!known(v))
                    {
                        State other = s;
                        jump(other);
                        open.push_back(std::move(other));
                    }
                    else if ((v != 0) == (x.op == 0xFu))
                        jump(s);
                }
                else if (x.op == 0x21u) // not
                {
                    const int64_t v = pop();
                    s.stack.push_back(known(v) ? int64_t{v == 0} : kUnknown);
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
                    else if (x.op == kFieldCommand && arguments.size() > 2u && arguments[0] == 1 && layer(arguments[1]))
                        out.effects.insert({false, 0, arguments[1]});
                    s.stack.push_back(kUnknown);
                }
                else if (x.op != 0x16u)
                    s.stack.push_back(kUnknown);
                if (s.stack.size() > 16u) // the longest command takes 13
                    s.stack.erase(s.stack.begin(), s.stack.end() - 16);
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

constexpr int32_t kBattleMap = 649; // the stage of the story's scripted battles

struct Sets // everything that sets a step, with how often it would
{
    Goal goal;
    uint32_t step;
    bool sure; // by a trigger or on entering the map; else by a function the engine calls in some other way
};

void walk(int32_t map, const Script &script, const std::vector<uint32_t> &steps, std::vector<Sets> &sets, std::vector<Exit> &exits)
{
    Walker walker(script);
    std::set<uint32_t> inner;
    for (uint32_t i = 0; i < script.functions.size(); ++i)
        if (script.functions[i].trigger != 0u || script.functions[i].main != 0u)
            inner.insert(walker.reach(i).functions.begin(), walker.reach(i).functions.end());
    for (uint32_t i = 0; i < script.functions.size(); ++i)
    {
        const Script::Function &f = script.functions[i];
        // Without a trigger: the map's main function, run when it is entered, and what nothing calls (the engine may).
        if ((f.trigger == 0u && f.main == 0u && (inner.contains(i) || f.arguments != 0u)) || f.trigger > 3u || !walker.reach(i).acts)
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
                    sets.push_back({{map, static_cast<uint8_t>(f.trigger), static_cast<uint16_t>(f.id), static_cast<uint32_t>(e.to)}, steps[k], f.trigger != 0u || f.main != 0u});
                else if (!e.step)
                    ways.emplace(e.to, std::pair{steps[k], steps[k]}).first->second.second = steps[k];
        for (const auto &[to, range] : ways)
            if (f.trigger != 0u || (f.main != 0u && to == kBattleMap)) // a map that leads on by itself is no way, but one to a battle is a goal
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

// ---- The side quests' events.
// Commands that put something on the map, its id first: a character; areas of several shapes.
bool places(uint32_t op) { return op == 0x419u || (op >= 0x3EDu && op <= 0x3F0u) || op == 0x4B9u; }
constexpr uint32_t kSetFlag = 0x40Bu, kTestFlag = 0x40Du, kEventsOn = 1000u; // flag 1000: scenes on arrival are on
constexpr uint32_t kFirstQuestFlag = 100u;

void sideEvents(const std::map<int32_t, Script> &scripts, Index &index)
{
    const std::vector<quest_journal::Text> &rows = quest_journal::table();
    struct Found
    {
        Event event;
        std::set<uint32_t> functions;
    };
    std::vector<Found> all;
    for (const auto &[map, script] : scripts)
    {
        Walker walker(script);
        std::set<uint32_t> entered; // what runs when the map is entered
        for (uint32_t i = 0; i < script.functions.size(); ++i)
            if (script.functions[i].main != 0u)
                entered.insert(walker.reach(i).functions.begin(), walker.reach(i).functions.end());
        for (uint32_t i = 0; i < script.functions.size(); ++i)
        {
            const Script::Function &f = script.functions[i];
            if (f.trigger > 3u || (f.trigger == 0u && !entered.contains(i)))
                continue;
            Found found;
            found.event = {map, static_cast<uint8_t>(f.trigger), static_cast<uint16_t>(f.id), i, {}, {}, {}, {}, 0u, {}};
            found.functions = walker.reach(i).functions;
            std::set<uint16_t> rewards, sets, asks;
            std::set<uint32_t> steps;
            bool arrival = false;
            for (uint32_t g : found.functions)
                for (uint32_t k = script.functions[g].first, n = k + script.functions[g].count; k < n && k < script.code.size(); ++k)
                {
                    const Op &x = script.code[k];
                    const bool constant = k > 0u && script.code[k - 1u].op == 2u && script.code[k - 1u].a == 1u;
                    const uint32_t value = constant ? script.code[k - 1u].b : 0u;
                    if (x.op == 0x10u)
                    {
                        const uint32_t to = x.c / 40u, count = to < script.functions.size() ? script.functions[to].arguments : 0u;
                        if (count == 0u || count > k || to > 130u)
                            continue;
                        const Op &a = script.code[k - count], *b = count > 1u ? &script.code[k - count + 1u] : nullptr;
                        for (size_t r = 0; r < rows.size(); ++r)
                            if (rows[r].function == to && a.op == 2u && a.a == 1u && a.b == rows[r].a && (rows[r].b == 0u || (b && b->op == 2u && b->b == rows[r].b)))
                                rewards.insert(static_cast<uint16_t>(r));
                    }
                    else if (x.op == kTestFlag && constant)
                    {
                        arrival = arrival || (g == i && value == kEventsOn);
                        if (value >= kFirstQuestFlag && value != kEventsOn && value < 5000u)
                            asks.insert(static_cast<uint16_t>(value));
                    }
                    else if (x.op == kSetFlag && constant && value >= kFirstQuestFlag && value < 5000u)
                        sets.insert(static_cast<uint16_t>(value));
                    else if (x.op == 2u && x.a == 1u && x.b >= kFirstStep && x.b < 5000000u)
                        steps.insert(x.b);
                }
            if (f.trigger == 0u && !arrival)
                continue;
            found.event.rewards.assign(rewards.begin(), rewards.end());
            found.event.sets.assign(sets.begin(), sets.end());
            found.event.asks.assign(asks.begin(), asks.end());
            found.event.steps.assign(steps.begin(), steps.end());
            if (!rewards.empty() || !sets.empty())
                all.push_back(std::move(found));
        }
    }
    // The events with a reward, then, twice, those that set the flags the kept ones ask for.
    std::map<uint16_t, std::vector<size_t>> setters;
    for (size_t i = 0; i < all.size(); ++i)
        for (uint16_t f : all[i].event.sets)
            setters[f].push_back(i);
    std::vector<uint8_t> keep(all.size(), 0u);
    for (size_t i = 0; i < all.size(); ++i)
        keep[i] = !all[i].event.rewards.empty();
    for (int round = 0; round < 2; ++round)
    {
        std::set<uint16_t> asked;
        for (size_t i = 0; i < all.size(); ++i)
            if (keep[i])
                asked.insert(all[i].event.asks.begin(), all[i].event.asks.end());
        for (uint16_t f : asked)
            if (const auto it = setters.find(f); it != setters.end() && it->second.size() <= 12u)
                for (size_t i : it->second)
                    keep[i] = 1u;
    }
    std::map<int32_t, Walker> walkers;
    for (size_t i = 0; i < all.size(); ++i)
    {
        if (!keep[i])
            continue;
        const Script &script = scripts.at(all[i].event.map);
        auto &code = index.code[all[i].event.map];
        Event &event = all[i].event;
        if (event.trigger == Talk || event.trigger == Area)
        {
            // Who puts it there: the functions with such a command for this id, and those on the way to them from the main one.
            std::set<uint32_t> direct;
            for (uint32_t g = 0; g < script.functions.size(); ++g)
            {
                const Script::Function &f = script.functions[g];
                uint32_t statement = f.first;
                for (uint32_t k = f.first; k < f.first + f.count && k < script.code.size(); ++k)
                    if (const Op &x = script.code[k]; x.op == 3u || (x.op >= 0xCu && x.op <= 0xFu))
                        statement = k + 1u;
                    else if (places(x.op) && script.code[statement].op == 2u && script.code[statement].a == 1u && script.code[statement].b == event.id)
                        direct.insert(g);
            }
            auto walker = walkers.find(event.map);
            if (walker == walkers.end())
                walker = walkers.emplace(event.map, Walker(script)).first;
            for (uint32_t g = 0; g < script.functions.size() && event.placers.empty(); ++g)
            {
                if (script.functions[g].main == 0u)
                    continue;
                std::set<uint32_t> on;
                for (uint32_t h : walker->second.reach(g).functions)
                    if (h < script.functions.size())
                        if (const auto &r = walker->second.reach(h).functions; std::any_of(direct.begin(), direct.end(), [&](uint32_t d) { return r.contains(d); }))
                            on.insert(h);
                if (on.empty())
                    continue;
                event.main = g;
                event.placers.assign(on.begin(), on.end());
                std::set<uint16_t> asks(event.asks.begin(), event.asks.end());
                std::set<uint32_t> named(event.steps.begin(), event.steps.end());
                for (uint32_t h : on)
                    for (uint32_t k = script.functions[h].first; k < script.functions[h].first + script.functions[h].count && k < script.code.size(); ++k)
                    {
                        const Op &x = script.code[k];
                        if (x.op == 2u && x.a == 1u && x.b >= kFirstStep && x.b < 5000000u)
                            named.insert(x.b);
                        if (x.op == kTestFlag && k > 0u && script.code[k - 1u].op == 2u && script.code[k - 1u].b >= kFirstQuestFlag && script.code[k - 1u].b < 5000u &&
                            script.code[k - 1u].b != kEventsOn)
                            asks.insert(static_cast<uint16_t>(script.code[k - 1u].b));
                    }
                event.asks.assign(asks.begin(), asks.end());
                event.steps.assign(named.begin(), named.end());
                all[i].functions.insert(on.begin(), on.end());
            }
        }
        for (uint32_t g : all[i].functions)
            if (g < script.functions.size() && !code.contains(g))
            {
                const Script::Function &f = script.functions[g];
                Function &to = code[g];
                to.arguments = f.arguments;
                if (f.first < script.code.size())
                    to.code.assign(script.code.begin() + f.first, script.code.begin() + std::min<size_t>(f.first + f.count, script.code.size()));
            }
        index.events.push_back(std::move(all[i].event));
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
    std::map<uint32_t, std::vector<Goal>> by, unsure;
    for (const Sets &s : sets)
        (s.sure ? by : unsure)[s.step].push_back(s.goal);
    for (const auto &[step, goals] : unsure) // only when they lead to a nearer step
        for (const Goal &g : goals)
            if (std::none_of(by[step].begin(), by[step].end(), [&](const Goal &o) { return o.next <= g.next && width[key(o)] <= 12u; }))
                by[step].push_back(g);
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
                if (map != kBattleMap)
                    to.push_back({map, Arrival, 0u, steps[k + 1u]});
    }
    // A step set by a scripted battle: the goal is where the battle begins.
    for (auto &[step, goals] : index.goals)
        for (size_t i = 0; i < goals.size(); ++i)
            if (goals[i].map == kBattleMap)
            {
                const uint32_t next = goals[i].next;
                std::vector<Goal> from;
                for (const Exit &e : index.exits)
                    if (e.to == kBattleMap && e.first <= step && step <= e.last && e.last - e.first < 1000u)
                        from.push_back({e.map, e.trigger, e.id, next});
                if (!from.empty())
                    goals.erase(goals.begin() + static_cast<ptrdiff_t>(i)), goals.insert(goals.end(), from.begin(), from.end());
                break;
            }
    std::erase_if(index.exits, [](const Exit &e) { return e.trigger == Arrival; });
    places(index.places);
    index.steps = steps;
    sideEvents(scripts, index);
}

uint32_t tableMark() // changes with the side quests' table
{
    uint32_t h = 2166136261u;
    for (const quest_journal::Text &t : quest_journal::table())
        for (uint32_t v : {t.function, t.a, t.b})
            h = (h ^ v) * 16777619u;
    return h;
}

template <typename T> void put(std::ofstream &f, const T &v) { f.write(reinterpret_cast<const char *>(&v), sizeof v); }
template <typename T> bool take(std::ifstream &f, T &v) { return static_cast<bool>(f.read(reinterpret_cast<char *>(&v), sizeof v)); }
template <typename T> void putAll(std::ofstream &f, const std::vector<T> &v)
{
    put(f, static_cast<uint32_t>(v.size()));
    f.write(reinterpret_cast<const char *>(v.data()), static_cast<std::streamsize>(v.size() * sizeof(T)));
}
template <typename T> bool takeAll(std::ifstream &f, std::vector<T> &v)
{
    uint32_t n = 0u;
    if (!take(f, n) || n > 1000000u)
        return false;
    v.resize(n);
    return static_cast<bool>(f.read(reinterpret_cast<char *>(v.data()), static_cast<std::streamsize>(n * sizeof(T))));
}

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
        putAll(f, index.steps);
        put(f, tableMark()); // the events name its rows
        put(f, static_cast<uint32_t>(index.events.size()));
        for (const Event &e : index.events)
        {
            put(f, e.map), put(f, e.trigger), put(f, e.id), put(f, e.function);
            putAll(f, e.rewards), putAll(f, e.sets), putAll(f, e.asks), putAll(f, e.steps);
            put(f, e.main), putAll(f, e.placers);
        }
        put(f, static_cast<uint32_t>(index.code.size()));
        for (const auto &[map, functions] : index.code)
        {
            put(f, map);
            put(f, static_cast<uint32_t>(functions.size()));
            for (const auto &[number, function] : functions)
                put(f, number), put(f, function.arguments), putAll(f, function.code);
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
    if (!takeAll(f, index.steps) || !take(f, n) || n != tableMark() || !take(f, n) || n > 100000u)
        return false;
    index.events.resize(n);
    for (Event &e : index.events)
        if (!take(f, e.map) || !take(f, e.trigger) || !take(f, e.id) || !take(f, e.function) || !takeAll(f, e.rewards) || !takeAll(f, e.sets) ||
            !takeAll(f, e.asks) || !takeAll(f, e.steps) || !take(f, e.main) || !takeAll(f, e.placers))
            return false;
    if (!take(f, n) || n > 1000u)
        return false;
    for (uint32_t i = 0; i < n; ++i)
    {
        int32_t map = 0;
        if (!take(f, map) || !take(f, m) || m > 20000u)
            return false;
        for (uint32_t k = 0; k < m; ++k)
        {
            uint32_t number = 0u;
            if (!take(f, number))
                return false;
            Function &function = index.code[map][number];
            if (!take(f, function.arguments) || !takeAll(f, function.code))
                return false;
        }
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
        std::fprintf(stderr, "[guide] index %s in %.1f s: %zu steps, %zu ways between maps, %zu places, %zu side events\n", kept ? "read" : "made",
                     std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count(), index->goals.size(), index->exits.size(),
                     index->places.size(), index->events.size());
        for (const std::string &name : names)
            index->areas.push_back(name.substr(0, 3));
        g_index.store(index.release(), std::memory_order_release); // for the rest of the run
    }).detach();
}

const Index *get() { return g_index.load(std::memory_order_acquire); }
} // namespace toa::story_index
