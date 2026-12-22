#include "side_quests.h"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <thread>
#include <tuple>
#include <unordered_map>

#include "asch_story.h"
#include "feature_switch.h"
#include "legretta_story.h"
#include "mirror_quest.h"
#include "story_index.h"

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace toa::side_quests
{
const std::vector<Text> &table()
{
    static const std::vector<Text> rows = {
#include "side_quests.inc"
    };
    return rows;
}

namespace
{
using story_index::Event;
using story_index::Function;
using story_index::Index;
using story_index::Op;

constexpr int64_t kUnknown = INT64_MIN, kAddress = INT64_MIN + 1, kKnown = INT64_MIN + 0x100000; // an address: kAddress + variable
constexpr uint32_t kStory = 0x88u, kTitleGiven = 0x448u, kSetFlag = 0x40Bu, kClearFlag = 0x40Cu, kTestFlag = 0x40Du, kRecipeKnown = 0x4B2u, kEventsOn = 1000u;
constexpr uint32_t kTitle = 75u, kRecipe = 126u;
constexpr uint32_t kBudget = 400000u; // operations followed for one event
constexpr uint32_t kGiving[] = {58u, 62u, 66u, 75u, 85u, 126u}; // the scripts' library: a window says what was got, then it is given

enum : uint8_t { Off = 0u, On = 1u, Either = 2u };
using Assumed = std::map<uint16_t, uint8_t>; // flags taken as Off, On or Either, whatever the game has
constexpr uint16_t kVariables = 0u; // in Assumed: Either for every variable but the story's step (a game within the game keeps its state there)

struct Outcome
{
    std::set<uint16_t> rewards, sets;
    bool placed = false; // the wanted character or area was put on the map
};

// Follows one function as story_index's walker does, with the game's state: what that cannot tell (an answer, money, who is in
// the party) is followed both ways.
class Run
{
public:
    // only: no other function is followed (none given: all); wanted: see Outcome::placed.
    Run(const std::map<uint32_t, Function> &code, const State &state, uint32_t step, const Assumed &assumed, const std::vector<uint32_t> *only = nullptr,
        int64_t wanted = kUnknown)
        : m_code(code), m_state(state), m_step(step), m_assumed(assumed), m_only(only), m_wanted(wanted)
    {
    }
    Outcome outcome;
    void start(uint32_t f) { call(f, {}, {}, 0u); }

private:
    using Local = std::map<uint32_t, int64_t>; // what the script itself changed: variables, flags (+ 0x10000)
    using Key = std::tuple<uint32_t, std::vector<int64_t>, Local>;

    int64_t flag(uint32_t f, const Local &local) const
    {
        if (const auto it = local.find(f + 0x10000u); it != local.end())
            return it->second;
        if (f == kEventsOn)
            return 1;
        if (const auto it = m_assumed.find(static_cast<uint16_t>(f)); f != kVariables && it != m_assumed.end())
            return it->second == Either ? kUnknown : it->second;
        return f / 8u < m_state.flags.size() && ((m_state.flags[f / 8u] >> (f % 8u)) & 1u) != 0u;
    }

    std::set<Local> call(uint32_t f, const std::vector<int64_t> &arguments, const Local &before, uint32_t depth)
    {
        const Key key{f, arguments, before};
        if (const auto it = m_done.find(key); it != m_done.end())
            return it->second;
        const auto found = m_code.find(f);
        if (found == m_code.end() || depth > 14u || m_steps > kBudget || (m_only && !std::binary_search(m_only->begin(), m_only->end(), f)))
            return {before};
        m_done[key] = {before}; // a call back into itself sees this
        const std::vector<Op> &code = found->second.code;
        struct At
        {
            uint32_t pc;
            std::vector<int64_t> stack;
            Local local;
            int64_t subject;
            auto operator<=>(const At &) const = default;
        };
        std::set<Local> ends;
        std::set<At> seen;
        std::vector<At> open{{0u, {}, before, kUnknown}};
        auto known = [](int64_t v) { return v >= kKnown; };
        while (!open.empty() && seen.size() < 40000u)
        {
            At s = std::move(open.back());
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
            while (true)
            {
                if (s.pc >= code.size() || ++m_steps > kBudget)
                {
                    ends.insert(s.local);
                    break;
                }
                const Op &x = code[s.pc++];
                if (x.op == 0u)
                {
                    int64_t v = kUnknown;
                    if (x.b == 1u && x.c == 0x22u)
                    {
                        if (x.a < arguments.size())
                            v = arguments[x.a];
                        else if (const auto it = s.local.find(x.a); it != s.local.end())
                            v = it->second;
                        else if (x.a == kStory)
                            v = m_step;
                        else if (x.a >= 8u && x.a < m_state.variables.size() && !m_assumed.contains(kVariables))
                            v = m_state.variables[x.a];
                    }
                    s.stack.push_back(v);
                }
                else if (x.op == 1u)
                    s.stack.push_back(x.b == 1u && x.c == 0x22u ? kAddress + x.a : kUnknown);
                else if (x.op == 2u)
                    s.stack.push_back(x.a == 1u ? static_cast<int32_t>(x.b) : kUnknown);
                else if (x.op == 3u)
                    s.stack.clear();
                else if (x.op >= 4u && x.op <= 9u) // assignments
                {
                    const int64_t v = pop(), where = pop(), result = x.op == 4u && known(v) ? v : kUnknown;
                    if (where >= kAddress && where < kKnown)
                        s.local[static_cast<uint32_t>(where - kAddress)] = result;
                    s.stack.push_back(result);
                }
                else if (x.op == 0xAu)
                {
                    const int64_t v = pop();
                    s.stack.push_back(known(v) ? -v : kUnknown);
                }
                else if (x.op == 0xBu)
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
                else if (x.op == 0xCu)
                {
                    ends.insert(s.local);
                    break;
                }
                else if (x.op == 0xDu)
                {
                    s.pc = x.c / 16u;
                    if (!seen.insert(s).second)
                        break;
                }
                else if (x.op == 0xEu || x.op == 0xFu)
                {
                    const int64_t v = pop();
                    auto jump = [&](At &to) {
                        to.pc = x.c / 16u;
                        if (x.b == 1u)
                            to.stack.push_back(x.op == 0xFu);
                    };
                    if (!known(v))
                    {
                        At other = s;
                        jump(other);
                        open.push_back(std::move(other));
                    }
                    else if ((v != 0) == (x.op == 0xFu))
                        jump(s);
                }
                else if (x.op == 0x10u)
                {
                    const uint32_t to = x.c / 40u;
                    const auto callee = m_code.find(to);
                    std::vector<int64_t> given(callee != m_code.end() ? callee->second.arguments : 0u, kUnknown);
                    for (size_t i = given.size(); i-- > 0u;)
                        if (const int64_t v = pop(); known(v))
                            given[i] = v;
                    s.stack.push_back(kUnknown);
                    if (std::find(std::begin(kGiving), std::end(kGiving), to) != std::end(kGiving))
                    {
                        const std::vector<Text> &rows = table();
                        for (size_t r = 0; r < rows.size(); ++r)
                            if (rows[r].function == to && !given.empty() && given[0] == rows[r].a && (rows[r].b == 0u || (given.size() > 1u && given[1] == rows[r].b)))
                                outcome.rewards.insert(static_cast<uint16_t>(r));
                        continue;
                    }
                    const std::set<Local> after = call(to, given, s.local, depth + 1u);
                    size_t n = 0u;
                    for (auto it = after.begin(); it != after.end() && n < 8u; ++it, ++n)
                        if (it != after.begin())
                        {
                            At other = s;
                            other.local = *it;
                            open.push_back(std::move(other));
                        }
                    if (!after.empty())
                        s.local = *after.begin();
                }
                else if (x.op == 0x12u)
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
                else if (x.op == 0x21u)
                {
                    const int64_t v = pop();
                    s.stack.push_back(known(v) ? int64_t{v == 0} : kUnknown);
                }
                else if (x.op >= 0x3EDu)
                {
                    std::vector<int64_t> given(std::min<uint32_t>(x.a, 32u), kUnknown);
                    for (size_t i = given.size(); i-- > 0u;)
                        given[i] = pop();
                    int64_t r = kUnknown;
                    if (!given.empty() && known(given[0]))
                    {
                        const uint32_t f = static_cast<uint32_t>(given[0]);
                        if (given[0] == m_wanted && (x.op == 0x419u || (x.op >= 0x3EDu && x.op <= 0x3F0u) || x.op == 0x4B9u))
                            outcome.placed = true;
                        if (x.op == kTestFlag)
                            r = flag(f, s.local);
                        else if (x.op == kSetFlag || x.op == kClearFlag)
                        {
                            if (x.op == kSetFlag && f < 0x10000u && flag(f, s.local) != 1)
                                outcome.sets.insert(static_cast<uint16_t>(f));
                            s.local[f + 0x10000u] = x.op == kSetFlag;
                        }
                        else if (x.op == kTitleGiven && given.size() > 1u && known(given[1]) && f >= 1u && f <= m_state.titles.size() && given[1] < 32)
                            r = (m_state.titles[f - 1u] >> given[1]) & 1u;
                        else if (x.op == kRecipeKnown && f < 32u)
                            r = (m_state.recipes >> f) & 1u;
                    }
                    s.stack.push_back(r);
                }
                else if (x.op != 0x16u && x.op != 0x11u)
                    s.stack.push_back(kUnknown);
                if (s.stack.size() > 12u)
                    s.stack.erase(s.stack.begin(), s.stack.end() - 12);
            }
        }
        if (ends.empty())
            ends.insert(before);
        return m_done[key] = ends;
    }

    const std::map<uint32_t, Function> &m_code;
    const State &m_state;
    const uint32_t m_step;
    const Assumed &m_assumed;
    const std::vector<uint32_t> *const m_only;
    const int64_t m_wanted;
    std::map<Key, std::set<Local>> m_done;
    uint32_t m_steps = 0u;
};

class Finder
{
public:
    Finder(const Index &index, const State &state) : m_index(index), m_state(state)
    {
        for (size_t i = 0; i < index.events.size(); ++i)
            for (uint16_t f : index.events[i].sets)
                m_setters[f].push_back(i);
        // The areas the story has come through, and those it never goes to: the others are not told of yet. A scene of
        // someone else's may show a place long before the party gets there, so the story has come when it stays: two
        // steps there close together, or the first when there are none.
        std::map<std::string, std::vector<std::pair<size_t, uint32_t>>> visits; // the how-manieth step, the step
        size_t at = 0;
        for (const auto &[step, goals] : index.goals)
        {
            for (const story_index::Goal &g : goals)
                if (g.map >= 0 && g.map < static_cast<int32_t>(index.areas.size()))
                    if (auto &v = visits[index.areas[g.map]]; v.empty() || v.back().first != at)
                        v.push_back({at, step});
            ++at;
        }
        std::map<std::string, uint32_t> first;
        for (const auto &[area, v] : visits)
        {
            first[area] = v.front().second;
            for (size_t i = 0; i + 1u < v.size(); ++i)
                if (v[i + 1u].first - v[i].first <= 5u)
                {
                    first[area] = v[i].second;
                    break;
                }
        }
        for (size_t map = 0; map < index.areas.size(); ++map)
            if (const auto it = first.find(index.areas[map]); it != first.end() && it->second > state.step)
                m_hidden.insert(static_cast<int32_t>(map));
    }

    List all()
    {
        List list;
        const std::vector<Text> &rows = table();
        // The port's own quests come first, those that are not left out (feature_switch.h).
        static const bool withMirror = switchedOn("TOA_MIRROR"), withAsch = switchedOn("TOA_ASCH"), withLegretta = switchedOn("TOA_LEGRETTA");
        if (withMirror)
            list.push_back(mirror());
        if (withAsch)
            list.push_back(asch());
        if (withLegretta)
            list.push_back(legretta());
        for (size_t r = 0; r < rows.size(); ++r)
            list.push_back(one(static_cast<uint16_t>(r), rows[r]));
        for (Quest &q : list)
        {
            if (q.until != 0u)
            {
                for (uint32_t s = m_state.step; s < q.until && q.left < 999u; ++q.left)
                    if (const auto it = m_index.goals.find(s); it != m_index.goals.end() && !it->second.empty())
                        s = it->second.front().next;
                    else
                        break;
                q.soon = q.left <= 4u;
            }
        }
        return list;
    }

private:
    // The port's own quest: its events are not on the disc.
    Quest mirror() const
    {
        static constexpr const char *kAbout = "An old practice sword in Luke's room brings back questions he has been running from. To answer them, he must return to the "
                                              "place where he was made.";
        static const Text room = {0u, 0u, 0u, "The other half of the note", "Mirror Resonance, an arte of Luke's", "Look at the practice sword by the window.", kAbout};
        static const Text machine = {0u, 0u, 0u, "The other half of the note", "Mirror Resonance, an arte of Luke's", "Go back to the machine Luke was made in.", kAbout};
        const bool begun = isSet(mirror_quest::kBegun);
        Quest q;
        q.text = begun ? &machine : &room;
        if (isSet(mirror_quest::kLearned))
            q.status = Status::Done;
        else if (m_state.step < mirror_quest::kFirstStep)
            q.status = Status::Later;
        else if (m_state.step > mirror_quest::kLastStep)
            q.status = Status::Missed;
        else
        {
            q.status = Status::Open;
            q.last = true;
            q.where.push_back(begun ? Where{mirror_quest::kMachineMap, story_index::Area, static_cast<uint16_t>(mirror_quest::kMachine)}
                                    : Where{mirror_quest::kRoomMap, story_index::Talk, static_cast<uint16_t>(mirror_quest::kSwords)});
            q.until = mirror_quest::kLastStep + 1u;
        }
        return q;
    }

    // The port's own side story of Asch at the Radiation Gate (asch_story.cpp): no reward, nothing of it stays but having seen it.
    Quest asch() const
    {
        static constexpr const char *kAbout = "In Sheridan, the Albiore III's flight log shows that Asch flew to the Radiation Gate on the day the Outer "
                                              "Lands descended. Through the link, Luke can live that day as Asch did, alone.";
        static const Text log = {0u, 0u, 0u, "The Sword at the Radiation Gate", "A memory of Asch's (played as Asch, alone)",
                                 "Read the flight log in the engineers' hall in Sheridan.", kAbout};
        Quest q;
        q.text = &log;
        if (isSet(asch_story::kSeen))
            q.status = Status::Done;
        else if (m_state.step < asch_story::kFirstStep)
            q.status = Status::Later;
        else
        {
            q.status = Status::Open;
            q.last = true;
            q.where.push_back(Where{asch_story::kSheridanMap, story_index::Talk, static_cast<uint16_t>(asch_story::kLog)});
        }
        return q;
    }

    // And of Legretta, before the game (legretta_story.cpp): the same.
    Quest legretta() const
    {
        static constexpr const char *kAbout = "Behind the lid of Tear's pendant is another sheet in Legretta's hand, addressed to no one. It tells how "
                                              "Giselle Oslo came to Van Grants to kill him, and what became of the bullet.";
        static const Text sheet = {0u, 0u, 0u, "A Bullet for Vandesdelca", "A memory of Legretta's (played as Legretta)",
                                   "Speak with Tear among the selenias, in Yulia City's garden.", kAbout};
        Quest q;
        q.text = &sheet;
        if (isSet(legretta_story::kSeen))
            q.status = Status::Done;
        else if (m_state.step < legretta_story::kFirstStep || !isSet(legretta_story::kLetterRead)) // the letter itself comes first
            q.status = Status::Later;
        else
        {
            q.status = Status::Open;
            q.last = true;
            q.where.push_back(Where{legretta_story::kGardenMap, story_index::Talk, static_cast<uint16_t>(legretta_story::kSheet)});
        }
        return q;
    }

    const Outcome &outcome(size_t event, uint32_t step, const Assumed &assumed)
    {
        // Only what the event asks for makes a difference.
        Assumed own;
        for (const auto &[f, v] : assumed)
            if (const std::vector<uint16_t> &a = m_index.events[event].asks, &s = m_index.events[event].sets;
                f == kVariables || std::binary_search(a.begin(), a.end(), f) || std::binary_search(s.begin(), s.end(), f))
                own[f] = v;
        const auto [it, made] = m_known.try_emplace({event, step, own});
        if (made)
            if (const auto code = m_index.code.find(m_index.events[event].map); code != m_index.code.end())
            {
                const Event &e = m_index.events[event];
                if (!e.placers.empty())
                {
                    Run place(code->second, m_state, step, own, &e.placers, e.id);
                    place.start(e.main);
                    if (!place.outcome.placed)
                        return it->second; // not there: nothing comes of it
                }
                Run run(code->second, m_state, step, own);
                run.start(e.function);
                it->second = std::move(run.outcome);
            }
        return it->second;
    }
    std::vector<size_t> giving(uint16_t row, const std::vector<size_t> &events, uint32_t step, const Assumed &assumed)
    {
        std::vector<size_t> out;
        for (size_t e : events)
            if (outcome(e, step, assumed).rewards.contains(row))
                out.push_back(e);
        return out;
    }
    bool isSet(uint16_t f) const { return f / 8u < m_state.flags.size() && ((m_state.flags[f / 8u] >> (f % 8u)) & 1u) != 0u; }

    // The steps at which the events' conditions on the story can change, in order.
    std::vector<uint32_t> turns(const std::set<size_t> &events) const
    {
        std::set<uint32_t> out;
        for (size_t e : events)
            for (uint32_t s : m_index.events[e].steps)
            {
                const auto at = std::lower_bound(m_index.steps.begin(), m_index.steps.end(), s);
                if (at != m_index.steps.end())
                    out.insert(*at);
                if (at != m_index.steps.end() && *at == s && at + 1 != m_index.steps.end())
                    out.insert(*(at + 1));
            }
        return {out.begin(), out.end()};
    }

    static Where where(const Event &e) { return {e.map, e.trigger, e.id}; }

    Quest one(uint16_t row, const Text &text)
    {
        Quest q;
        q.text = &text;
        if (text.function == kTitle && text.a >= 1u && text.a <= m_state.titles.size() && ((m_state.titles[text.a - 1u] >> text.b) & 1u) != 0u)
            return q.status = Status::Done, q;
        if ((text.function == kRecipe && text.a < 32u && ((m_state.recipes >> text.a) & 1u) != 0u) ||
            ((text.function == 58u || text.function == 66u) && text.a < m_state.items.size() && m_state.items[text.a] != 0u))
            return q.status = Status::Done, q;
        std::vector<size_t> events;
        std::set<size_t> related;
        std::set<uint16_t> asked, own;
        for (size_t i = 0; i < m_index.events.size(); ++i)
            if (const Event &e = m_index.events[i]; std::find(e.rewards.begin(), e.rewards.end(), row) != e.rewards.end())
            {
                events.push_back(i), related.insert(i);
                asked.insert(e.asks.begin(), e.asks.end());
                own.insert(e.sets.begin(), e.sets.end());
            }
        if (events.empty())
            return q;
        const uint32_t step = m_state.step;
        Assumed assumed;
        std::vector<size_t> last = giving(row, events, step, assumed);
        if (last.empty())
        {
            // What comes first: flags other events can set now, then those they open, until the reward can be had.
            for (uint16_t f : std::set<uint16_t>(asked))
                if (const auto it = m_setters.find(f); it != m_setters.end())
                    for (size_t e : it->second)
                        asked.insert(m_index.events[e].asks.begin(), m_index.events[e].asks.end());
            std::map<uint16_t, std::vector<size_t>> first;
            for (int round = 0; round < 3 && last.empty(); ++round)
            {
                std::map<uint16_t, std::vector<size_t>> now;
                for (uint16_t f : asked)
                    if (const auto it = m_setters.find(f); !isSet(f) && !assumed.contains(f) && it != m_setters.end())
                        for (size_t e : it->second)
                            if (outcome(e, step, assumed).sets.contains(f))
                                now[f].push_back(e);
                if (now.empty())
                    break;
                for (const auto &[f, by] : now)
                    assumed[f] = On;
                if (round == 0)
                    first = now;
                last = giving(row, events, step, assumed);
                if (last.empty()) // a flag too many can close a way: one by one
                    for (const auto &[f, by] : now)
                        if (Assumed only{{f, On}}; !(last = giving(row, events, step, only)).empty())
                        {
                            assumed = only;
                            break;
                        }
            }
            if (!last.empty())
            {
                for (const auto &[f, v] : Assumed(assumed)) // only what is needed
                {
                    Assumed less = assumed;
                    less.erase(f);
                    if (!giving(row, events, step, less).empty())
                        assumed = std::move(less);
                }
                std::set<size_t> go;
                for (const auto &[f, by] : first)
                    if (assumed.contains(f))
                        go.insert(by.begin(), by.end());
                if (go.empty()) // what is needed comes later: what that asks for
                    for (const auto &[f, v] : assumed)
                        for (size_t e : m_setters[f])
                            for (uint16_t a : m_index.events[e].asks)
                                if (const auto it = first.find(a); it != first.end())
                                    go.insert(it->second.begin(), it->second.end());
                for (size_t e : go)
                    q.where.push_back(where(m_index.events[e])), related.insert(e);
            }
        }
        else
        {
            q.last = true;
            for (size_t e : last)
                q.where.push_back(where(m_index.events[e]));
        }
        const std::vector<uint32_t> steps = turns(related);
        if (!last.empty() && !q.where.empty())
        {
            q.status = Status::Open;
            std::erase_if(q.where, [&](const Where &w) { return m_hidden.contains(w.map); });
            if (q.where.empty())
                return q.status = Status::Later, q;
            for (uint32_t s : steps)
                if (s > step && giving(row, events, s, assumed).empty())
                {
                    q.until = s;
                    break;
                }
            return q;
        }
        // Not now. Done, when only the flags it leaves itself are in the way.
        Assumed before;
        for (uint16_t f : own)
            if (isSet(f))
                before[f] = Off;
        auto ever = [&](bool later, const Assumed &with) {
            for (uint32_t s : steps)
                if ((s > step) == later && !giving(row, events, s, with).empty())
                    return true;
            return false;
        };
        if (!before.empty() && (!giving(row, events, step, before).empty() || ever(false, before) || ever(true, before)))
            return q.status = Status::Done, q;
        // Otherwise by the story alone, whatever other events have left.
        Assumed any{{kVariables, Either}};
        for (size_t e : events)
            for (uint16_t f : m_index.events[e].asks)
                any[f] = Either;
        if (const std::vector<size_t> places = giving(row, events, step, any); !places.empty())
        {
            q.status = Status::Unready;
            for (size_t e : places)
                if (!m_hidden.contains(m_index.events[e].map))
                    q.where.push_back(where(m_index.events[e]));
            if (q.where.empty()) // a place the story has not opened: nothing is said about it
                return q.status = Status::Later, q;
            for (uint32_t s : steps)
                if (s > step && giving(row, events, s, any).empty())
                {
                    q.until = s;
                    break;
                }
        }
        else if (ever(true, any))
            q.status = Status::Later;
        else if (ever(false, any))
            q.status = Status::Missed;
        return q;
    }

    const Index &m_index;
    const State &m_state;
    std::map<uint16_t, std::vector<size_t>> m_setters;
    std::set<int32_t> m_hidden; // maps
    std::map<std::tuple<size_t, uint32_t, Assumed>, Outcome> m_known;
};

std::mutex g_mutex;
std::condition_variable g_wake;
std::optional<State> g_next;
State g_made;
std::shared_ptr<const List> g_list;
uint32_t g_game = 0u; // counts the games: a list begun in the one before is not shown in this one
bool g_running = false;

void work()
{
#if defined(_WIN32)
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST); // a few seconds of work now and then: never in the game's way
#endif
    while (true)
    {
        State state;
        uint32_t game = 0u;
        {
            std::unique_lock<std::mutex> lock(g_mutex);
            g_wake.wait(lock, [] { return g_next.has_value(); });
        }
        // The game may stand still by now (the journal is open) and not ask again: wait for the index here.
        const Index *index = nullptr;
        while (!(index = story_index::get()))
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
        {
            const std::lock_guard<std::mutex> lock(g_mutex);
            state = std::move(*g_next); // the newest; only this thread takes it
            g_next.reset();
            game = g_game;
        }
        const auto begin = std::chrono::steady_clock::now();
        auto list = std::make_shared<List>(Finder(*index, state).all());
        static const bool log = [] { const char *v = std::getenv("TOA_GUIDE_LOG"); return v && *v == '1'; }();
        if (log)
        {
            static const char *const names[] = {"open", "unready", "later", "done", "missed", "?"};
            std::fprintf(stderr, "[guide] side quests at %u in %.0f ms\n", state.step,
                         std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count());
            for (const Quest &q : *list)
            {
                std::fprintf(stderr, "[guide]   %s: %s%s", names[static_cast<int>(q.status)], q.text->title, q.status == Status::Open && !q.last ? " (first)" : "");
                for (const Where &w : q.where)
                    std::fprintf(stderr, " %d/%u:%u", w.map, w.trigger, w.id);
                std::fprintf(stderr, q.until ? " until %u%s\n" : "\n", q.until, q.soon ? " SOON" : "");
            }
        }
        const std::lock_guard<std::mutex> lock(g_mutex);
        if (game == g_game)
            g_list = std::move(list);
    }
}
} // namespace

void update(const State &state)
{
    const std::lock_guard<std::mutex> lock(g_mutex);
    if (state.same(g_made))
        return;
    if (state.step < g_made.step) // the story only goes on: another game was loaded or begun
        g_list = nullptr, ++g_game;
    g_made = state;
    g_next = state;
    if (!g_running)
        g_running = true, std::thread(work).detach();
    g_wake.notify_one();
}

std::shared_ptr<const List> get()
{
    const std::lock_guard<std::mutex> lock(g_mutex);
    return g_list;
}
} // namespace toa::side_quests
