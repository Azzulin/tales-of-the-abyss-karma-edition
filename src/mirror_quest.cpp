#include "mirror_quest.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <set>

#include "battle_roster.h"
#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"
#include "script_events.h"

namespace toa::mirror_quest
{
#if !(defined(TOA_REGION_JP) && TOA_REGION_JP)
namespace
{
using script_events::Function;
using script_events::Value;
namespace se = script_events;

constexpr int32_t kLuke = 1, kAsch = 7, kMieu = 2200, kPlayer = 999999; // characters in a scene
constexpr uint32_t kLight = 0xF00u; // a script variable no script uses: 1 the two waves gather, 2 the light opens (drawn by the port)
constexpr uint32_t kGather = 66u, kOpen = 44u;
// Variables the scenes keep their models and poses in, as the game's do.
constexpr uint32_t kModel = 0x253u, kPose = 0x23Eu, kEffect = 0x2BFu;

// The game's commands, as its own scenes use them (docs/fork/script-events.md).
struct Scene : Function
{
    uint32_t models = 0u, poses = 0u;
    std::set<int32_t> there;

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
    void put(int32_t who, double x, double y, double z, int32_t facing, uint32_t model)
    {
        if (!there.insert(who).second) // else there would be two of them
            command(0x41Cu, {who});
        command(0x419u, {who, x, y, z, facing, se::variable(model), 0, 0});
    }
    void floating(int32_t who) { command(0x426u, {who, 9, 1}), command(0x426u, {who, 10, 1}); } // no ground under them
    void remove(int32_t who) { there.erase(who), command(0x41Cu, {who}); }
    void act(int32_t who, uint32_t pose, int32_t blend = 16) { command(0x436u, {who, se::variable(pose), 0, blend, 1}); }
    void stand(int32_t who) { command(0x436u, {who, 0, 0, 16, 0}); }
    void walk(int32_t who, double x, double y, double z, int32_t speed) { command(0x421u, {who, 0, x, y, z, speed}); }
    void turn(int32_t who, int32_t facing) { command(0x41Eu, {who, facing}); }
    void lookAt(int32_t who, int32_t at) { command(0x4A0u, {who, at, 0}); } // 0: straight on again
    void eyes(int32_t who, const char *name) { library(194u, {who, name}); }
    void mouth(int32_t who, const char *name) { library(195u, {who, name}); }
    void sign(int32_t who, int32_t what) { command(0x4A9u, {-1111, who, what, 60}); } // over the head: 0 "...", 5 "!"
    void music(int32_t number, int32_t volume, int32_t frames) { library(215u, {number, volume, frames}); }

    void camera(double x, double y, double z, int32_t down, int32_t facing, int32_t frames = 1)
    {
        constexpr int32_t kKeep = INT32_MIN;
        if (frames == 1)
            command(0x3F5u, {80000}), command(0x402u, {0, 0, 1, 0, 0, 0, 0});
        command(0x402u, {3, kKeep, x, y, z, frames, 0});
        command(0x402u, {14, kKeep, down, facing, 0, frames, 0});
        if (frames == 1)
            command(0x3F3u, {10, 0});
    }
    void closed() { command(0x3F3u, {3, 0}); }
    static Value name(int32_t who) { return who == kMieu ? se::library(0u, {8003}) : se::library(192u, {who}); }
    void say(int32_t who, const char *text) { command(0x434u, {0, 0, who == kMieu ? 3 : 0, who, name(who), text}), closed(); }
    void think(const char *text) { command(0x453u, {0, 1, 1, name(kLuke), text}), closed(); }
    void voice(const char *text) { command(0x453u, {0, 7, 6, name(kAsch), text}), closed(); } // Asch, in Luke's head
    void note(const char *text) { command(0x453u, {0, 0, 3 | 128, "", text}), closed(); }

    void gather() { set(kLight, 1), wait(static_cast<int32_t>(kGather)); }
    void open() { set(kLight, 2), wait(static_cast<int32_t>(kOpen)); }
    void flag(uint32_t number) { command(0x40Bu, {number}); }
};
Value flag(uint32_t number) { return se::command(0x40Du, {number}); }

void whenOpen(Function &f, const std::function<void()> &then) // the story's step (variable 0x88), with Luke there
{
    f.when(se::less(static_cast<int32_t>(kFirstStep - 1u), se::variable(0x88u)), [&] {
        f.when(se::less(se::variable(0x88u), static_cast<int32_t>(kLastStep + 1u)), [&] { f.when(se::same(flag(kLearned), 0), then); });
    });
}

// ---- Luke's room, at the swords on the window sill.
Function room()
{
    Scene s;
    s.begin();
    const uint32_t luke = s.party(kLuke), mieu = s.model("myu00.npc");
    const uint32_t down = s.pose("motion:luk00_h_e131.anm"), up = s.pose("motion:luk00_h_p020.anm");
    s.put(kLuke, -118, 0, -92, -90, luke);
    s.put(kMieu, -40, 0, -62, -110, mieu);
    s.camera(201, 155, -96, 9, 268);
    s.music(79, 96, 360);
    s.fadeIn(15);
    s.sign(kLuke, 0);
    s.wait(80);
    s.camera(60, 170, 190, 7, 212);
    s.think("(My first sword... I swung this thing\nevery single day out in the courtyard.)");
    s.camera(30, 330, 190, 30, 186);
    s.camera(-60, 330, 190, 30, 172, 600);
    s.think("(But the room was here before that.\nThe paintings, the books, the bed...)\f(All of it was picked out for a boy who\nlived here until he was ten.)");
    s.camera(-300, 155, -20, 1, 112);
    s.eyes(kLuke, "EYE_DEFAULT00_2");
    s.think("(And then one day they brought me home\nin his place, and nobody noticed.\nNot even me.)");
    s.camera(-150, 105, -190, 22, 48);
    s.say(kMieu, "Master? \nDoes your tummy hurt?");
    s.lookAt(kLuke, kMieu);
    s.camera(60, 170, 190, 7, 212);
    s.say(kLuke, "Huh? No. \nI was just thinking.");
    s.fadeOut(20);

    s.lookAt(kLuke, 0);
    s.put(kLuke, -54, 0, -279, -92, luke);
    s.act(kLuke, down, 1);
    s.put(kMieu, -148, 0, -262, 96, mieu);
    s.camera(-234, 185, -154, 19, 122);
    s.fadeIn(20);
    s.say(kLuke, "Hey, Mieu. If the real Luke had never \nbeen taken, I wouldn't even exist.");
    s.say(kLuke, "I keep apologizing for that. To Asch. \nTo everybody. Like if I say it enough, \nI'll stop being a replica.");
    s.camera(-30, 95, -345, 26, -55);
    s.say(kMieu, "Mieu doesn't understand hard things... \nBut Mieu never met the other Master!");
    s.say(kMieu, "The Master who saved Mieu \nis the Master who's here now!");
    s.camera(-275, 125, -290, 5, 86);
    s.eyes(kLuke, "EYE_DEFAULT00_OPEN");
    s.wait(60);
    s.eyes(kLuke, "EYE_DEFAULT00_2");
    s.say(kLuke, "...Yeah. I guess it is.");
    s.wait(30);
    s.say(kLuke, "I've been running from it all this time. \nThe place where I was made.\fI saw that machine once, before I knew what \nit was. Then I tried to forget about it.");
    s.eyes(kLuke, "EYE_DEFAULT00_MOVE");
    s.stand(kLuke);
    s.fadeOut(15);

    s.put(kLuke, -118, 0, -170, 20, luke);
    s.put(kMieu, -52, 0, -150, 210, mieu);
    s.camera(-30, 165, 100, 4, 198);
    s.fadeIn(15);
    s.act(kLuke, up);
    s.say(kLuke, "I'm going back to Choral Castle. \nI want to see it again. For real, this time.");
    s.camera(-95, 200, 330, 13, 180);
    s.say(kMieu, "Then Mieu will go, too!");
    s.stand(kLuke);
    s.fadeOut(20);
    s.remove(kLuke), s.remove(kMieu);
    s.flag(kBegun);
    s.remove(static_cast<int32_t>(kSwords));
    s.end(-90, 0, -92, 90);
    return s;
}

// ---- Choral Castle, the machine; then inside the link between the two; then back.
constexpr double kFloor = -1195.0, kNowhere = -20000.0; // so far under the map that nothing of it is seen

Function machine()
{
    Scene s;
    s.begin();
    s.nearest(50); // the close pictures; in the room the walls behind the cameras would come in
    const uint32_t luke = s.party(kLuke), asch = s.party(kAsch), mieu = s.model("myu00.npc");
    const uint32_t hurt = s.pose("motion:luk00_h_e000.anm"), hold = s.pose("motion:luk00_h_e001.anm"), open = s.pose("motion:luk00_h_e003.anm");
    const uint32_t crossed = s.pose("motion:ash00_h_p001.anm"), firm = s.pose("motion:luk00_h_p020.anm");
    s.set(kEffect, se::command(0x42Cu, {"eff_shindou.npc"}));
    s.put(kLuke, 1949, kFloor, -731, 97, luke); // on the ring around the machine, where the game's scenes stand
    s.put(kMieu, 1880, kFloor, -756, 97, mieu);
    s.camera(1674, -590, 634, 18, 160);
    s.music(79, 96, 360);
    s.fadeIn(20);
    s.walk(kLuke, 2060, kFloor, -745, 2);
    s.walk(kMieu, 1990, kFloor, -735, 2);
    s.wait(80); // never for their arrival: something in the way would hold the scene for good
    s.turn(kLuke, 182);
    s.turn(kMieu, 150);
    s.wait(30);
    s.think("(So this is it. \nThis is where I began.)");
    s.camera(1951, -954, -420, 12, 164);
    s.think("(Last time, I was strapped to this thing.\nThey opened my fon slots, and ever since \nthen Asch's voice gets into my head.)");
    s.think("(He calls, my head splits open, and I \njust have to listen. It's always been \nhim calling me.)");
    s.camera(2150, -1030, -985, 4, -20);
    s.eyes(kLuke, "EYE_DEFAULT00_OPEN");
    s.think("(But we're the same, right down to our \nfonon frequency. That's what a perfect \nreplica is.)\f(...So it has to work both ways.)");
    s.act(kLuke, firm);
    s.eyes(kLuke, "EYE_ANGRY00");
    s.wait(20);
    s.say(kLuke, "Asch! Can you hear me?!");
    // As in the game's own calls: the ringing, and Luke's hands at his head.
    s.act(kLuke, hurt);
    s.command(0x47Au, {4500, 29, 0, 0, 0, 0, 0, se::variable(kEffect)});
    s.command(0x426u, {4500, 92, 1.0});
    s.command(0x491u, {4500, kLuke, 4106});
    s.command(0x499u, {770, 128, 64, 3});
    s.command(0x482u, {0, 0, 120});
    s.command(0x49Au, {3, 100, 48, 240});
    s.wait(40);
    s.camera(2170, -1010, -1010, 14, -22);
    s.act(kLuke, hold);
    s.mouth(kLuke, "MOUTH_PAIN49");
    s.say(kLuke, "Ngh... Come on...! \nIt's my turn to call you!");
    s.camera(2030, -1100, -540, 6, 184);
    s.say(kMieu, "Master!");
    s.gather();

    s.command(0x426u, {4500, 93, 1});
    s.command(0x49Au, {3, 102, 60, 0});
    s.remove(4500);
    s.remove(kMieu);
    s.put(kLuke, -105, kNowhere, 0, 90, luke);
    s.put(kAsch, 105, kNowhere, 0, -90, asch);
    s.floating(kLuke), s.floating(kAsch);
    s.stand(kLuke);
    s.eyes(kLuke, "EYE_DEFAULT00_MOVE"), s.mouth(kLuke, "MOUTH_DEFAULT00");
    s.eyes(kAsch, "EYE_ANGRY00");
    s.camera(0, kNowhere + 150, 470, 6, 180);
    s.open();
    s.wait(40);
    s.sign(kAsch, 5);
    s.camera(-160, kNowhere + 165, 125, 4, 118);
    s.say(kAsch, "...Replica?! \nWhat the hell are you doing in my head?!");
    s.camera(160, kNowhere + 165, 125, 4, 242);
    s.say(kLuke, "It worked... \nSo this is what it's like from your side.");
    s.camera(-160, kNowhere + 165, 125, 4, 118);
    s.act(kAsch, crossed);
    s.say(kAsch, "Get out. \nI don't have time to listen to you whine.");
    s.camera(160, kNowhere + 165, 125, 4, 242);
    s.say(kLuke, "I didn't come to whine. \nAnd I didn't come to apologize, either.");
    s.camera(0, kNowhere + 150, 470, 6, 180);
    s.sign(kAsch, 0);
    s.wait(70);
    s.camera(60, kNowhere + 155, 120, 1, 234);
    s.eyes(kLuke, "EYE_DEFAULT00_2");
    s.say(kLuke, "I'm a replica. They made me in that machine, \nout of you. Nothing's ever going to change that.");
    s.say(kLuke, "I used to think that if I wasn't the real \nLuke, then I wasn't anybody.");
    s.eyes(kLuke, "EYE_DEFAULT00_OPEN");
    s.act(kLuke, open, 32);
    s.say(kLuke, "But the last seven years are mine. The \npeople I met. What I did in Akzeriuth. \nI can't hand any of that back to you.");
    s.say(kLuke, "I'm not you, Asch. I'm me. \nAnd I'm a replica. Both of those are true, \nand I'm okay with it.");
    s.camera(-60, kNowhere + 155, 120, 1, 126);
    s.eyes(kAsch, "EYE_DEFAULT00_CLOSE");
    s.wait(70);
    s.eyes(kAsch, "EYE_ANGRY31");
    s.say(kAsch, "...Humph. It took you this long to figure \nout something that obvious?");
    s.camera(60, kNowhere + 155, 120, 1, 234);
    s.eyes(kLuke, "EYE_LAUGH00"), s.mouth(kLuke, "MOUTH_LAUGH57");
    s.say(kLuke, "Give me a break. \nI'm only seven.");
    s.camera(0, kNowhere + 150, 470, 6, 180);
    s.say(kAsch, "Tch...");
    s.stand(kLuke);
    s.eyes(kLuke, "EYE_DEFAULT00_MOVE"), s.mouth(kLuke, "MOUTH_DEFAULT00");
    s.camera(160, kNowhere + 165, 125, 4, 242);
    s.say(kLuke, "You've used this link whenever you felt \nlike it. So let me use it, too.");
    s.act(kLuke, firm);
    s.say(kLuke, "When I'm not enough on my own, I'll call. \nLend me your sword. Just for a little while.");
    s.camera(-160, kNowhere + 165, 125, 4, 118);
    s.say(kAsch, "You want to borrow my strength? \nDon't be absurd. What do I get out of it?");
    s.camera(160, kNowhere + 165, 125, 4, 242);
    s.say(kLuke, "I won't die before this is over.");
    s.camera(0, kNowhere + 150, 470, 6, 180);
    s.camera(0, kNowhere + 150, 400, 6, 180, 150);
    s.sign(kAsch, 0);
    s.wait(100);
    s.camera(-60, kNowhere + 155, 120, 1, 126);
    s.say(kAsch, "...Don't get the wrong idea. \nYou're no use to anyone as a corpse. \nThat's all this is.");
    s.say(kAsch, "And if you ever call me over something \nstupid, I'll cut you down myself!");
    s.camera(60, kNowhere + 155, 120, 1, 234);
    s.eyes(kLuke, "EYE_LAUGH00"), s.mouth(kLuke, "MOUTH_LAUGH57");
    s.say(kLuke, "Heh. I'll keep that in mind. \nThanks, Asch.");
    s.camera(0, kNowhere + 150, 400, 6, 180);
    s.stand(kAsch);
    s.turn(kAsch, 90);
    s.wait(30);
    s.say(kAsch, "Don't thank me! \nIt's irritating!");
    s.gather();

    s.remove(kAsch), s.remove(kLuke);
    s.put(kLuke, 2060, kFloor, -745, -30, luke);
    s.put(kMieu, 1985, kFloor, -715, 110, mieu);
    s.eyes(kLuke, "EYE_DEFAULT00_MOVE"), s.mouth(kLuke, "MOUTH_DEFAULT00");
    s.camera(1965, -1050, -270, 8, 171);
    s.music(81, 110, 240);
    s.open();
    s.say(kMieu, "Master! Master! \nAre you okay?! You were all shiny!");
    s.lookAt(kLuke, kMieu);
    s.camera(1955, -1030, -478, 4, 159);
    s.say(kLuke, "Yeah. I'm fine, Mieu.");
    s.lookAt(kLuke, 0);
    s.wait(30);
    s.eyes(kLuke, "EYE_LAUGH00"), s.mouth(kLuke, "MOUTH_LAUGH57");
    s.say(kLuke, "...I'm a replica, and I'm fine.");
    s.think("(I can still feel it, just barely. \nLike someone humming the same note.)");
    s.flag(kLearned);
    // The window and the music of a learned arte (library function 85), with a name of ours.
    s.command(0x482u, {0, 0, 15});
    s.command(0x4C7u, {738197509});
    s.command(0x453u, {0, 0, 3 | 128 | 0x10000000, "", "Luke has learned\nMirror Resonance"});
    s.wait(180);
    s.command(0x3F3u, {23, 0});
    s.command(0x435u, {0});
    s.closed();
    s.command(0x482u, {0, 110, 120});
    s.note("In battle, press the right stick (R3):\nAsch fights in Luke's place for 30 seconds.\nIt takes 40 TP. Press again to call Luke back.");
    s.fadeOut(20);
    s.remove(kLuke), s.remove(kMieu);
    s.set(kLight, 0);
    s.command(0x3F1u, {kMachine}); // the area goes
    s.end(2060, kFloor, -745, 0);
    return s;
}

void write()
{
    se::Events a;
    a.name = "Luke's room";
    a.functions = 2215u, a.codeSize = 0x12CE30u, a.textSize = 0x1EAB1u, a.entered = 2206u;
    whenOpen(a.onEnter, [&] {
        a.onEnter.when(se::same(flag(kBegun), 0), [&] { // the bed's kind of object: nothing to see, one can speak to it
            a.onEnter.command(0x419u, {kSwords, -185, 0, -92, 0, 11, 0, 0});
            a.onEnter.command(0x426u, {kSwords, 17, 5});
        });
    });
    a.triggered.push_back({se::Talk, kSwords, room()});
    se::add(std::move(a));

    se::Events b;
    b.name = "Choral Castle, the machine";
    b.functions = 587u, b.codeSize = 0x6DD00u, b.textSize = 0x582Fu, b.entered = 571u;
    whenOpen(b.onEnter, [&] {
        b.onEnter.when(se::same(flag(kBegun), 1), [&] { // where the story's first visit has its scene
            b.onEnter.command(0x3EDu, {kMachine, 1230, -1200, -1353, 1230, -1200, -1012, 200});
        });
    });
    b.triggered.push_back({se::Area, kMachine, machine()});
    se::add(std::move(b));
}

// ---- The light of the scene, drawn as the arte's in a battle.
constexpr uint32_t kFrame = TOA_A(0x32E140u); // once a game frame (guide.cpp)
constexpr uint32_t kGamePtr = TOA_A(0x5D7808u), kVariables = TOA_A(0x5F4FC0u), kMapNow = TOA_A(0x5D7AE0u);
PS2Runtime::RecompiledFunction g_frame = nullptr;

void light(const uint8_t *rdram)
{
    auto r32 = [&](uint32_t a) {
        uint32_t v;
        std::memcpy(&v, rdram + (a & PS2_RAM_MASK), 4u);
        return v;
    };
    static uint32_t phase = 0u, frames = 0u;
    const uint32_t G = r32(kGamePtr), variables = r32(kVariables);
    const bool here = G != 0u && variables != 0u && static_cast<int32_t>(r32(kMapNow)) == kMachineMap && (r32(G + 0x3ACu) & 0xFFu) == 6u;
    const uint32_t now = here ? r32(variables + 8u * kLight + 4u) : 0u;
    if (now == 0u && phase == 0u)
        return;
    frames = now == phase ? frames + 1u : 0u;
    phase = now;
    battle_roster::Resonance r;
    r.named = false;
    r.shown = (phase == 1u && frames <= kGather + 240u) || (phase == 2u && frames <= kOpen); // white until the scene has changed under it
    r.gather = phase == 1u ? std::min(1.0f, static_cast<float>(frames) / kGather) : 1.0f;
    r.emerge = phase == 2u ? std::min(1.0f, static_cast<float>(frames) / kOpen) : 0.0f;
    r.camera[0] = r.camera[5] = r.camera[10] = 1.0f; // out of the middle of the picture, whatever the camera shows
    r.at[0] = 0.5f, r.at[1] = 0.52f, r.at[2] = 1.0f;
    battle_roster::showLight(r);
}

void frame(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    if (ctx->pc == kFrame)
        light(rdram);
    g_frame(rdram, ctx, runtime);
}
} // namespace

void install(PS2Runtime &runtime)
{
    write();
    g_frame = runtime.lookupFunction(kFrame);
    if (!g_frame || !runtime.replaceFunction(kFrame, &frame))
        std::fprintf(stderr, "[quest] no frame hook: the scene has no light\n");
}
#else
void install(PS2Runtime &) {}
#endif
} // namespace toa::mirror_quest
