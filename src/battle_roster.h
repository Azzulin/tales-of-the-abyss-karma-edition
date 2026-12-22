#pragma once
#include <array>
#include <cstdint>
#include <string>

class PS2Runtime;

// The whole party present in every battle (docs/fork/battle-roster.md).
//
// The game loads the four active members only. Here the reserves become fighters too: the battle's state block is made larger
// and holds three more actors, each set up once with the game's own calls (model, animations, weapons, AI, bodies) while the
// battle opens, then parked: out of the update lists and out of the party's order table, so that nothing runs, draws or
// targets them. A swap puts one fighter's entries in the place of the other's. Nothing is loaded, freed or set up again, it
// takes no time, and what belongs to a fighter (HP, TP, status, artes in flight) stays with them while they are out.
//
// USA release only.
namespace toa::battle_roster
{
struct Member
{
    uint8_t id = 0u; // 1 Luke, 2 Tear, 3 Jade, 4 Anise, 5 Guy, 6 Natalia, 7 Asch; 0: none
    bool ready = false; // set up (a reserve), or active
    bool fallen = false;
    uint32_t hp = 0u, hpMax = 0u, tp = 0u, tpMax = 0u;
};

// Luke's arte "Mirror Resonance": Asch fights in his place for a while (docs/fork/battle-roster.md).
struct Resonance
{
    bool shown = false;                // the change is under way and the battle stands still
    bool named = true;                 // with the arte's name
    float gather = 0.0f, emerge = 0.0f; // 0..1: the two waves come into tune; then the light leaves Asch
    float at[3]{};                     // where, in the world
    float camera[16]{};                // world to screen: x' = x / z, 0..1
    int32_t slot = -1;                 // the party slot where Asch stands in for Luke, or -1
    float left = 0.0f;                 // of his time, 1..0
};

// What a battle shows of itself (a copy taken once a frame; any thread).
struct View
{
    bool fight = false;                    // in a fight, with the roster up
    uint32_t members = 0u;                 // active slots
    std::array<Member, 4> active{};        // by party slot
    std::array<Member, 3> reserve{};       // by place; a swap leaves the one who goes out in the place of the one who came in
    bool open = false;                     // choosing who comes in; the battle stands still
    uint32_t slot = 0u;                    // the party slot a swap would change
    uint32_t wait = 0u, waitFull = 0u;     // battle frames to the next swap, and the whole interval
    uint32_t refused = 0u;                 // frames left of showing a refusal
    int32_t refusedPlace = -1;
    int32_t waitingPlace = -1;             // asked for, until the member who leaves has finished what they do
    Resonance resonance;
};
View view();

// The arte's light over a scene of the field (mirror_quest.cpp); EE thread, once a frame while it lasts, the last time not shown.
void showLight(const Resonance &light);
Resonance sceneLight(); // any thread

// For another module's fighters (battle_general.cpp): an actor out of the update lists, and back in them. Only while the roster is on.
bool ready();
void parkFighter(uint8_t *rdram, uint32_t index);
void unparkFighter(uint8_t *rdram, uint32_t index);
// Whoever points at the fighter in this party slot points at the other one from now on.
void followFighter(uint8_t *rdram, uint32_t slot, uint32_t from, uint32_t to);

void install(PS2Runtime &runtime);
} // namespace toa::battle_roster
