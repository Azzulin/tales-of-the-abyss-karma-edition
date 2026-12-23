#include "asch_story.h"

#include <cmath>
#include <functional>
#include <string>
#include <utility>

#include "script_events.h"
#include "script_scene.h"
#include "story_memory.h"

namespace toa::asch_story
{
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
using script_scene::from;
using script_scene::Scene;
using script_scene::shot;
using script_scene::Shot;
namespace se = script_events;
using story_memory::kAfter;
using story_memory::kAnswer;
using story_memory::kFight;
using story_memory::kFought;
using story_memory::kLight;
using story_memory::kLost;
using story_memory::kStage;
using story_memory::kState;
using story_memory::kWhich;
constexpr uint32_t kNumber = 0u; // which story

constexpr uint32_t kThen = 3033990u; // the story's step while it is lived: the day of the descent. Not 3033999: at that step, in a
                                     // new game plus (flag 1000), the game's own silent scene of Asch in the tower (nor_d01 F356) plays and goes to Luke's room

// Who and what is put on the maps.
constexpr int32_t kGuard1 = 2401, kGuard2 = 2402, kGuard3 = 2403;
constexpr uint32_t kGuardsLine = 1910u, kRingLine = 1911u, kWorldExit = 1000u, kChamberExit = 1100u;
// The battles (the formations of the game's own enemies; the port scales them to Asch alone, below).
constexpr int32_t kGateGuards = 276, kRingGuards = 277, kGuardian = 96; // Oracle Knight, Rune, Brass; High Oracle Knight, Knight, Rune; Fonic Golem
constexpr uint32_t kRadiationStage = 102, kRingStage = 101, kBossMusic = 90;

void scene(Scene &s) { s.light = kLight; }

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
    s.unfinished();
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
        s.set(kWhich, static_cast<int32_t>(kNumber));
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
        f.when(lived(7u), [&] { f.when(se::same(se::variable(kWhich), static_cast<int32_t>(kNumber)), [&] { f.include(back); }); });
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
} // namespace

void install()
{
    write();
    story_memory::Story s;
    s.number = kNumber, s.name = "asch", s.seen = kSeen, s.firstStep = kFirstStep, s.then = kThen;
    s.maps = {kSheridanMap, kGateMap, kRingMap};
    s.battles = {{kGateGuards, kGateGuards, kRadiationStage, 0u, 0.36f, 0.9f}, {kRingGuards, kRingGuards, kRadiationStage, 0u, 0.36f, 0.9f}, {kGuardian, kGuardian, kRingStage, kBossMusic, 1.15f, 1.85f}};
    // 0 the landing, 1 the ring's chamber with its guards ahead, 2 the ring ahead, 3 right after the guardian, 4 and 5 the scenes the two lines start, 6 the
    // whole of it, from Sheridan at the step it opens at, by the flight log, 7 right after the gate's guards.
    s.tests = {{kGateMap, -1601, -162, -2313, 31.8f, 0u, 0u}, {kRingMap, -202, 2924, 2996, 270, 1u, 0u},      {kRingMap, -1628, 1631, 833, 193, 2u, 0u},
               {kRingMap, 59, 6, 127, -162.6f, 2u, 3u},       {kRingMap, -1628, 1631, 833, 193, 1u, 14u},     {kRingMap, 59, 6, 127, -162.6f, 2u, 15u},
               {kSheridanMap, 100, 153, -575, -125, 0u, 0u, false}, {kGateMap, -1480, -150, -2210, 40, 0u, 1u}};
    story_memory::add(std::move(s));
}
#else
void install() {}
#endif
} // namespace toa::asch_story
