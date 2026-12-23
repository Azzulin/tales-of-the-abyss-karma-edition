#pragma once
#include <climits>
#include <cmath>
#include <cstdint>
#include <set>

#include "script_events.h"

// Scenes written in the game's own script language (docs/fork/script-events.md): characters, cameras, dialogue boxes, music and the
// port's light, with the commands the game's scenes use. Shared by the port's side quests (mirror_quest.cpp, asch_story.cpp).
namespace toa::script_scene
{
namespace se = script_events;
using se::Function;
using se::Value;

constexpr int32_t kLuke = 1, kAsch = 7, kMieu = 2200, kPlayer = 999999; // characters in a scene
// Variables the scenes keep their models and poses in, as the game's do.
constexpr uint32_t kModel = 0x253u, kPose = 0x23Eu, kEffect = 0x2BFu;
constexpr uint32_t kStep = 0x88u; // the story's step

inline Value flag(uint32_t number) { return se::command(0x40Du, {number}); }
inline Value differs(const Value &a, const Value &b) { return se::less(se::same(a, b), 1); } // (a == b) < 1

struct Scene : Function
{
    uint32_t models = 0u, poses = 0u;
    std::set<int32_t> there;
    // The port's light (battle_roster::showLight), drawn while this variable is 1 (the waves gather) or 2 (the light opens).
    uint32_t light = 0xF00u, gatherFrames = 66u, openFrames = 44u;

    void begin() { library(23u), library(217u), command(0x46Cu, {0}); } // out to black; the music steps back; the party away
    void end(double x, double y, double z, int32_t facing)
    {
        nearest(150);
        command(0x46Cu, {1});
        command(0x424u, {kPlayer, x, y, z});
        command(0x41Fu, {kPlayer, 2, facing});
        library(24u), library(218u), library(219u);
    }
    void nearest(int32_t distance) { command(0x3F4u, {20, distance}); } // what is nearer to the camera is cut away
    void wait(int32_t frames) { command(0x3F2u, {frames}); }
    void fadeOut(int32_t frames) { library(16u, {frames}); }
    void fadeIn(int32_t frames) { library(17u, {frames}); }
    uint32_t party(int32_t id) { return set(kModel + models, se::command(0x46Eu, {id})), kModel + models++; }
    uint32_t model(const char *file) { return set(kModel + models, se::command(0x42Cu, {file})), kModel + models++; }
    uint32_t pose(const char *file) { return set(kPose + poses, se::command(0x42Du, {file})), kPose + poses++; }
    void put(int32_t who, double x, double y, double z, double facing, uint32_t model)
    {
        if (!there.insert(who).second) // else there would be two of them
            command(0x41Cu, {who});
        command(0x419u, {who, x, y, z, facing, se::variable(model), 0, 0});
    }
    // Everyone the scene put is taken away and its models and poses are let go, as the game's scenes do before a battle or another
    // map: what a battle loads needs that memory. Later ones are loaded anew.
    void release()
    {
        for (const int32_t who : std::set<int32_t>(there))
            remove(who);
        for (uint32_t i = 0; i < models; ++i)
            command(0x430u, {se::variable(kModel + i)});
        for (uint32_t i = 0; i < poses; ++i)
            command(0x430u, {se::variable(kPose + i)});
        models = poses = 0u;
    }
    void floating(int32_t who) { command(0x426u, {who, 9, 1}), command(0x426u, {who, 10, 1}); } // no ground under them
    void remove(int32_t who) { there.erase(who), command(0x41Cu, {who}); }
    void act(int32_t who, uint32_t pose, int32_t blend = 16) { command(0x436u, {who, se::variable(pose), 0, blend, 1}); }
    void stand(int32_t who) { command(0x436u, {who, 0, 0, 16, 0}); }
    void walk(int32_t who, double x, double y, double z, int32_t speed) { command(0x421u, {who, 0, x, y, z, speed}); }
    void turn(int32_t who, double facing) { command(0x41Eu, {who, facing}); }
    void lookAt(int32_t who, int32_t at) { command(0x4A0u, {who, at, 0}); } // 0: straight on again
    void eyes(int32_t who, const char *name) { library(194u, {who, name}); }
    void mouth(int32_t who, const char *name) { library(195u, {who, name}); }
    void sign(int32_t who, int32_t what) { command(0x4A9u, {-1111, who, what, 60}); } // over the head: 0 "...", 5 "!"
    void music(int32_t number, int32_t volume, int32_t frames) { library(215u, {number, volume, frames}); }
    void musicAway() { library(217u); }  // the place's music steps back
    void musicBack() { library(218u), library(219u); }
    void shake(int32_t strength, int32_t frames) { command(0x49Au, {3, 100, strength, frames}); }

    void camera(double x, double y, double z, double down, double facing, int32_t frames = 1)
    {
        constexpr int32_t kKeep = INT32_MIN;
        if (frames == 1)
            command(0x3F5u, {80000}), command(0x402u, {0, 0, 1, 0, 0, 0, 0});
        command(0x402u, {3, kKeep, x, y, z, frames, 0});
        command(0x402u, {14, kKeep, down, facing, 0, frames, 0});
        if (frames == 1)
            command(0x3F3u, {10, 0});
    }
    void closed() { command(0x3F3u, {3, 0}); } // the button closes the box
    static Value name(int32_t who) { return who == kMieu ? se::library(0u, {8003}) : se::library(192u, {who}); }
    void say(int32_t who, const char *text) { command(0x434u, {0, 0, who == kMieu ? 3 : 0, who, name(who), text}), closed(); }
    void sayAs(int32_t who, const char *shown, const char *text) { command(0x434u, {0, 0, 3, who, shown, text}), closed(); } // someone not of the party
    void thinkAs(const char *shown, const char *text) { command(0x453u, {0, 1, 1, shown, text}), closed(); }
    void think(const char *text, int32_t who = kLuke) { command(0x453u, {0, 1, 1, name(who), text}), closed(); }
    void voice(int32_t who, const char *text) { command(0x453u, {0, 7, 6, name(who), text}), closed(); } // in the other's head
    void lorelei(const char *text) { command(0x453u, {0, 0, 6, "", text}), closed(); }                  // as the game's own
    void note(const char *text) { command(0x453u, {0, 0, 3 | 128, "", text}), closed(); }
    // Before the choice that begins a side story whose writing is not finished (the owner, 2026-12-23).
    void unfinished()
    {
        note("KARMA EDITION -- WORK IN PROGRESS\nThis new story is still being written.\nIt is not the final version.\f"
             "It shows that new content can be added\nto the game. Scenes, texts and battles\nwill change in later versions.");
    }
    // Two or three answers, one to a line; chosen() is the index of the one taken.
    void choice(const char *answers) { command(0x455u, {0, 2, 0, 1, answers}); }
    static Value chosen() { return se::command(0x42Au, {0}); }

    // The link's ringing, as in the game's own calls: the sound, the ripples, the picture's shiver.
    void ringing(int32_t who)
    {
        set(kEffect, se::command(0x42Cu, {"eff_shindou.npc"}));
        command(0x47Au, {4500, 29, 0, 0, 0, 0, 0, se::variable(kEffect)});
        command(0x426u, {4500, 92, 1.0});
        command(0x491u, {4500, who, 4106});
        command(0x499u, {770, 128, 64, 3});
        command(0x482u, {0, 0, 120});
        command(0x49Au, {3, 100, 48, 240});
    }
    void ringingEnds()
    {
        command(0x426u, {4500, 93, 1});
        command(0x49Au, {3, 102, 60, 0});
        remove(4500);
    }
    void gather() { set(light, 1), wait(static_cast<int32_t>(gatherFrames)); }
    void open() { set(light, 2), wait(static_cast<int32_t>(openFrames)); }
    void flag(uint32_t number) { command(0x40Bu, {number}); }
    // The window and the music of something learned or received (as library function 85 does it), with a text of ours.
    void received(const char *text)
    {
        command(0x482u, {0, 0, 15});
        command(0x4C7u, {738197509});
        command(0x453u, {0, 0, 3 | 128 | 0x10000000, "", text});
        wait(180);
        command(0x3F3u, {23, 0});
        command(0x435u, {0});
        closed();
        command(0x482u, {0, 110, 120});
    }
};

struct Shot // a camera
{
    double x, y, z, down, facing;
};
inline void shot(Scene &s, const Shot &c, int32_t frames = 1) { s.camera(c.x, c.y, c.z, c.down, c.facing, frames); }
// A camera that looks at someone standing at x, y, z: from which side of them (degrees, as a facing), how far, how high over their feet, and
// the height it looks at (someone is about 170 high; the picture shows about 0.42 of the distance, top to bottom).
inline Shot from(double x, double y, double z, double side, double far, double high = 150, double look = 130)
{
    const double a = side * 3.14159265358979 / 180.0;
    return {x + far * std::sin(a), y + high, z + far * std::cos(a), std::atan2(high - look, far) * 180.0 / 3.14159265358979, side + 180.0};
}
} // namespace toa::script_scene
