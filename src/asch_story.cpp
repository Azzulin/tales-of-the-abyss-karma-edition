#include "asch_story.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "battle_roster.h"
#include "ps2_runtime.h"
#include "ram_guard.h"
#include "ps2_runtime_macros.h"
#include "runtime/ee_hold.h"
#include "script_events.h"
#include "script_scene.h"

namespace toa::asch_story
{
namespace
{
std::atomic<bool> g_active{false};
}
bool active() { return g_active.load(std::memory_order_relaxed); }

#if !(defined(TOA_REGION_JP) && TOA_REGION_JP)
namespace
{
using script_events::Function;
using script_events::Value;
using script_scene::flag;
using script_scene::kAsch;
using script_scene::kLuke;
using script_scene::kPlayer;
using script_scene::kStep;
using script_scene::Scene;
namespace se = script_events;

// Script variables no script of the game uses (0xE01 to 0xFFF; 0xF00 is the mirror quest's light).
constexpr uint32_t kState = 0xF10u; // 0 none; 1 the port keeps the game as it is (then 2); 2 the memory is lived; 4 make Asch as strong as Luke
                                    // (then 2); 5 his HP and TP full (then 2); 6 it ends: the port puts the game back (then 7); 7 Luke comes to, in
                                    // Sheridan (then 0); 8 it is let go of before its end: the game put back, nothing lived (then 0)
constexpr uint32_t kStage = 0xF11u; // inside the memory: 0 arrival, 1 the gate's guards beaten, 2 the ring's guards beaten, 3 the guardian beaten
constexpr uint32_t kFight = 0xF12u; // a formation: the port starts that battle from the field, then 0
constexpr uint32_t kLight = 0xF13u; // the port's light: 1 the waves gather, 2 the light opens
constexpr uint32_t kAnswer = 0xF14u;
constexpr uint32_t kThen = 3033990u; // the story's step while it is lived: the day of the descent. Not 3033999: at that step, in a
                                     // new game plus (flag 1000), the game's own silent scene of Asch in the tower (nor_d01 F356) plays and goes to Luke's room

// Who and what is put on the maps.
constexpr int32_t kGuard1 = 2401, kGuard2 = 2402, kGuard3 = 2403;
constexpr uint32_t kGuardsLine = 1910u, kRingLine = 1911u, kWorldExit = 1000u, kChamberExit = 1100u;
// The battles (the formations of the game's own enemies; the port scales them to Asch alone, below).
constexpr int32_t kGateGuards = 276, kRingGuards = 277, kGuardian = 96; // Oracle Knight, Rune, Brass; High Oracle Knight, Knight, Rune; Fonic Golem
constexpr int32_t kRadiationStage = 102, kRingStage = 101, kBossMusic = 90;

void scene(Scene &s) { s.light = kLight; }

struct Shot // a camera
{
    double x, y, z, down, facing;
};
void shot(Scene &s, const Shot &c, int32_t frames = 1) { s.camera(c.x, c.y, c.z, c.down, c.facing, frames); }
// A camera that looks at someone standing at x, y, z: from which side of them (degrees, as a facing), how far, how high over their feet, and
// the height it looks at (someone is about 170 high; the picture shows about 0.42 of the distance, top to bottom).
Shot from(double x, double y, double z, double side, double far, double high = 150, double look = 130)
{
    const double a = side * 3.14159265358979 / 180.0;
    return {x + far * std::sin(a), y + high, z + far * std::cos(a), std::atan2(high - look, far) * 180.0 / 3.14159265358979, side + 180.0};
}

// ---- Sheridan: the flight log on the hall's upper floor, by the old engineer's table.
constexpr double kLogX = 40, kLogY = 153, kLogZ = -610;
constexpr double kLukeX = 110, kLukeY = 153, kLukeZ = -560, kLukeFacing = -125;
constexpr double kBackX = 80, kBackZ = -530;           // where he walks on from: clear of the engineer at every step
constexpr Shot kHall{330, 320, -300, 9, -140}; // Luke from behind, the table
Shot atLuke(double side, double far) { return from(kLukeX, kLukeY, kLukeZ, kLukeFacing + side, far, 185, 122); }

// The old engineer stands by the table, where the scenes put Luke or their cameras (F287 of the map: he is 2210 up to step 4034080, 2160 later).
// He is away during a scene, and back in his place after one that does not leave the map.
constexpr int32_t kEngineer = 2210, kEngineerLater = 2160;
void engineerAway(Scene &s)
{
    for (const int32_t who : {kEngineer, kEngineerLater})
        s.when(script_scene::differs(se::command(0x41Bu, {who}), 0), [&] { s.command(0x41Cu, {who}); });
}
void engineerBack(Scene &s)
{
    const uint32_t old = s.model("mei95.npc");
    s.when(se::less(4034069, se::variable(kStep)), [&] {
        s.when(se::less(se::variable(kStep), 4034081), [&] { s.command(0x419u, {kEngineer, 164, 153, -551, -14, se::variable(old), 0, 0}); });
    });
    s.when(se::less(4034998, se::variable(kStep)), [&] { s.command(0x419u, {kEngineerLater, 4, 153, -572, 0, se::variable(old), 0, 0}); });
}

Function logbook()
{
    Scene s;
    scene(s);
    s.begin();
    const uint32_t luke = s.party(kLuke);
    s.put(kLuke, kLukeX, kLukeY, kLukeZ, kLukeFacing, luke);
    engineerAway(s);
    s.nearest(50);
    shot(s, kHall);
    s.fadeIn(15);
    s.wait(20);
    s.think("(Hm? A flight log...\nIt's the Albiore III's.)");
    s.note("ALBIORE III -- FLIGHT LOG\nBorrowed by: Asch\nDestination: the Radiation Gate");
    shot(s, atLuke(65, 220));
    s.think("(That's the same day the Outer Lands\ncame down. That's when he helped me...)");
    shot(s, atLuke(50, 280));
    s.think("(He never said a word about it.\nWhat happened to you out there, Asch?)");
    s.choice("Reach out through the link\nNot now");
    s.set(kAnswer, Scene::chosen());
    s.when(script_scene::differs(se::variable(kAnswer), 0), [&] {
        s.fadeOut(15);
        s.remove(kLuke);
        engineerBack(s);
        s.end(kBackX, kLukeY, kBackZ, static_cast<int32_t>(kLukeFacing));
    });
    s.when(se::same(se::variable(kAnswer), 0), [&] {
        shot(s, atLuke(58, 185));
        s.eyes(kLuke, "EYE_DEFAULT00_2");
        s.think("(He always reaches me whenever he wants.\nIf we really are the same...)\f(...then I should be able to reach him.)");
        s.ringing(kLuke);
        s.wait(40);
        s.ringingEnds();
        s.gather();
        // The port keeps the game as it is now; it comes back whole when the memory ends.
        s.set(kState, 1);
        s.wait(3);
        s.command(0x415u, {kAsch}); // Asch joins and leads, as the game's own scenes do it
        s.command(0x412u, {kAsch});
        s.set(kState, 4); // the port makes him the only one, with Luke's level and strength
        s.wait(3);
        s.set(kStep, static_cast<int32_t>(kThen));
        s.set(kStage, 0);
        s.remove(kLuke);
        s.command(0x46Cu, {1});
        s.command(0x403u, {kGateMap, -1601, -162, -2313, 31.8});
        s.library(24u);
    });
    return s;
}

// Luke comes to, where he stood.
Function awake()
{
    Scene s;
    scene(s);
    s.begin();
    const uint32_t luke = s.party(kLuke);
    s.put(kLuke, kLukeX, kLukeY, kLukeZ, kLukeFacing, luke);
    engineerAway(s);
    s.nearest(50);
    shot(s, kHall);
    s.music(79, 96, 360);
    s.fadeIn(20);
    s.wait(40);
    s.eyes(kLuke, "EYE_DEFAULT00_2");
    shot(s, atLuke(58, 185));
    s.think("(...That was Asch's memory.\nI was there, inside it.)");
    shot(s, atLuke(50, 280));
    s.think("(The Key came up through the Sephiroth,\nand he caught it, all by himself.)\f(And the Jewel... it was meant for me.\nI never even noticed.)");
    shot(s, atLuke(65, 220));
    s.think("(He went through all of that alone,\nand he never said a single word.)");
    s.eyes(kLuke, "EYE_DEFAULT00_OPEN");
    shot(s, kHall, 1);
    s.think("(...Thanks, Asch.\nFor back then, too.)");
    s.set(kState, 0);
    s.set(kLight, 0);
    s.flag(kSeen);
    s.fadeOut(20);
    s.remove(kLuke);
    engineerBack(s);
    s.end(kBackX, kLukeY, kBackZ, static_cast<int32_t>(kLukeFacing));
    return s;
}

// A battle begins once the scene is over and the party walks again: the port starts it from the field, as an enemy on the field would
// (the game's own scenes never start one inside themselves). What follows it runs from the map's loop: no map is entered again after it.
constexpr uint32_t kAfter = 0xF15u; // the scene that goes on after the battle the port starts: kFought + n until it is over, then n (won) or
                                    // kLost + n (lost or fled from), written by the port back on the field
constexpr uint32_t kLost = 20u, kFought = 40u;
// The battle's portraits: with flag 2003 the game takes Asch's in Luke's place (btl_face02.slz instead of 01); 45C(61) loads them again
// (0x22FC80). As its own scripts do where Asch is played (cap_i06_00). The flag goes with the kept game.
constexpr uint32_t kAschFaces = 2003u;
void faces(Scene &s) { s.command(0x45Cu, {61, 0}); }

void fight(Scene &s, int32_t formation, uint32_t after, double x, double y, double z, int32_t facing)
{
    s.musicAway();
    s.fadeOut(10);
    s.release();
    s.flag(kAschFaces);
    faces(s);
    s.set(kAfter, static_cast<int32_t>(kFought + after));
    s.set(kFight, formation);
    s.nearest(150);
    s.command(0x412u, {kPlayer}); // the scene's begin made Luke the one on the map (library 23), and its end is what undoes it
    s.command(0x46Cu, {1});
    s.command(0x424u, {kPlayer, x, y, z});
    s.command(0x41Fu, {kPlayer, 2, facing});
    s.command(0x406u, {});
}
Value after(uint32_t n) { return se::same(se::variable(kAfter), static_cast<int32_t>(n)); }

// The battle was lost, or fled from: it did not happen so. Again from its start, or the memory is let go of (the log can be read again).
Function again(int32_t formation, uint32_t then, double x, double y, double z, double facing, const std::function<void(Scene &)> &camera)
{
    Scene s;
    scene(s);
    s.set(kAfter, 0);
    s.begin();
    s.set(kState, 5);
    s.put(kAsch, x, y, z, facing, s.party(kAsch));
    camera(s);
    s.fadeIn(15);
    s.think("(No... That isn't how it went.\nAsch didn't fall here.)");
    s.choice("Live it again\nLet the memory go");
    s.set(kAnswer, Scene::chosen());
    const Scene before = s; // both ways take the same people away
    s.when(se::same(se::variable(kAnswer), 0), [&] {
        s.eyes(kAsch, "EYE_ANGRY00");
        s.say(kAsch, "...I'm not done yet!");
        fight(s, formation, then, x, y, z, static_cast<int32_t>(facing));
    });
    s.there = before.there, s.models = before.models, s.poses = before.poses;
    s.when(script_scene::differs(se::variable(kAnswer), 0), [&] {
        s.fadeOut(20);
        s.release();
        s.set(kState, 8);
        s.wait(3);
        faces(s);
        s.nearest(150);
        s.command(0x46Cu, {1});
        s.command(0x403u, {kSheridanMap, kLukeX, kLukeY, kLukeZ, kLukeFacing});
        s.library(24u);
    });
    return s;
}

// ---- The Radiation Gate: where the Albiore III came down.
constexpr double kGuardsX = -1480, kGuardsY = -150, kGuardsZ = -2210, kGuardsFacing = 40; // Asch, the column of light behind him (toward 180)
constexpr double kAhead1X = -1339, kAhead1Y = -138, kAhead1Z = -1945, kAhead2X = -1231, kAhead2Y = -127, kAhead2Z = -2042; // the two guards
Shot atLanding(double side, double far, double high = 150, double look = 130) { return from(kGuardsX, kGuardsY, kGuardsZ, kGuardsFacing + side, far, high, look); }
// The map keeps everyone nearly black before the light (0.2, F235); in the scenes their faces have to be seen.
void lit(Scene &s) { s.command(0x433u, {-1, 0.45, 0.45, 0.5}); }
constexpr double kEntryX = -202, kEntryY = 2924, kEntryZ = 2996, kEntryFacing = 270; // the ring's chamber, where the tower's exit leads
Function arrival()
{
    Scene s;
    scene(s);
    s.begin();
    const uint32_t asch = s.party(kAsch), knight = s.model("hum130.npc");
    const uint32_t crossed = s.pose("motion:ash00_h_p001.anm");
    s.put(kAsch, -1601, -162, -2313, 31.8, asch);
    lit(s);
    s.nearest(50);
    shot(s, atLanding(-35, 640, 220, 170));
    s.fadeIn(20);
    s.note("The Radiation Gate.\nThe day the Outer Lands descended.");
    s.walk(kAsch, kGuardsX, kGuardsY, kGuardsZ, 2);
    s.wait(70);
    s.turn(kAsch, kGuardsFacing);
    shot(s, atLanding(-32, 210));
    s.think("(The replica should be at the Absorption\nGate by now, facing Van.)", kAsch);
    s.think("(If the Outer Lands are going to come\ndown in one piece, someone has to be\nat this end of the Sephiroth.)", kAsch);
    s.musicAway();
    s.put(kGuard1, kAhead1X, kAhead1Y, kAhead1Z, 208, knight);
    s.put(kGuard2, kAhead2X, kAhead2Y, kAhead2Z, 236, knight);
    shot(s, from((kAhead1X + kAhead2X) / 2, kAhead1Y, (kAhead1Z + kAhead2Z) / 2, 200, 430, 170, 125));
    s.sign(kAsch, 5);
    s.music(80, 110, 60);
    s.sayAs(kGuard1, "Oracle Knight", "Halt! This Sephiroth is sealed\nby order of Commandant Grants!");
    s.sayAs(kGuard2, "Oracle Knight", "Wait, that red hair...\nIt's Asch the Bloody!");
    shot(s, atLanding(-48, 280));
    s.act(kAsch, crossed);
    s.say(kAsch, "So Van posted his dogs here, too.\nOf course he did.");
    shot(s, atLanding(160, 420, 200, 130));
    s.sayAs(kGuard1, "Oracle Knight", "The Commandant said the traitor might\ncome. Take him!");
    s.stand(kAsch);
    s.eyes(kAsch, "EYE_ANGRY00");
    shot(s, atLanding(-28, 180));
    s.say(kAsch, "Get out of my way.\nI don't have time for you.");
    fight(s, kGateGuards, 1u, kGuardsX, kGuardsY, kGuardsZ, static_cast<int32_t>(kGuardsFacing));
    return s;
}
Function afterGateGuards()
{
    Scene s;
    scene(s);
    s.set(kAfter, 0);
    s.begin();
    s.put(kAsch, kGuardsX, kGuardsY, kGuardsZ, kGuardsFacing, s.party(kAsch));
    lit(s);
    s.nearest(50);
    shot(s, atLanding(-32, 230));
    s.fadeIn(15);
    s.think("(Van knew someone would try to lower\nthe land. He's watching every gate.)", kAsch);
    shot(s, atLanding(-35, 640, 220, 170));
    s.think("(The passage ring is far below. If he left\nguards out here, there'll be more inside.)", kAsch);
    // The memory leaps over the way down (the tower's levels, 436 and 437, made for the whole party at the story's end).
    s.gather();
    s.release();
    s.set(kState, 5);
    s.wait(3);
    s.set(kStage, 1);
    s.set(kAfter, 4);
    s.command(0x412u, {kPlayer}); // as in fight(): the next map would be entered by Luke
    s.command(0x46Cu, {1});
    s.command(0x403u, {kRingMap, kEntryX, kEntryY, kEntryZ, kEntryFacing});
    s.library(24u);
    return s;
}
// In the ring's chamber, where the way down enters it: he walks from here.
Function below()
{
    Scene s;
    scene(s);
    s.set(kAfter, 0);
    s.command(0x405u, {});
    s.note("Deep inside the Radiation Gate.\nThe passage ring's chamber.");
    s.think("(There it is. The passage ring.\nAnd I hear footsteps down there...)", kAsch);
    s.command(0x406u, {});
    return s;
}

// ---- The ring's chamber, the walk down: the ring's guards.
constexpr double kLedgeX = -1628, kLedgeY = 1631, kLedgeZ = 833;
Function ringGuards()
{
    Scene s;
    scene(s);
    s.begin();
    const uint32_t asch = s.party(kAsch), knight = s.model("hum130.npc"), officer = s.model("hum120.npc");
    s.put(kAsch, kLedgeX, kLedgeY, kLedgeZ, 192.8, asch);
    s.put(kGuard1, -1600, 1631, 560, 0, officer);
    s.put(kGuard2, -1690, 1631, 600, 10, knight);
    s.put(kGuard3, -1540, 1631, 610, -10, knight);
    s.camera(-1250, 2010, 2079, 4, 196);
    s.fadeIn(15);
    s.music(80, 110, 60);
    s.sayAs(kGuard1, "High Oracle Knight", "Commander Asch. I had hoped you\nwould not come.");
    s.nearest(50);
    shot(s, from(kLedgeX, kLedgeY, kLedgeZ, 193 - 22, 210));
    s.say(kAsch, "Then you should have run\nwhen you saw me.");
    shot(s, from(-1600, kLedgeY, 560, 20, 330, 160, 125));
    s.sayAs(kGuard1, "High Oracle Knight", "The Commandant's orders are absolute.\nNo one touches this ring.\fForgive me, Commander.");
    s.eyes(kAsch, "EYE_ANGRY00");
    shot(s, from(kLedgeX, kLedgeY, kLedgeZ, 193 + 12, 180));
    s.say(kAsch, "Don't call me that.");
    s.command(0x3F1u, {static_cast<int32_t>(kGuardsLine)});
    fight(s, kRingGuards, 2u, kLedgeX, kLedgeY, kLedgeZ, 193);
    return s;
}
Function afterRingGuards()
{
    Scene s;
    scene(s);
    s.set(kAfter, 0);
    s.begin();
    s.put(kAsch, kLedgeX, kLedgeY, kLedgeZ, 192.8, s.party(kAsch));
    s.nearest(50);
    shot(s, from(kLedgeX, kLedgeY, kLedgeZ, 193 + 25, 230));
    s.fadeIn(15);
    s.think("(The ring is right below.\nNo more delays.)", kAsch);
    s.set(kState, 5);
    s.set(kStage, 2);
    s.command(0x3EDu, {static_cast<int32_t>(kRingLine), -71, 17, -1458, -9, 18, -1841, 200});
    s.fadeOut(10);
    s.release();
    s.end(kLedgeX, kLedgeY, kLedgeZ, 193);
    return s;
}

// ---- The passage ring: the link, the guardian, Lorelei's voice and the Key.
constexpr double kRingX = 59, kRingY = 6, kRingZ = 127, kRingFacing = -162.6;
// Cameras around Asch at the ring, chosen from pictures of each.
constexpr Shot kFront{-37, 156, -178, 8.2, 17.4};      // the column of light behind him
constexpr Shot kWide{-210, 506, -732, 26.4, 17.4};     // small in the middle of the ring
constexpr Shot kSide{-330, 175, 250, 3.5, 107.4};      // his profile
constexpr Shot kBehind{134, 206, 366, 15, -162.6};     // over his shoulder, the ring ahead
constexpr Shot kFace{8, 156, -35, 5.4, 17.4};          // close
constexpr Shot kLow{-61, 36, -255, -11.9, 17.4};       // from below, the light rising
constexpr Shot kAbove{59, 1200, -400, 66.2, 0};        // the ring's pattern from above
Function ring()
{
    Scene s;
    scene(s);
    s.begin();
    s.nearest(50);
    s.put(kAsch, kRingX, kRingY, kRingZ, kRingFacing, s.party(kAsch));
    shot(s, kWide);
    s.fadeIn(20);
    shot(s, kFront, 300);
    s.wait(120);
    shot(s, kBehind);
    s.think("(The passage ring. From here the Tree\nreaches all the way down to the core.)", kAsch);
    s.music(71, 110, 180);
    shot(s, kFace);
    s.think("(I can feel him... The replica.\nHe's fighting Van right now.)", kAsch);
    s.ringing(kAsch);
    s.wait(30);
    s.say(kAsch, "Ngh...! Don't you dare lose,\nyou useless copy!");
    s.ringingEnds();
    shot(s, kFront);
    s.think("(When he pours his Seventh Fonons into\nthat gate, the whole Tree will shake.)\f(I'll hold this end steady.\nJust this once.)", kAsch);
    shot(s, kAbove);
    s.gather();
    s.open();
    shot(s, kLow);
    s.shake(60, 120);
    s.sign(kAsch, 5);
    s.musicAway();
    s.say(kAsch, "What...?! The ring is reacting\nto the surge!");
    s.music(82, 110, 30);
    shot(s, kWide);
    s.shake(80, 90);
    s.say(kAsch, "A guardian?! One of Yulia's fon\nmachines... It's taking me for an intruder!");
    shot(s, kFace);
    s.eyes(kAsch, "EYE_ANGRY00");
    s.say(kAsch, "Fine. Come and get me,\nyou pile of scrap!");
    s.command(0x3F1u, {static_cast<int32_t>(kRingLine)});
    fight(s, kGuardian, 3u, kRingX, kRingY, kRingZ, static_cast<int32_t>(kRingFacing));
    return s;
}
Function theKey()
{
    Scene s;
    scene(s);
    s.set(kAfter, 0);
    s.set(kStage, 3);
    s.begin();
    s.nearest(50);
    s.put(kAsch, kRingX, kRingY, kRingZ, kRingFacing, s.party(kAsch));
    const uint32_t crossed = s.pose("motion:ash00_h_p001.anm");
    shot(s, kFront);
    s.fadeIn(20);
    s.wait(60);
    // Lorelei, as the game has its voice: in silence.
    shot(s, kAbove);
    s.lorelei("...Asch, Luke!\nI will send you the key!\nUse it to set me free!");
    shot(s, kFace);
    s.sign(kAsch, 5);
    s.say(kAsch, "Lorelei?!");
    shot(s, kAbove);
    s.lorelei("...One who would seize glory...\nis trying to capture me...");
    shot(s, kLow);
    s.shake(40, 120);
    s.gather();
    s.open();
    s.received("The Sword of Lorelei rises through\nthe Sephiroth into Asch's hand.");
    shot(s, kFace);
    s.say(kAsch, "This is... the Key of Lorelei?\nNo. Only half of it.");
    shot(s, kFront);
    s.say(kAsch, "The Jewel... Where's the Jewel?!");
    shot(s, kBehind);
    s.think("(It must have gone up through the other\ngate. The Absorption Gate...)\f(...where the replica is.)", kAsch);
    shot(s, kSide);
    s.act(kAsch, crossed);
    s.say(kAsch, "...Don't tell me that idiot\nlet it slip right past him.");
    shot(s, kAbove);
    s.lorelei("...I am being drawn... into him...\n...the one who would seize glory...");
    shot(s, kFace);
    s.stand(kAsch);
    s.say(kAsch, "Lorelei! ...Van?\nDon't tell me he's still alive!");
    s.wait(40);
    s.music(71, 96, 240);
    shot(s, kWide);
    shot(s, kFront, 600);
    s.think("(No answer. The voice is gone.)", kAsch);
    s.think("(Fine. If no one else will do it, I'll\nfind the Jewel and free you myself.)", kAsch);
    shot(s, kFace);
    s.say(kAsch, "...Hang in there, replica.\nYou're not finished yet, either.");
    s.wait(30);
    s.gather();
    // The memory ends: the port puts the game back as it was, and Luke comes to in Sheridan. The models go first: the variables that
    // name them are put back too.
    s.release();
    s.set(kState, 6);
    s.wait(3);
    faces(s);
    s.command(0x46Cu, {1});
    s.command(0x403u, {kSheridanMap, kLukeX, kLukeY, kLukeZ, kLukeFacing});
    s.library(24u);
    return s;
}

Value lived(uint32_t state) { return se::same(se::variable(kState), static_cast<int32_t>(state)); }
Value stage(uint32_t n) { return se::same(se::variable(kStage), static_cast<int32_t>(n)); }

void write()
{
    se::Events sheridan;
    sheridan.name = "Sheridan, the flight log";
    sheridan.functions = 2666u, sheridan.codeSize = 0x10CF20u, sheridan.textSize = 0x28AA6u, sheridan.entered = 2663u;
    {
        Function &f = sheridan.onEnter;
        const Function back = awake();
        f.when(lived(7u), [&] { f.include(back); });
        f.when(se::less(static_cast<int32_t>(kFirstStep - 1u), se::variable(kStep)), [&] {
            f.when(se::same(flag(kSeen), 0), [&] {
                f.when(lived(0u), [&] { // nothing to see, one can examine it (the bed's kind of object)
                    f.command(0x419u, {static_cast<int32_t>(kLog), kLogX, kLogY, kLogZ, 0, 11, 0, 0});
                    f.command(0x426u, {static_cast<int32_t>(kLog), 17, 5});
                });
            });
        });
    }
    sheridan.triggered.push_back({se::Talk, kLog, logbook()}); // a thing of this kind starts what speaking to it would
    se::add(std::move(sheridan));

    se::Events gate;
    gate.name = "Radiation Gate, the landing";
    gate.functions = 969u, gate.codeSize = 0x64190u, gate.textSize = 0xCD1Cu, gate.entered = 965u, gate.looped = 964u;
    {
        Function &f = gate.onEnter;
        f.when(lived(2u), [&] {
            for (const int32_t exit : {static_cast<int32_t>(kWorldExit), 1100, 1101, 1102, 1103}) // a memory has no way out but its end
                f.command(0x3F1u, {exit});
            const Function in = arrival();
            f.when(stage(0u), [&] { f.when(after(0u), [&] { f.include(in); }); });
        });
        const Function then = afterGateGuards();
        const Function lost = again(kGateGuards, 1u, kGuardsX, kGuardsY, kGuardsZ, kGuardsFacing, [](Scene &s) { lit(s), s.nearest(50), shot(s, atLanding(-32, 230)); });
        gate.onLoop.when(after(1u), [&] { gate.onLoop.include(then); });
        gate.onLoop.when(after(kLost + 1u), [&] { gate.onLoop.include(lost); });
    }
    se::add(std::move(gate));

    se::Events chamber;
    chamber.name = "Radiation Gate, the ring's chamber";
    chamber.functions = 929u, chamber.codeSize = 0x44AA0u, chamber.textSize = 0xA0C8u, chamber.entered = 913u, chamber.looped = 920u;
    {
        Function &f = chamber.onEnter;
        f.when(lived(2u), [&] {
            f.command(0x3F1u, {static_cast<int32_t>(kChamberExit)}); // next to where he enters
            f.when(stage(1u), [&] { f.command(0x3EDu, {static_cast<int32_t>(kGuardsLine), -1365, 1631, 1127, -2094, 1631, 1031, 200}); });
            f.when(stage(2u), [&] { f.command(0x3EDu, {static_cast<int32_t>(kRingLine), -71, 17, -1458, -9, 18, -1841, 200}); });
        });
        const Function in = below(), guards = afterRingGuards(), key = theKey();
        const Function guardsLost = again(kRingGuards, 2u, kLedgeX, kLedgeY, kLedgeZ, 193, [](Scene &s) { s.nearest(50), shot(s, from(kLedgeX, kLedgeY, kLedgeZ, 193 + 25, 230)); });
        const Function guardianLost = again(kGuardian, 3u, kRingX, kRingY, kRingZ, kRingFacing, [](Scene &s) { s.nearest(50), shot(s, kFront); });
        chamber.onLoop.when(after(4u), [&] { chamber.onLoop.include(in); });
        chamber.onLoop.when(after(kLost + 2u), [&] { chamber.onLoop.include(guardsLost); });
        chamber.onLoop.when(after(kLost + 3u), [&] { chamber.onLoop.include(guardianLost); });
        chamber.onLoop.when(after(2u), [&] { chamber.onLoop.include(guards); });
        chamber.onLoop.when(after(3u), [&] { chamber.onLoop.include(key); });
        // Tests (TOA_ASCH_TEST=4, 5): what walking over the two lines starts.
        Function meet = ringGuards(), reach = ring();
        chamber.onLoop.when(after(14u), [&] { chamber.onLoop.set(kAfter, 0), chamber.onLoop.include(meet); });
        chamber.onLoop.when(after(15u), [&] { chamber.onLoop.set(kAfter, 0), chamber.onLoop.include(reach); });
    }
    chamber.triggered.push_back({se::Area, kGuardsLine, ringGuards()});
    chamber.triggered.push_back({se::Area, kRingLine, ring()});
    se::add(std::move(chamber));
}


// ---- The port's side: the game kept and put back, Asch's strength, the battles, the light, the save.
constexpr uint32_t kFrame = TOA_A(0x32E140u); // once a game frame (guide.cpp)
constexpr uint32_t kSaveBuild = TOA_A(0x2E2850u); // (slot, menu): the save's data from the game's own (an allocation, then copies)
constexpr uint32_t kGamePtr = TOA_A(0x5D7808u), kVariablesPtr = TOA_A(0x5F4FC0u), kMapNow = TOA_A(0x5D7AE0u);
constexpr uint32_t kBattlePtr = TOA_A(0x5D86E0u), kRequestPtr = TOA_A(0x5D780Cu);
// What the save holds of the game (the builder reads no further) and of the scripts' variables; the map and the next map are left
// as they are when the game is put back, so that it changes to Sheridan by itself.
constexpr uint32_t kGameSize = 0x2A60u, kVariablesSize = 0x8000u, kWhereFrom = 0x3ACu, kWhereTo = 0x3E0u;
constexpr uint32_t kRecords = 0x690u, kRecordSize = 0x350u, kFlags = 0x58u;
constexpr uint32_t kActors = 0x99070u, kActorSize = 0x2D10u, kCount = 0x2290u, kOrder = 0x2292u, kFightState = 6u;

PS2Runtime::RecompiledFunction g_frame = nullptr, g_saveBuild = nullptr, g_spotWrite = nullptr;
uint8_t *g_rdram = nullptr;
std::vector<uint8_t> g_game, g_variables; // as it was when the memory began
uint32_t g_lastBattle = 0u;               // the formation the port started, for the scaling
bool g_scaled = false;
bool g_log = false;
char g_quick = 0; // TOA_ASCH_FIGHT (tests): "win", the enemies have 1 HP; "lose", until a battle is lost Asch has, then as "win"
bool g_strengthen = true; // TOA_ASCH_STRENGTH=0: Asch as the game's record has him (tests)

uint8_t *at(uint32_t a) { return g_rdram + (a & PS2_RAM_MASK); }
uint32_t r32(uint32_t a)
{
    uint32_t v;
    std::memcpy(&v, at(a), 4u);
    return v;
}
void w32(uint32_t a, uint32_t v) { std::memcpy(at(a), &v, 4u); }
bool pointer(uint32_t a) { return a >= 0x100000u && a < PS2_RAM_SIZE - 0x1000u; }
uint32_t variables() { return r32(kVariablesPtr); }
uint32_t variable(uint32_t n) { return r32(variables() + 8u * n + 4u); }
void setVariable(uint32_t n, uint32_t v) { w32(variables() + 8u * n + 4u, v); }

// Where the leader stands and how the camera looks: a save's builder writes them into the game data first (0x2C85C0), from the running
// scene. Done here as the memory begins, for a save made during it.
constexpr uint32_t kSceneAt = TOA_A(0x5D7AE4u), kSpotWrite = TOA_A(0x2C85C0u), kCameraMore = TOA_A(0x5E60DCu);
constexpr uint32_t kCamera = 0x4D848u, kCameraSize = 0x484u; // in the game data
std::vector<uint8_t> g_camera;
bool g_building = false;
void keepSpot(uint32_t G)
{
    g_camera.assign(at(G + kCamera), at(G + kCamera) + kCameraSize);
    const uint32_t scene = r32(kSceneAt), leader = pointer(scene) ? r32(scene + 0x104u) : 0u;
    if (!pointer(leader))
        return;
    std::memcpy(&g_game[0x3CCu], at(leader + 0x18u), 12u);
    std::memcpy(&g_game[0x3D8u], at(leader + 0x58u), 4u);
    if (const uint32_t c = r32(scene + 0xC4u); pointer(c))
        std::memcpy(&g_camera[0], at(c), 0x300u);
    std::memcpy(&g_camera[0x320u], at(scene + 0xDCu), 0x10u);
    std::memcpy(&g_camera[0x330u], at(scene + 0x20u), 0x10u);
    std::memcpy(&g_camera[0x400u], at(kCameraMore), 0x84u);
}

void keep(uint32_t G)
{
    g_game.assign(at(G), at(G) + kGameSize);
    keepSpot(G);
    g_variables.assign(at(variables()), at(variables()) + kVariablesSize);
    for (const uint32_t n : {kState, kStage, kFight, kLight, kAnswer, kAfter}) // a save made meanwhile holds the game before it, with none of these
        std::memset(g_variables.data() + 8u * n + 4u, 0, 4u);
    g_active.store(true, std::memory_order_relaxed);
    std::fprintf(stderr, "[asch] the memory begins: the game is kept (step %u, map %d)\n", r32(variables() + 8u * kStep + 4u),
                 static_cast<int32_t>(r32(kMapNow)));
}

void putBack(uint32_t G, bool lived)
{
    std::memcpy(at(G), g_game.data(), kWhereFrom);
    std::memcpy(at(G + kWhereTo), g_game.data() + kWhereTo, kGameSize - kWhereTo);
    std::memcpy(at(variables()), g_variables.data(), kVariablesSize);
    if (lived)
        at(G + kFlags + kSeen / 8u)[0] |= static_cast<uint8_t>(1u << (kSeen % 8u)), setVariable(kState, 7u), setVariable(kLight, 1u);
    g_game.clear(), g_variables.clear();
    g_active.store(false, std::memory_order_relaxed);
    std::fprintf(stderr, "[asch] the memory %s: the game is put back (step %u)\n", lived ? "ends" : "is let go of", r32(variables() + 8u * kStep + 4u));
}

// Asch with Luke's level and strength (what Luke wears counts), whole: as the resonance's Asch (battle_roster.cpp).
// Asch alone in the line-up. The game's command adds him after the others, and taking them out leaves him in a reserve's place with
// no one in the four active ones: a battle then opens with nobody and never ends loading.
// The field's leader is G+0x660 (and +0x65F): after a battle the field puts that one back on the map, whoever leads the line-up, and
// the game's 412 does not change it (Luke walked on after the first battle in the tower).
constexpr uint32_t kLineUp = 0x661u, kPlaces = 8u, kLeader = 0x65Fu;
void alone(uint32_t G)
{
    for (uint32_t i = 0; i < kPlaces; ++i)
        at(G + kLineUp + i)[0] = i == 0u ? 7u : 0u;
    at(G + kLeader)[0] = at(G + kLeader + 1u)[0] = 7u;
}

// HP and TP full: at each of the memory's stages, for its battles are balanced one by one, and when one is lived again.
void whole(uint32_t G)
{
    const uint32_t asch = G + kRecords + 6u * kRecordSize;
    w32(asch + 0x1Cu, r32(asch + 0x24u));
    w32(asch + 0x20u, r32(asch + 0x28u));
    w32(asch + 0x84u, 0u); // fallen (bit 0: a battle begun with it is lost at once) and the other states
}

void strengthen(uint32_t G)
{
    const uint32_t luke = G + kRecords, asch = G + kRecords + 6u * kRecordSize;
    at(asch + 0x10u)[0] = at(luke + 0x10u)[0];
    std::memcpy(at(asch + 0x18u), at(luke + 0x18u), 0x70u);
    whole(G);
    std::fprintf(stderr, "[asch] Asch at level %u, HP %u, TP %u\n", at(asch + 0x10u)[0], r32(asch + 0x1Cu), r32(asch + 0x20u));
}

// In the battle request: how the battle ended (0 won, 1 lost, 2 fled; the main loop at 0x119390 makes 1 the game over, unless bit 0 of
// +0x4B is set, which it clears after each battle).
constexpr uint32_t kOutcome = 0x28u, kMayLose = 0x4Bu;
void startBattle(uint32_t G, uint32_t formation)
{
    const uint32_t request = r32(kRequestPtr);
    if (!pointer(request))
        return;
    const bool boss = formation == static_cast<uint32_t>(kGuardian);
    w32(request + 8u, static_cast<uint32_t>(boss ? kRingStage : kRadiationStage));
    w32(request + 0xCu, formation);
    w32(request + 0x14u, boss ? static_cast<uint32_t>(kBossMusic) : 0u);
    w32(request + kOutcome, 0u);
    at(request + kMayLose)[0] |= 1u; // as the game's own battles that may be lost: back to the field, no game over
    w32(G + 0x3ACu, 0x80060008u); // the battle's mode, the field's as the one before
    g_lastBattle = formation, g_scaled = false;
    std::fprintf(stderr, "[asch] battle: formation %u\n", formation);
}

// The game's enemies were made for a party of four at their own level: here they meet Asch alone, at his. Their level is brought to
// his, then their HP made for one fighter's blows and their strength for one target's guard.
void scale(uint32_t B, uint32_t G)
{
    const uint32_t level = at(G + kRecords + 6u * kRecordSize + 0x10u)[0];
    const bool boss = g_lastBattle == static_cast<uint32_t>(kGuardian);
    const float health = boss ? 1.15f : 0.36f, strength = boss ? 1.85f : 0.9f;
    const uint32_t enemies = at(B + kCount + 1u)[0];
    for (uint32_t i = 0; i < enemies && i < 8u; ++i)
    {
        const uint32_t actor = B + kActors + (at(B + kOrder + 8u + i)[0] + 4u) * kActorSize, v = r32(actor + 0x2Cu);
        if (!pointer(v))
            continue;
        const uint32_t own = std::max(1u, r32(v));
        const float ratio = std::clamp((static_cast<float>(level) + 1.0f) / static_cast<float>(own), 0.6f, 2.5f);
        auto times = [&](uint32_t a, float f) { w32(a, std::max(1u, static_cast<uint32_t>(std::lround(static_cast<double>(r32(a)) * f)))); };
        const float hp = std::pow(ratio, 1.25f) * health;
        times(v + 4u, hp), times(v + 0xCu, hp);
        times(v + 0x14u, ratio * strength), times(v + 0x1Cu, ratio * strength); // physical and fonic attack
        times(v + 0x18u, ratio), times(v + 0x20u, ratio);                       // defences
        if (g_log)
            std::fprintf(stderr, "[asch] enemy %u: level %u to Asch's %u, HP %u, attack %u, defence %u\n", i, own, level, r32(v + 4u), r32(v + 0x14u),
                         r32(v + 0x18u));
        if (g_quick == 'w')
            w32(v + 4u, 1u);
    }
}
// TOA_ASCH_FIGHT=lose: at 1 HP the whole fight (left alone he eats an Apple Gel and wins).
void frail(uint32_t B)
{
    if (const uint32_t asch = r32(B + kActors + 0x2Cu); pointer(asch) && r32(asch + 4u) > 1u)
        w32(asch + 4u, 1u);
}

// The link's light over the scenes (as mirror_quest.cpp draws its own).
void light(uint32_t G)
{
    static uint32_t phase = 0u, frames = 0u, from = 0u;
    constexpr uint32_t kGather = 66u, kOpen = 44u, kHeld = 600u;
    const uint32_t map = r32(kMapNow);
    const bool field = (r32(G + 0x3ACu) & 0xFFu) == 6u;
    const bool here = field && (map == static_cast<uint32_t>(kSheridanMap) || map == static_cast<uint32_t>(kGateMap) || map == static_cast<uint32_t>(kRingMap));
    // The white holds while one map goes and the next comes, and opens there by itself.
    uint32_t now = here ? variable(kLight) : field && phase == 1u ? 1u : 0u;
    if (here && phase == 1u && now == 1u && map != from)
        now = 2u, setVariable(kLight, 2u);
    if (now == 0u && phase == 0u)
        return;
    if (now == 1u && phase != 1u)
        from = map;
    frames = now == phase ? frames + 1u : 0u;
    phase = now;
    if (phase == 2u && frames > kOpen) // over: else it would open again after the next battle
        setVariable(kLight, 0u), phase = 0u;
    battle_roster::Resonance r;
    r.named = false;
    r.shown = (phase == 1u && frames <= kGather + kHeld) || (phase == 2u && frames <= kOpen);
    r.gather = phase == 1u ? std::min(1.0f, static_cast<float>(frames) / kGather) : 1.0f;
    r.emerge = phase == 2u ? std::min(1.0f, static_cast<float>(frames) / kOpen) : 0.0f;
    r.camera[0] = r.camera[5] = r.camera[10] = 1.0f;
    r.at[0] = 0.5f, r.at[1] = 0.52f, r.at[2] = 1.0f;
    battle_roster::showLight(r);
}

// TOA_ASCH_TEST=N (tests): from the first walk on a field, the memory as if lived up to stage N (0 the landing, 1 the ring's chamber
// with its guards ahead, 2 the ring ahead, 3 right after the guardian; 4 and 5 the scenes the two lines start); 6 the whole of it, from Sheridan
// at the step it opens at, by the flight log (without a memory card: the game's story is left at that step); 7 right after the gate's guards.
int32_t g_test = -1;
void test(uint32_t G)
{
    static uint32_t frames = 0u;
    if (++frames < 120u)
        return;
    if (g_test == 6)
        setVariable(kStep, kFirstStep);
    else
    {
        keep(G);
        alone(G);
        if (g_strengthen)
            strengthen(G);
        setVariable(kState, 2u), setVariable(kStage, static_cast<uint32_t>(std::min(g_test, 2))), setVariable(kStep, kThen);
    }
    struct Place
    {
        int32_t map;
        float x, y, z, facing;
    };
    static constexpr Place kPlaces[] = {{kGateMap, -1601, -162, -2313, 31.8f}, {kRingMap, -202, 2924, 2996, 270}, {kRingMap, -1628, 1631, 833, 193},
                                         {kRingMap, 59, 6, 127, -162.6f},       {kRingMap, -1628, 1631, 833, 193}, {kRingMap, 59, 6, 127, -162.6f},
                                         {kSheridanMap, 100, 153, -575, -125},  {kGateMap, -1480, -150, -2210, 40}};
    const Place &p = kPlaces[std::clamp(g_test, 0, 7)];
    if (g_test >= 3 && g_test <= 5)
        setVariable(kAfter, g_test == 3 ? 3u : 10u + static_cast<uint32_t>(g_test));
    if (g_test == 4)
        setVariable(kStage, 1u);
    if (g_test == 7)
        setVariable(kStage, 0u), setVariable(kAfter, 1u);
    w32(G + 0x3C4u, static_cast<uint32_t>(p.map));
    std::memcpy(at(G + 0x3CCu), &p.x, 4u), std::memcpy(at(G + 0x3D0u), &p.y, 4u), std::memcpy(at(G + 0x3D4u), &p.z, 4u), std::memcpy(at(G + 0x3D8u), &p.facing, 4u);
    w32(G + 0x3C8u, r32(G + 0x3C8u) + 0x40u);
    std::fprintf(stderr, "[asch] test: the memory from stage %d, map %d\n", g_test, p.map);
    g_test = -1;
}

// TOA_ASCH_WHERE=FILE (tests, tools/play_plan.py "walk"): the map and the leader's place on the field, written a few times a second.
std::string g_where;
void tellWhere(uint32_t G)
{
    static uint32_t frames = 0u;
    if (g_where.empty() || ++frames % 6u != 0u || (r32(G + 0x3ACu) & 0xFFu) != 6u)
        return;
    const uint32_t scene = r32(TOA_A(0x5D7AE4u));
    if (!pointer(scene) || !pointer(r32(scene + 0xC0u)) || !pointer(r32(r32(scene + 0xC0u))))
        return;
    for (uint32_t node = r32(r32(r32(scene + 0xC0u)) + 4u), n = 0u; pointer(node) && n < 600u; node = r32(node + 12u), ++n)
        if (const uint32_t thing = r32(node); pointer(thing) && r32(thing + 0x14u) >= 1u && r32(thing + 0x14u) <= 7u)
        {
            float p[3];
            std::memcpy(p, at(thing + 0x18u), 12u);
            FILE *f = std::fopen(g_where.c_str(), "w");
            static bool told = false;
            if (!told)
                told = true, std::fprintf(stderr, "[asch] where: %s %s\n", g_where.c_str(), f ? "written" : "cannot be written");
            if (f)
                std::fprintf(f, "%d %.1f %.1f %.1f %u\n", static_cast<int32_t>(r32(kMapNow)), p[0], p[1], p[2], frames), std::fclose(f);
            return;
        }
}

void tick()
{
    const uint32_t G = r32(kGamePtr);
    if (!pointer(G) || !pointer(variables()))
        return;
    const uint32_t mode = r32(G + 0x3ACu) & 0xFFu, state = variable(kState);
    tellWhere(G);
    if (g_test >= 0 && mode == 6u && !g_active)
        return test(G);
    if (state == 1u && !g_active)
        keep(G), setVariable(kState, 2u);
    else if (state == 4u && g_active)
    {
        alone(G);
        if (g_strengthen)
            strengthen(G);
        setVariable(kState, 2u);
    }
    else if (state == 5u && g_active)
        whole(G), setVariable(kState, 2u);
    else if ((state == 6u || state == 8u) && g_active)
        putBack(G, state == 6u);
    else if (g_active && state != 2u)
    {
        // Another game was loaded (or the memory's game was lost and one was loaded): what was kept is not that game's.
        g_game.clear(), g_variables.clear();
        g_active.store(false, std::memory_order_relaxed);
        std::fprintf(stderr, "[asch] the memory was left (state %u): nothing put back\n", state);
    }
    if (!g_active)
    {
        if (mode == 6u)
            light(G);
        return;
    }
    // For the log: how long the fight itself lasted (not the results) and how Asch came out of it.
    static uint32_t battleFrames = 0u;
    if (const uint32_t B = mode == 8u ? r32(kBattlePtr) : 0u; pointer(B) && r32(B + 0x68u) == kFightState)
        ++battleFrames;
    else if (battleFrames != 0u)
    {
        const uint32_t asch = pointer(B) ? r32(B + kActors + 0x2Cu) : 0u;
        std::fprintf(stderr, "[asch] battle %u: the fight lasted %.1f s; Asch has HP %u of %u, TP %u\n", g_lastBattle, battleFrames / 60.0,
                     pointer(asch) ? r32(asch + 4u) : 0u, pointer(asch) ? r32(asch + 0xCu) : 0u, pointer(asch) ? r32(asch + 8u) : 0u);
        battleFrames = 0u, g_lastBattle = 0u;
    }
    // The battle is over and the field is back: which scene goes on.
    static bool fought = false;
    if (mode == 8u)
        fought = true;
    else if (mode == 6u && std::exchange(fought, false))
        if (const uint32_t request = r32(kRequestPtr), then = variable(kAfter); pointer(request) && then > kFought && then <= kFought + 3u)
        {
            const uint32_t outcome = r32(request + kOutcome);
            if (g_quick == 'l' && outcome == 1u)
                g_quick = 'w';
            setVariable(kAfter, then - kFought + (outcome == 0u ? 0u : kLost));
            std::fprintf(stderr, "[asch] the battle was %s\n", outcome == 0u ? "won" : outcome == 1u ? "lost" : "fled from");
        }
    if (mode == 6u)
    {
        // Half a second after the scene that asked for it has ended and the party walks.
        static uint32_t waited = 0u;
        if (const uint32_t formation = variable(kFight); formation == 0u)
            waited = 0u;
        else if (++waited >= 30u)
            waited = 0u, setVariable(kFight, 0u), startBattle(G, formation);
        g_scaled = false;
        light(G);
    }
    else if (mode == 8u && !g_scaled)
    {
        const uint32_t B = r32(kBattlePtr);
        if (pointer(B) && r32(B + 0x68u) == kFightState)
            scale(B, G), g_scaled = true;
    }
    if (const uint32_t B = r32(kBattlePtr); mode == 8u && g_quick == 'l' && pointer(B) && r32(B + 0x68u) == kFightState)
        frail(B);
}

void frame(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    if (ctx->pc == kFrame)
    {
        g_rdram = rdram, tick();
        if (g_test < 0 && active()) // TOA_RAM_GUARD (diagnosis): who writes where, during the memory too
            ram_guard::arm(rdram, ctx);
    }
    g_frame(rdram, ctx, runtime);
}

void spotWrite(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    if (ctx->pc == kSpotWrite && g_building) // the kept ones are in place
        ctx->pc = getRegU32(ctx, 31);
    else
        g_spotWrite(rdram, ctx, runtime);
}

// A save made while the memory is lived is the game as it was when it began: loaded, it is the game before the memory.
void saveBuild(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    const uint32_t G = r32(kGamePtr);
    if (ctx->pc != kSaveBuild || !g_active || !pointer(G) || g_game.size() != kGameSize)
        return g_saveBuild(rdram, ctx, runtime);
    // It copies and sums 48 KB: far over a hold's usual millisecond. Cut short, its second half was built from the memory's own data.
    const ps2x::EeHold hold(60000000u);
    const uint32_t home = getRegU32(ctx, 31);
    std::vector<uint8_t> game(at(G), at(G) + kGameSize), vars(at(variables()), at(variables()) + kVariablesSize),
        camera(at(G + kCamera), at(G + kCamera) + kCameraSize);
    std::memcpy(at(G), g_game.data(), kGameSize);
    std::memcpy(at(G + kCamera), g_camera.data(), kCameraSize);
    std::memcpy(at(variables()), g_variables.data(), kVariablesSize);
    g_building = true;
    g_saveBuild(rdram, ctx, runtime);
    g_building = false;
    std::memcpy(at(G + kCamera), camera.data(), kCameraSize);
    std::memcpy(at(G), game.data(), kGameSize);
    std::memcpy(at(variables()), vars.data(), kVariablesSize);
    if (ctx->pc != home)
        std::fprintf(stderr, "[asch] the save was not built in one go: it may hold the memory's own data\n");
    std::fprintf(stderr, "[asch] a save during the memory holds the game from before it (map %d, step %u)\n",
                 static_cast<int32_t>(g_game.size() >= 0x3C8u ? *reinterpret_cast<const uint32_t *>(&g_game[0x3C4u]) : 0u),
                 *reinterpret_cast<const uint32_t *>(&g_variables[8u * kStep + 4u]));
}
} // namespace

void install(PS2Runtime &runtime)
{
    const char *log = std::getenv("TOA_ASCH_LOG");
    g_log = log && *log == '1';
    const char *strength = std::getenv("TOA_ASCH_STRENGTH");
    g_strengthen = !(strength && *strength == '0');
    if (const char *f = std::getenv("TOA_ASCH_FIGHT"); f && (*f == 'w' || *f == 'l'))
        g_quick = *f;
    if (const char *w = std::getenv("TOA_ASCH_WHERE"); w && *w)
        g_where = w, std::fprintf(stderr, "[asch] the leader's place goes to %s\n", w);
    if (const char *t = std::getenv("TOA_ASCH_TEST"); t && *t)
        g_test = std::atoi(t);
    write();
    g_frame = runtime.lookupFunction(kFrame);
    g_saveBuild = runtime.lookupFunction(kSaveBuild);
    g_spotWrite = runtime.lookupFunction(kSpotWrite);
    if (!g_frame || !runtime.replaceFunction(kFrame, &frame))
        std::fprintf(stderr, "[asch] no frame hook: the side story cannot run\n");
    if (!g_saveBuild || !g_spotWrite || !runtime.replaceFunction(kSaveBuild, &saveBuild) || !runtime.replaceFunction(kSpotWrite, &spotWrite))
        std::fprintf(stderr, "[asch] no save hook\n");
}
#else
void install(PS2Runtime &) {}
#endif
} // namespace toa::asch_story
