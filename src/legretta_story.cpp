#include "legretta_story.h"

#include <functional>
#include <utility>

#include "script_events.h"
#include "script_scene.h"
#include "story_memory.h"

namespace toa::legretta_story
{
#if !(defined(TOA_REGION_JP) && TOA_REGION_JP)
namespace
{
namespace se = script_events;
using namespace story_memory;
using script_scene::flag;
using script_scene::from;
using script_scene::kLuke;
using script_scene::kPlayer;
using script_scene::kStep;
using script_scene::Scene;
using script_scene::shot;
using script_scene::Shot;
using se::Function;
using se::Value;

constexpr uint32_t kNumber = 1u;     // which story
constexpr uint32_t kThen = 1001500u; // the story's step while it is lived: before the party comes to Daath or to Yulia City

// She lives in Asch's place: his record, with Luke's strength, and her own model in his model's place on the maps (story_memory.cpp).
constexpr int32_t kHer = script_scene::kAsch, kVan = 8, kTear = 2, kMan1 = 2401, kMan2 = 2402, kMan3 = 2403;
constexpr const char *kGiselle = "Giselle", *kLegretta = "Legretta", *kVanName = "Van", *kTearName = "Tear";
constexpr uint32_t kPupilModel = script_scene::kModel + 9u;
constexpr uint32_t kDoor = 1100u, kBook = 2394u, kFlowers = 2396u, kAltarLine = 1912u; // exits; what can be examined; the line in the nave

// The battles. Fighters by the numbers of the game's enemies; the first is hers.
constexpr uint16_t kLegrettaFighter = 274u, kVanFighter = 281u, kKnight = 46u, kSwordsman = 43u, kRune = 57u, kAssassin = 33u;
enum Fight : uint32_t { Archive = 1u, Attempt = 2u, Assassins = 3u, Reformists = 4u };
enum After : uint32_t { AfterArchive = 1u, AfterAttempt = 2u, AfterAssassins = 3u, AfterReformists = 4u, Arrived = 10u, Gallery = 18u };

Value lived(uint32_t state) { return se::same(se::variable(kState), static_cast<int32_t>(state)); }
Value stage(uint32_t n) { return se::same(se::variable(kStage), static_cast<int32_t>(n)); }
Value after(uint32_t n) { return se::same(se::variable(kAfter), static_cast<int32_t>(n)); }
Value ours() { return se::same(se::variable(kWhich), static_cast<int32_t>(kNumber)); }
Value chose(int32_t n) { return se::same(se::variable(kAnswer), n); }

struct Spot // where someone stands
{
    double x, y, z, facing;
};
Shot at(const Spot &p, double side, double far, double high = 150, double look = 130) { return from(p.x, p.y, p.z, p.facing + side, far, high, look); }

// Van is a head taller than the others.
Shot atVan(const Spot &p, double side, double far) { return from(p.x, p.y, p.z, p.facing + side, far * 1.1, 195, 172); }

struct Tale : Scene // what this story's scenes share
{
    Tale() { light = kLight; }
    void put(int32_t who, const Spot &p, uint32_t model) { Scene::put(who, p.x, p.y, p.z, p.facing, model); }
    uint32_t herself() { return model("boc020.npc"); }
    // Her two guns in her hands (as the game's own scenes of her), and put away.
    void guns()
    {
        const uint32_t right = pose("motion:boc020_4150.kkd"), left = pose("motion:boc020_4173.kkd");
        command(0x49Eu, {kHer, 1, se::variable(right)});
        command(0x49Eu, {kHer, 0, se::variable(left)});
    }
    void noGuns() { command(0x49Fu, {kHer, 0}), command(0x49Fu, {kHer, 1}); }
    void her(const char *text) { sayAs(kHer, kGiselle, text); }
    void van(const char *text) { sayAs(kVan, kVanName, text); }
    void tear(const char *text) { sayAs(kTear, kTearName, text); }
    void inside(const char *text) { thinkAs(kGiselle, text); }
    void sound(int32_t number) { command(0x498u, {number, 100, 64}); }
    // The letter: her voice over the black screen, as in the game's own scenes of it. The screen has to be black already.
    void letter(const char *text) { command(0x434u, {0, 8192, 0, 2203, "Legretta's letter", text}), closed(); }
    void black()
    {
        command(0x408u, {0, 20});
        command(0x45Cu, {64, 0});
        wait(20);
    }
    void light1(double r, double g, double b) { command(0x433u, {-1, r, g, b}); }
    // To another place of the memory. The screen is black; everyone was let go.
    void leapTo(int32_t map, const Spot &p, uint32_t next)
    {
        release();
        set(kState, 5);
        wait(3);
        set(kStage, static_cast<int32_t>(next));
        set(kAfter, static_cast<int32_t>(Arrived));
        command(0x412u, {kPlayer});
        command(0x46Cu, {1});
        command(0x403u, {map, p.x, p.y, p.z, p.facing});
        library(24u);
    }
    // A battle begins once the scene is over and she walks again; the port starts it.
    void fight(uint32_t battle, uint32_t then, const Spot &p)
    {
        musicAway();
        fadeOut(10);
        release();
        set(kAfter, static_cast<int32_t>(kFought + then));
        set(kFight, static_cast<int32_t>(battle));
        nearest(150);
        command(0x412u, {kPlayer});
        command(0x46Cu, {1});
        command(0x424u, {kPlayer, p.x, p.y, p.z});
        command(0x41Fu, {kPlayer, 2, static_cast<int32_t>(p.facing)});
        command(0x406u, {});
    }
    void walkOn(const Spot &p) // the scene is over; she walks from here
    {
        fadeOut(10);
        release();
        command(0x412u, {kPlayer});
        end(p.x, p.y, p.z, static_cast<int32_t>(p.facing));
    }
    // Two ways that take the same people away.
    void either(const std::function<void()> &first, const std::function<void()> &second)
    {
        const std::set<int32_t> thereNow = there;
        const uint32_t modelsNow = models, posesNow = poses;
        when(chose(0), first);
        there = thereNow, models = modelsNow, poses = posesNow;
        when(script_scene::differs(se::variable(kAnswer), 0), second);
    }
    void ask(const char *answers) { choice(answers), set(kAnswer, chosen()); }
};

// ---- The present: the garden, and the sheet behind the lid.
constexpr Spot kLukeHere{235, 0, -106, -70}, kTearHere{60, 0, -190, 60}, kSheetAt{104, 0, -99, -18};

// Tear stands among the flowers, to be spoken with: until the sheet is read she is there.
void waits(Function &f)
{
    f.command(0x419u, {static_cast<int32_t>(kSheet), kSheetAt.x, kSheetAt.y, kSheetAt.z, kSheetAt.facing, se::variable(kPupilModel), 0, 0});
}
Function sheet()
{
    Tale s;
    s.begin();
    s.command(0x41Cu, {static_cast<int32_t>(kSheet)});
    s.put(kLuke, kLukeHere, s.party(kLuke));
    s.put(kTear, kTearHere, s.party(kTear));
    s.nearest(50);
    shot(s, at(kTearHere, 40, 420, 190, 110));
    s.fadeIn(20);
    s.wait(20);
    s.say(kTear, "Luke... I was cleaning the pendant.\nThe lid is thicker than it should be.");
    shot(s, at(kLukeHere, 25, 220));
    s.say(kLuke, "There's something behind it?");
    shot(s, at(kTearHere, 15, 200));
    s.say(kTear, "Another sheet, folded very small.\nIt's her handwriting.");
    s.say(kTear, "But it isn't addressed to me.\nI don't think it's addressed to anyone.");
    shot(s, at(kLukeHere, 25, 220));
    s.think("(Something Legretta wrote,\nand never meant to send...)");
    s.unfinished();
    s.choice("Read it with her\nLeave it for now");
    s.set(kAnswer, Scene::chosen());
    s.either(
        [&] {
            shot(s, at(kTearHere, 15, 170));
            s.say(kTear, "\"Before I was Legretta,\nI had another name...\"");
            s.set(kWhich, static_cast<int32_t>(kNumber));
            s.set(kState, 1);
            s.wait(3);
            s.command(0x415u, {kHer});
            s.command(0x412u, {kHer});
            s.set(kState, 4);
            s.wait(3);
            s.set(kStep, static_cast<int32_t>(kThen));
            s.black();
            s.letter("My name was Giselle Oslo.\nI had a brother.\f"
                     "I will not write about him here.\nIf I began, I would not stop.\f"
                     "So I will write about a bullet.");
            s.leapTo(kLibraryMap, {0, 0, 0, 180}, 0u);
        },
        [&] {
            s.say(kTear, "...You're right.\nIt can wait. It has waited this long.");
            s.fadeOut(15);
            s.release();
            waits(s);
            s.end(kLukeHere.x, kLukeHere.y, kLukeHere.z, static_cast<int32_t>(kLukeHere.facing));
        });
    return s;
}

Function present()
{
    Tale s;
    s.begin();
    s.put(kLuke, kLukeHere, s.party(kLuke));
    s.put(kTear, kTearHere, s.party(kTear));
    s.nearest(50);
    shot(s, at(kTearHere, 40, 420, 190, 110));
    s.music(71, 96, 240);
    s.fadeIn(30);
    s.wait(40);
    shot(s, at(kTearHere, 15, 200));
    s.say(kTear, "...That's where it ends.");
    s.say(kTear, "She never wrote his name.\nHer brother's. Not once.");
    shot(s, at(kLukeHere, 25, 220));
    s.say(kLuke, "Maybe that was the one thing\nshe couldn't give away.");
    shot(s, at(kTearHere, -20, 180));
    s.when(se::same(se::variable(kThought), 1), [&] {
        s.say(kTear, "She believed in the world\nmy brother wanted.");
        s.say(kTear, "I couldn't follow her there.\nBut I know now it wasn't blind.\nShe looked at it, and she chose it.");
    });
    s.when(script_scene::differs(se::variable(kThought), 1), [&] {
        s.say(kTear, "She came there to die with him.\nAnd she decided to live instead.");
        s.say(kTear, "Even if it was at his side...\nI'm glad I got to meet the person\nwho made that choice.");
    });
    shot(s, at(kLukeHere, 25, 220));
    s.say(kLuke, "Tear...");
    shot(s, at(kTearHere, 15, 170));
    s.say(kTear, "\"Follow your own ideals.\"\nI thought it was an order.\f"
                 "It was what she'd learned.\nThe hard way.");
    shot(s, at(kTearHere, 40, 420, 190, 110), 1);
    s.say(kTear, "...I will, Major.");
    s.wait(40);
    s.set(kState, 0);
    s.set(kLight, 0);
    s.set(kWhich, 0);
    s.set(kThought, 0);
    s.flag(kSeen);
    s.fadeOut(30);
    s.release();
    s.end(kLukeHere.x, kLukeHere.y, kLukeHere.z, static_cast<int32_t>(kLukeHere.facing));
    return s;
}

// A battle lost: it did not go so. Again from its start, or the sheet is folded again (it can be read another time).
Function again(uint32_t battle, uint32_t then, const Spot &p, const char *line)
{
    Tale s;
    s.set(kAfter, 0);
    s.begin();
    s.set(kState, 5);
    s.put(kHer, p, s.herself());
    s.nearest(50);
    shot(s, at(p, 25, 230));
    s.fadeIn(15);
    s.inside("(...No. I did not fall here.)");
    s.choice("Stand up\nFold the letter");
    s.set(kAnswer, Scene::chosen());
    s.either([&] { s.her(line), s.fight(battle, then, p); },
             [&] {
                 s.fadeOut(20);
                 s.release();
                 s.set(kState, 8);
                 s.wait(3);
                 s.nearest(150);
                 s.command(0x46Cu, {1});
                 s.command(0x403u, {kGardenMap, kLukeHere.x, kLukeHere.y, kLukeHere.z, kLukeHere.facing});
                 s.library(24u);
             });
    return s;
}

// ---- 1. The archive, at night. A soldier with no name.
constexpr Spot kShelf{84, 0, -420, -90}, kBookAt{36, 0, -430, 0}; // the aisle right of the middle shelf: the camera only fits along it
void night(Tale &s) { s.light1(0.34, 0.36, 0.52); }

Function archiveIn()
{
    Tale s;
    s.set(kAfter, 0);
    s.command(0x405u, {});
    night(s);
    s.note("Daath, the cathedral's library.\nLong past midnight.");
    s.inside("(Third row, behind the prayer books.\nThat is where they keep what the\nfaithful are not told.)");
    s.command(0x406u, {});
    return s;
}
Function caught()
{
    Tale s;
    s.begin();
    const uint32_t her = s.herself(), knight = s.model("hum130.npc");
    s.put(kHer, kShelf, her);
    night(s);
    s.nearest(50);
    shot(s, from(kShelf.x, 0, kShelf.z, 172, 320, 190, 120));
    s.fadeIn(15);
    s.inside("(Closed. Sealed twice.\nThis is the one.)");
    s.musicAway();
    s.put(kMan1, {45, 0, -150, 175}, knight);
    s.put(kMan2, {125, 0, -120, 185}, knight);
    s.sound(42);
    shot(s, from(85, 0, -130, 186, 235, 170, 125));
    s.music(80, 110, 60);
    s.sayAs(kMan1, "Oracle Knight", "Who's there?! The Closed Score\nis forbidden to the ranks!");
    s.turn(kHer, 0);
    s.sayAs(kMan2, "Oracle Knight", "One of ours...?\nName and unit, soldier!");
    shot(s, from(kShelf.x, 0, kShelf.z, -10, 190));
    s.sayAs(kHer, "Soldier", "...You would not know the unit.\nThere is no one left in it.");
    shot(s, from(85, 0, -130, 176, 235, 170, 125));
    s.sayAs(kMan1, "Oracle Knight", "Take her!");
    s.guns();
    shot(s, from(kShelf.x, 0, kShelf.z, 8, 165));
    s.sayAs(kHer, "Soldier", "I only came to read.\nDon't make me do this.");
    s.fight(Archive, AfterArchive, {kShelf.x, kShelf.y, kShelf.z, 0});
    return s;
}
Function theScore()
{
    Tale s;
    s.set(kAfter, 0);
    s.begin();
    s.put(kHer, kShelf, s.herself());
    night(s);
    s.nearest(50);
    shot(s, from(kShelf.x, 0, kShelf.z, 172, 320, 190, 120));
    s.fadeIn(20);
    s.wait(30);
    s.note("THE CLOSED SCORE\n\"North of Chesedonia, the soldiers of\nLorelei shall be swallowed by the war.\f"
           "Not one of them shall return.\"");
    s.turn(kHer, 0);
    shot(s, from(kShelf.x, 0, kShelf.z, -8, 190));
    s.sayAs(kHer, "Soldier", "...Not one of them.");
    s.inside("(It was written.\nSomeone sat here and read it.\nThen went and signed the order.)");
    s.note("The marching order lies folded\nin the same page. It is signed:\nVan Grants.");
    shot(s, from(kShelf.x, 0, kShelf.z, 8, 140, 155, 145));
    s.wait(30);
    s.sayAs(kHer, "Soldier", "Van... Grants.");
    s.musicAway();
    s.black();
    s.wait(30);
    s.leapTo(kCityMap, {-76, 2, -4422, 170}, 1u);
    return s;
}

// ---- 2. The attempt: the canon's own place and places (yur_t00e F979).
constexpr Spot kHerCity{-52, 2, -4802, 172}, kVanCity{-35, 2, -5060, -5}, kVanFar{-8, 2, -5084, 165};
void dusk(Tale &s) { s.light1(0.55, 0.51, 0.35); }

Function attempt()
{
    Tale s;
    s.set(kAfter, 0);
    s.begin();
    const uint32_t her = s.herself(), van = s.model("van00_h.npc");
    s.put(kHer, {-76, 2, -4422, 170}, her);
    s.put(kVan, kVanFar, van);
    s.guns();
    dusk(s);
    shot(s, {-364, 367, -5641, 8, 26});
    s.fadeIn(5);
    shot(s, {-365, 248, -5642, 9, 26}, 90);
    s.sayAs(kHer, kGiselle, "Van Grants!\nFor my brother!");
    s.music(80, 118, 30);
    s.walk(kHer, -53, 2, -4585, 4);
    shot(s, {-251, 238, -5704, 8, 28}, 60);
    s.wait(45);
    s.turn(kVan, -5);
    s.wait(15);
    s.nearest(50);
    shot(s, from(kVanFar.x, kVanFar.y, kVanFar.z, -20, 231, 195, 172));
    s.van("...Not much of an ambush,\nif you call out first.");
    s.fight(Attempt, AfterAttempt, kHerCity);
    return s;
}
Function afterAttempt()
{
    Tale s;
    s.set(kAfter, 0);
    s.begin();
    const uint32_t her = s.herself(), van = s.model("van00_h.npc");
    s.put(kHer, kHerCity, her);
    s.put(kVan, kVanCity, van);
    s.act(kHer, s.pose("motion:boc020_e008.anm"), 1);
    dusk(s);
    s.nearest(50);
    shot(s, {-493, 184, -5523, 3, 38});
    s.fadeIn(20);
    s.wait(30);
    s.her("Ugh...!");
    shot(s, atVan(kVanCity, 20, 230));
    s.van("An Oracle Knight. And one who has\nread the Closed Score.\f"
          "For a common soldier,\nthe penalty for that is death.");
    shot(s, at(kHerCity, 25, 230, 120, 80));
    s.her("Then get on with it!\nYou had no trouble with the others!\f"
          "You read it. You knew.\nAnd you still let them march!");
    shot(s, atVan(kVanCity, -15, 180));
    s.van("I knew.");
    s.wait(20);
    s.van("...Do you hate me?");
    shot(s, at(kHerCity, 10, 170, 110, 85));
    s.her("With everything I have left.");
    shot(s, atVan(kVanCity, 20, 230));
    s.van("Then be my adjutant.\f"
          "Stand at my side. Wait for an opening.\nKill me whenever you are able.");
    shot(s, at(kHerCity, 25, 230, 120, 80));
    s.her("...Are you making fun of me?");
    shot(s, atVan(kVanCity, -15, 180));
    s.van("I want to see whether one life\ncan defeat the Score.\nMine will do.");
    s.stand(kHer);
    s.wait(40);
    shot(s, at(kHerCity, 15, 170));
    s.her("You'll regret this.");
    s.note("One round is left in the chamber.\nShe does not take it out.");
    s.her("This one is yours.\nI'm only keeping it for you.");
    shot(s, {-457, 395, -5476, 1, 38}, 190);
    s.van("Heh... I look forward to it.");
    s.musicAway();
    s.black();
    s.letter("And so I became Van's adjutant.\f"
             "Every morning I loaded that one bullet.\nEvery night I took it out,\nand set it where I could see it.\f"
             "It was all I had left of him.");
    s.leapTo(kOfficeMap, {0, 0, 50, 180}, 2u);
    return s;
}

// ---- 3. The adjutant: his back.
constexpr Spot kVanWindow{0, 0, -330, 180}, kHerDesk{20, 0, -130, 180};
Function officeIn()
{
    Tale s;
    s.set(kAfter, 0);
    s.begin();
    const uint32_t her = s.herself(), van = s.model("van00_h.npc");
    s.put(kHer, {0, 0, 50, 180}, her);
    s.put(kVan, kVanWindow, van);
    s.nearest(50);
    shot(s, from(0, 0, 50, 10, 330, 200, 120));
    s.fadeIn(20);
    s.note("Daath, the Commandant's office.\nThe twenty-third day.");
    s.walk(kHer, kHerDesk.x, kHerDesk.y, kHerDesk.z, 2);
    s.wait(50);
    s.her("The reports from the front,\nCommandant.");
    shot(s, atVan(kVanWindow, 160, 260));
    s.van("Leave them on the desk.");
    shot(s, at(kHerDesk, 88, 200));
    s.inside("(He hasn't turned around.\nNo guards. The door is closed.)\f"
             "(His hand is nowhere near his sword.)");
    s.ask("Aim at him\nPut the reports down");
    s.either(
        [&] {
            s.guns();
            s.act(kHer, s.pose("motion:boc020_e012.anm"));
            s.wait(30);
            shot(s, from(kHerDesk.x, kHerDesk.y, kHerDesk.z, 20, 190, 175, 140));
            s.inside("(One bullet. Four steps.\nI could not miss if I tried.)");
            shot(s, atVan(kVanWindow, 172, 220));
            s.wait(60);
            shot(s, at(kHerDesk, 88, 140, 155, 145));
            s.inside("(...No. This is too easy.)\f(He wouldn't even know why.\nI want him to turn around.\nI want him to be sorry.)");
            s.stand(kHer);
            s.noGuns();
        },
        [&] {
            s.inside("(...Not in the back.)\f(He would not even know why.\nI want him to be sorry first.)");
        });
    s.wait(20);
    shot(s, atVan(kVanWindow, 160, 260));
    s.van("Four seconds.");
    shot(s, at(kHerDesk, 88, 200));
    s.sign(kHer, 5);
    s.her("...What?");
    s.turn(kVan, 0);
    s.wait(25);
    shot(s, from(kVanWindow.x, kVanWindow.y, kVanWindow.z, 15, 220, 195, 172));
    s.van("Between your last step and your\nbreathing again. I counted.\f"
          "What stopped you?");
    shot(s, at(kHerDesk, -88, 150, 155, 145));
    s.her("You haven't apologized yet.");
    shot(s, from(kVanWindow.x, kVanWindow.y, kVanWindow.z, -15, 209, 195, 172));
    s.van("Then you may have a long wait,\nadjutant.");
    s.her("I'm patient, Commandant.");
    s.black();
    s.letter("I was not the only one\nwho wanted him dead.\f"
             "It is strange. In all that time,\nit had never occurred to me.");
    s.leapTo(kNaveMap, {0, 0, 402, 180}, 3u);
    return s;
}

// ---- 4. The rival: someone else's knife.
constexpr Spot kVanNave{-60, 0, 330, 180}, kHerNave{60, 0, 400, 180};
void candles(Tale &s) { s.light1(0.42, 0.38, 0.46); }

Function rivals()
{
    Tale s;
    s.set(kAfter, 0);
    s.begin();
    const uint32_t her = s.herself(), van = s.model("van00_h.npc"), man = s.model("hum110.npc");
    s.put(kHer, kHerNave, her);
    s.put(kVan, kVanNave, van);
    candles(s);
    s.nearest(50);
    shot(s, from(0, 0, 360, 200, 480, 210, 120));
    s.fadeIn(20);
    s.note("Daath, the cathedral.\nAfter the evening prayer.");
    s.van("You are quiet tonight.");
    s.her("I am always quiet, Commandant.");
    s.musicAway();
    s.put(kMan1, {0, 0, 40, 0}, man);
    s.put(kMan2, {-120, 0, 60, 20}, man);
    s.put(kMan3, {120, 0, 60, -20}, man);
    s.sound(42);
    shot(s, from(0, 0, 60, 35, 440, 190, 120));
    s.music(80, 110, 60);
    s.sayAs(kMan1, "Assassin", "Van Grants! You spit on the Score,\nand you dare to pray under its roof?");
    s.sayAs(kMan1, "Assassin", "Stand aside, woman.\nThis has nothing to do with you.");
    shot(s, at(kHerNave, 20, 190));
    s.inside("(One step to the left.\nThat's all it would take.)\f(He would be dead, and my hands\nwould be clean.)");
    s.ask("Step aside\nStay where you are");
    s.either(
        [&] {
            s.walk(kHer, 130, 0, 400, 2);
            s.wait(30);
            s.turn(kHer, 180);
            shot(s, atVan(kVanNave, 20, 200));
            s.wait(50);
            s.van("...");
            shot(s, from(130, 0, 400, 195, 170));
            s.inside("(He isn't even looking at them.\nHe's looking at me.)\f(...No. No!)");
            s.walk(kHer, kHerNave.x, 0, kHerNave.z, 4);
            s.wait(30);
            s.command(0x424u, {kHer, kHerNave.x, 0, kHerNave.z}); // there, behind the cut
            s.turn(kHer, 180);
        },
        [&] { s.inside("(...No.)"); });
    s.guns();
    shot(s, at(kHerNave, 20, 190));
    s.her("Get away from him.");
    shot(s, from(0, 0, 60, 35, 440, 190, 120));
    s.sayAs(kMan1, "Assassin", "What? You of all people--");
    shot(s, at(kHerNave, 12, 150, 155, 145));
    s.her("I've waited too long to lose him\nto a hired knife.\f"
          "That man is MINE to kill!");
    s.fight(Assassins, AfterAssassins, kHerNave);
    return s;
}
Function afterRivals()
{
    Tale s;
    s.set(kAfter, 0);
    s.begin();
    const uint32_t her = s.herself(), van = s.model("van00_h.npc");
    s.put(kHer, {60, 0, 400, 235}, her);
    s.put(kVan, {-60, 0, 330, 60}, van);
    candles(s);
    s.nearest(50);
    shot(s, from(0, 0, 360, 200, 480, 210, 120));
    s.fadeIn(20);
    s.van("You could have let them.");
    shot(s, from(60, 0, 400, 235 + 35, 180));
    s.her("Don't misunderstand.\nI protected what belongs to me.");
    shot(s, from(-60, 0, 330, 60 + 20, 210, 195, 172));
    s.van("Then I am in good hands.");
    s.walk(kVan, -60, 0, 900, 2);
    s.wait(60);
    shot(s, from(60, 0, 400, 235 - 10, 140, 155, 145));
    s.inside("(My hands are shaking.)\f(They didn't, that night in the archive.\nThey didn't when I aimed at him.)\f(...What was I afraid of?)");
    s.musicAway();
    s.black();
    s.letter("Then he gave me his sister to train.");
    s.leapTo(kGardenMap, {38, 0, 330, 180}, 4u);
    return s;
}

// ---- 5. The pupil. No one fights here.
constexpr Spot kPupil{104, 0, -99, -18}, kTeacher{40, 0, 130, 165};
Function gardenIn()
{
    Tale s;
    s.set(kAfter, 0);
    s.command(0x405u, {});
    s.music(71, 90, 240);
    s.note("Yulia City, the garden of selenias.\nThe flowers only open at night.");
    s.inside("(The one thing in this world he looks at\nas if it could be taken from him.)\f(And he put her in my hands.)");
    s.command(0x406u, {});
    return s;
}
Function pupil()
{
    Tale s;
    s.begin();
    const uint32_t her = s.herself(), tear = s.party(kTear);
    s.command(0x41Cu, {kMan1}); // she stood there while one walked
    s.put(kHer, kTeacher, her);
    s.put(kTear, kPupil, tear);
    s.nearest(50);
    shot(s, at(kPupil, 35, 430, 200, 110));
    s.fadeIn(20);
    s.tear("Major!\nI practiced the first hymn all day.");
    shot(s, at(kTeacher, 20, 200));
    s.her("Then don't tell me about it.\nLet me hear it.");
    shot(s, at(kPupil, -20, 210));
    s.act(kTear, s.pose("motion:tea00_h_p005.anm"));
    s.wait(40);
    s.tear("Toe rey ze...\nkroa ryuo toe ze...");
    shot(s, at(kPupil, 35, 430, 200, 110));
    s.wait(90);
    s.stand(kTear);
    shot(s, at(kTeacher, 12, 160));
    s.inside("(She has his eyes.)\f(If I wanted him to be sorry...\nIf I wanted him to know exactly\nwhat it is like...)");
    s.wait(30);
    shot(s, at(kPupil, 10, 170));
    s.tear("Was it that bad?");
    shot(s, at(kTeacher, 20, 200));
    s.her("You hold your breath before\nthe third verse. Don't.\nAn enemy will count it.");
    shot(s, at(kPupil, -20, 210));
    s.tear("Yes, ma'am!\f...Major? Do you have any family?");
    shot(s, at(kTeacher, 12, 150, 155, 145));
    s.sign(kHer, 0);
    s.wait(90);
    s.her("...I knew someone who sang.\nHe was terrible at it.");
    shot(s, at(kPupil, 10, 170));
    s.tear("Was...?");
    shot(s, at(kTeacher, 20, 200));
    s.ask("Tell her what Van did\nTell her nothing");
    s.either(
        [&] {
            s.her("Tear. Your brother...");
            shot(s, at(kPupil, 10, 160));
            s.tear("Yes? Did he say something?\nIs he eating properly?");
            shot(s, at(kTeacher, 12, 140, 155, 145));
            s.wait(60);
            s.inside("(...I can't.)\f(It would work. It would work perfectly.\nAnd I can't.)");
            s.her("...He asks about you.\nMore often than he admits.");
        },
        [&] {
            s.inside("(It would only take one sentence.\nShe would carry it to him herself.)\f(...She's a child. She waters flowers.)");
            s.her("Again. From the beginning.\nAnd breathe.");
        });
    shot(s, at(kPupil, -15, 200));
    s.tear("Yes, Major!");
    s.walk(kTear, 62, 0, 40, 2);
    s.wait(50);
    shot(s, from(50, 0, 90, 75, 330, 170, 120));
    s.tear("Here. This one opened first tonight.\nPlease take it.");
    s.wait(40);
    s.her("...");
    shot(s, at(kTeacher, 70, 150, 155, 145)); // Tear stands before her
    s.inside("(I came here to find where to aim.)\f(I fixed her collar instead.)");
    s.musicAway();
    s.black();
    s.letter("I kept the flower beside the bullet.\nIt lasted four days.\f"
             "On the fifth he asked me\nto walk with him.");
    s.leapTo(kCityMap, {-52, 2, -4640, 172}, 5u);
    return s;
}

// ---- 6. Hod.
constexpr Spot kVanEdge{-35, 2, -5060, 175}, kHerEdge{-52, 2, -4850, 175};
void miasma(Tale &s) { s.light1(0.46, 0.38, 0.46); }
Function hod()
{
    Tale s;
    s.set(kAfter, 0);
    s.begin();
    const uint32_t her = s.herself(), van = s.model("van00_h.npc");
    s.put(kHer, kHerEdge, her);
    s.put(kVan, kVanEdge, van);
    miasma(s);
    shot(s, {-364, 367, -5641, 8, 26});
    s.music(79, 96, 240);
    s.fadeIn(30);
    s.nearest(50);
    s.van("There was an island above us once.");
    s.her("...Hod.");
    shot(s, atVan(kVanEdge, 25, 240));
    s.van("The Score said it would be destroyed.\nThey read it, and they let it happen.\f"
          "They needed something to do it with.\nSo they tied a boy to a machine.");
    shot(s, at(kHerEdge, 15, 190));
    s.her("...You.");
    shot(s, atVan(kVanEdge, 12, 170));
    s.van("I was eleven. My mother was carrying\nMystearica. We fell for a long time.");
    s.wait(30);
    s.van("I swore no one would ever again\ndie because it was written.\f"
          "And then I read out a page about\nChesedonia, and I said nothing.");
    shot(s, at(kHerEdge, 10, 150, 155, 145));
    s.wait(40);
    s.her("Why are you telling me this?");
    s.turn(kVan, -5);
    s.wait(25);
    shot(s, from(kVanEdge.x, kVanEdge.y, kVanEdge.z, -25, 220, 195, 172));
    s.van("Because it is not an excuse.\nYou should know the whole of what\nyou are shooting at.");
    s.van("You still have it, don't you?\nThe one with my name on it.\f"
          "I won't draw my sword tonight.");
    shot(s, at(kHerEdge, 15, 190));
    s.ask("Aim at him\nLeave the gun where it is");
    s.either(
        [&] {
            s.guns();
            s.act(kHer, s.pose("motion:boc020_e012.anm"));
            s.wait(40);
            shot(s, at(kHerEdge, 20, 190, 175, 140));
            s.inside("(He's sorry. He said it.\nThis is what I was waiting for.)\f(Then where is it?\nWhere did the hate go?)");
            shot(s, from(kVanEdge.x, kVanEdge.y, kVanEdge.z, -5, 187, 195, 172));
            s.wait(70);
            s.stand(kHer);
            s.noGuns();
            shot(s, at(kHerEdge, 12, 150, 155, 145));
            s.her("...The light is bad.");
        },
        [&] { s.inside("(He's sorry. He said it.\nThis is what I was waiting for.)\f(...And I don't want to.)"); });
    s.her("Then keep your hand on that sword,\nCommandant.");
    shot(s, from(kVanEdge.x, kVanEdge.y, kVanEdge.z, 10, 198, 195, 172));
    s.van("Is that your answer?");
    shot(s, at(kHerEdge, 15, 190));
    s.her("It's your adjutant's advice.\nThere are people who want you dead.");
    s.musicAway();
    s.black();
    s.letter("One of them had lost a son\nat Chesedonia.\f"
             "He was kind to me. He knew my name.\nHe was everything I would have been.");
    s.leapTo(kNaveMap, {0, 0, 1500, 180}, 6u);
    return s;
}

// ---- 7. The shot.
constexpr Spot kVanAltar{0, 0, -150, 180}, kHerShot{0, 0, 330, 180}, kReformist{-150, 0, 420, 165};
Function dawn()
{
    Tale s;
    s.set(kAfter, 0);
    s.begin();
    const uint32_t her = s.herself(), man = s.model("hum110.npc");
    s.put(kHer, {0, 0, 1500, 180}, her);
    s.put(kMan1, {-110, 0, 1420, 60}, man);
    s.nearest(50);
    shot(s, from(-40, 0, 1460, 200, 420, 190, 120));
    s.fadeIn(20);
    s.note("Daath, the cathedral.\nDawn.");
    s.sayAs(kMan1, "Reformist", "He prays here alone at this hour.\nMy men have both doors, Giselle.");
    s.sayAs(kMan1, "Reformist", "I would do it myself. But you've waited\nlonger than any of us.\f"
                                "For your brother. And for my boy.");
    shot(s, from(0, 0, 1500, 200, 180));
    s.her("...Yes.\nFor them.");
    s.command(0x3EDu, {static_cast<int32_t>(kAltarLine), -900, 0, kHerShot.z + 60, 900, 0, kHerShot.z + 60, 200});
    s.fadeOut(10);
    s.release();
    s.set(kPupilModel, se::command(0x42Cu, {"van00_h.npc"})); // he is there to be walked to
    s.command(0x419u, {kVan, kVanAltar.x, kVanAltar.y, kVanAltar.z, kVanAltar.facing, se::variable(kPupilModel), 0, 0});
    s.command(0x412u, {kPlayer});
    s.end(0, 0, 1500, 180);
    return s;
}
Function theShot()
{
    Tale s;
    s.command(0x3F1u, {static_cast<int32_t>(kAltarLine)});
    s.begin();
    s.command(0x41Cu, {kVan});
    s.command(0x430u, {se::variable(kPupilModel)});
    const uint32_t her = s.herself(), van = s.model("van00_h.npc"), man = s.model("hum110.npc");
    s.put(kHer, kHerShot, her);
    s.put(kVan, kVanAltar, van);
    s.put(kMan1, kReformist, man);
    s.nearest(50);
    s.musicAway();
    shot(s, from(kHerShot.x, 0, kHerShot.z, 8, 420, 230, 120));
    s.fadeIn(20);
    s.wait(40);
    s.guns();
    s.act(kHer, s.pose("motion:boc020_e012.anm"));
    s.sound(43);
    s.wait(40);
    shot(s, atVan(kVanAltar, 170, 260));
    s.van("...Good morning, adjutant.");
    shot(s, at(kHerShot, 15, 170, 160, 145));
    s.inside("(He knows. He isn't going to move.)");
    shot(s, at(kReformist, 20, 200));
    s.sayAs(kMan1, "Reformist", "Now, Giselle!\nThis is for the ones who\nnever came home!");
    shot(s, at(kHerShot, 8, 130, 155, 148));
    s.inside("(One bullet. I have carried it so long\nthat it's warm.)\f(This one is for...)");
    s.ask("For Van\nFor Giselle");
    s.set(kThought, 1);
    s.when(script_scene::differs(se::variable(kAnswer), 0), [&] { s.set(kThought, 2); });
    s.wait(20);
    s.black();
    s.sound(330);
    s.wait(90);
    // She has turned: the shot was at the man's gun.
    s.stand(kHer);
    s.turn(kHer, -60);
    s.wait(20);
    shot(s, at(kReformist, 20, 220));
    s.fadeIn(5);
    s.sayAs(kMan1, "Reformist", "My hand...! You--\nYou shot MY gun?!");
    s.music(80, 118, 30);
    s.sayAs(kMan1, "Reformist", "Why?! He killed your brother!");
    shot(s, from(kHerShot.x, 0, kHerShot.z, -60 + 15, 170));
    s.when(se::same(se::variable(kThought), 1), [&] {
        s.her("He wants a world where no one\nreads out our deaths in advance.\f"
              "I looked for a lie in it.\nI looked every day.\nThere wasn't one.");
        s.her("I'm going to see it built.");
    });
    s.when(se::same(se::variable(kThought), 2), [&] {
        s.her("If I fire that at him,\nthen I die here too.\f"
              "The Score took everything from me.\nIt doesn't get to have what's left.");
        s.her("I want to live.\nEven if it's like this.");
    });
    shot(s, at(kReformist, 20, 200));
    s.sayAs(kMan1, "Reformist", "Then burn with him, traitor!\nMen! Kill them both!");
    s.fight(Reformists, AfterReformists, kHerShot);
    return s;
}
Function theName()
{
    Tale s;
    s.set(kAfter, 0);
    s.begin();
    const uint32_t her = s.herself(), van = s.model("van00_h.npc");
    constexpr Spot kSheStands{40, 0, 560, 195}, kHeStands{-10, 0, 360, 15};
    s.put(kHer, kSheStands, her);
    s.put(kVan, kHeStands, van);
    s.nearest(50);
    shot(s, from(15, 0, 460, 105, 430, 200, 130));
    s.music(71, 100, 240);
    s.fadeIn(30);
    s.wait(30);
    s.van("That was the last one.");
    shot(s, at(kSheStands, 15, 180));
    s.her("Yes.");
    shot(s, atVan(kHeStands, 15, 190));
    s.van("Then you have no more reason\nto stand at my side.");
    shot(s, at(kSheStands, 10, 150, 155, 145));
    s.when(se::same(se::variable(kThought), 1), [&] { s.her("I have one.\nYou promised me a world\nwithout the Score."); });
    s.when(se::same(se::variable(kThought), 2), [&] { s.her("I have one. You wanted to see\nif one life can defeat the Score.\fSo do I. Mine."); });
    shot(s, atVan(kHeStands, -15, 180));
    s.van("The soldiers have a name for you.\nI heard it in the barracks.\f"
          "Legretta the Quick.");
    shot(s, at(kSheStands, 15, 180));
    s.wait(40);
    s.her("Giselle came here to kill you.");
    s.wait(20);
    s.her("...She's done.");
    shot(s, at(kSheStands, 8, 130, 155, 148));
    s.sayAs(kHer, kLegretta, "Legretta.\nI'll answer to that.");
    s.wait(30);
    shot(s, from(15, 0, 460, 105, 430, 200, 130));
    s.van("Shall we, Legretta?");
    s.sayAs(kHer, kLegretta, "After you, Commandant.\f...I've grown used to your back.");
    s.wait(30);
    s.black();
    s.letter("I kept the casing.\nIt has nothing in it now.\f"
             "I still set it where I can see it,\nevery night.");
    s.release();
    s.set(kState, 6);
    s.wait(3);
    s.command(0x46Cu, {1});
    s.command(0x403u, {kGardenMap, kLukeHere.x, kLukeHere.y, kLukeHere.z, kLukeHere.facing});
    s.library(24u);
    return s;
}

// ---- A look at the motions (TOA_LEGRETTA_TEST=9), to choose them for the scenes.
Function gallery()
{
    Tale s;
    s.set(kAfter, 0);
    s.begin();
    s.put(kHer, kHerCity, s.herself());
    s.put(kVan, {130, 2, -4802, 172}, s.model("van00_h.npc"));
    s.guns();
    s.light1(0.7, 0.7, 0.7);
    s.nearest(50);
    shot(s, from(40, 2, -4802, 172, 420, 170, 100));
    s.fadeIn(5);
    static constexpr std::pair<const char *, const char *> kMotions[] = {
        {"motion:boc020_e001.anm", "motion:van00_h_e001.anm"}, {"motion:boc020_e002.anm", "motion:van00_h_e002.anm"}, {"motion:boc020_e003.anm", "motion:van00_h_e003.anm"},
        {"motion:boc020_e004.anm", "motion:van00_h_e004.anm"}, {"motion:boc020_e005.anm", "motion:van00_h_e005.anm"}, {"motion:boc020_e007.anm", "motion:van00_h_e006.anm"},
        {"motion:boc020_e008.anm", "motion:van00_h_e012.anm"}, {"motion:boc020_e009.anm", "motion:van00_h_e013.anm"}, {"motion:boc020_e012.anm", "motion:van00_h_p002.anm"},
        {"motion:boc020_b000a.anm", "motion:van00_h_b003a.anm"}};
    for (const auto &[hers, his] : kMotions)
    {
        const uint32_t before = s.poses, a = s.pose(hers), b = s.pose(his);
        s.act(kHer, a, 1), s.act(kVan, b, 1);
        s.wait(180);
        s.stand(kHer), s.stand(kVan);
        s.wait(10);
        s.command(0x430u, {se::variable(a)}), s.command(0x430u, {se::variable(b)});
        s.poses = before;
    }
    s.walkOn(kHerCity);
    return s;
}

struct Header // of a map's script, and its two functions that do nothing (script_events.h)
{
    const char *name;
    uint32_t functions, codeSize, textSize, entered, looped;
};
se::Events map(const Header &h)
{
    se::Events e;
    e.name = h.name, e.functions = h.functions, e.codeSize = h.codeSize, e.textSize = h.textSize, e.entered = h.entered, e.looped = h.looped;
    return e;
}
void thing(Function &f, uint32_t id, const Spot &p) // nothing to see, one can examine it
{
    f.command(0x419u, {static_cast<int32_t>(id), p.x, p.y, p.z, 0, 11, 0, 0});
    f.command(0x426u, {static_cast<int32_t>(id), 17, 5});
}
// What a map's loop goes on with, while the memory is lived.
void goesOn(se::Events &e, uint32_t n, const Function &f, int32_t atStage = -1)
{
    e.onLoop.when(ours(), [&] {
        e.onLoop.when(after(n), [&] {
            if (atStage < 0)
                e.onLoop.include(f);
            else
                e.onLoop.when(stage(static_cast<uint32_t>(atStage)), [&] { e.onLoop.include(f); });
        });
    });
}
void closed(se::Events &e) // a memory has no way out but its end
{
    e.onEnter.when(ours(), [&] { e.onEnter.when(lived(2u), [&] {
        for (const uint32_t exit : {1000u, kDoor, 1500u})
            e.onEnter.command(0x3F1u, {static_cast<int32_t>(exit)});
    }); });
}

void write()
{
    se::Events garden = map({"Yulia City, the garden of selenias", 1787u, 0x8CAF0u, 0x182F0u, 1784u, 1783u});
    {
        Function &f = garden.onEnter;
        const Function back = present();
        f.when(ours(), [&] {
            f.when(lived(7u), [&] { f.include(back); });
            f.when(lived(2u), [&] { f.when(stage(4u), [&] { thing(f, kFlowers, kPupil), f.set(kPupilModel, se::command(0x46Eu, {kTear})), f.command(0x419u, {kMan1, kPupil.x, kPupil.y, kPupil.z, kPupil.facing, se::variable(kPupilModel), 0, 0}); }); });
        });
        f.when(se::same(flag(kLetterRead), 1), [&] { f.when(se::same(flag(kSeen), 0), [&] { f.when(lived(0u), [&] { f.set(kPupilModel, se::command(0x46Eu, {kTear})), waits(f); }); }); });
        goesOn(garden, Arrived, gardenIn(), 4); // each with its stage: the map one leaves still runs its loop once after the leap
    }
    closed(garden);
    garden.triggered.push_back({se::Talk, kSheet, sheet()});
    garden.triggered.push_back({se::Talk, kFlowers, pupil()});
    se::add(std::move(garden));

    se::Events library = map({"Daath, the cathedral's library", 1499u, 0xC19B0u, 0x142ABu, 1496u, 1495u});
    library.onEnter.when(ours(), [&] { library.onEnter.when(lived(2u), [&] { thing(library.onEnter, kBook, kBookAt); }); });
    closed(library);
    goesOn(library, Arrived, archiveIn(), 0);
    goesOn(library, AfterArchive, theScore());
    goesOn(library, kLost + AfterArchive, again(Archive, AfterArchive, {kShelf.x, kShelf.y, kShelf.z, 0}, "I'm not leaving without that page."));
    library.triggered.push_back({se::Talk, kBook, caught()});
    se::add(std::move(library));

    se::Events city = map({"Yulia City, the square", 1162u, 0xA2750u, 0xFDC4u, 1153u, 1157u});
    closed(city);
    goesOn(city, AfterAttempt, afterAttempt());
    goesOn(city, Arrived, attempt(), 1);
    goesOn(city, Arrived, hod(), 5);
    goesOn(city, Gallery, gallery());
    se::add(std::move(city));

    se::Events office = map({"Daath, the Commandant's office", 541u, 0x4BCA0u, 0x149Bu, 534u, 533u});
    closed(office);
    goesOn(office, Arrived, officeIn(), 2);
    se::add(std::move(office));

    se::Events nave = map({"Daath, the cathedral", 3032u, 0x14B8E0u, 0x28CB8u, 3023u, 3026u});
    closed(nave);
    goesOn(nave, AfterAssassins, afterRivals());
    goesOn(nave, kLost + AfterAssassins, again(Assassins, AfterAssassins, kHerNave, "He's mine, I said!"));
    goesOn(nave, AfterReformists, theName());
    goesOn(nave, kLost + AfterReformists, again(Reformists, AfterReformists, kHerShot, "I've already chosen.\nI won't take it back."));
    goesOn(nave, Arrived, rivals(), 3);
    goesOn(nave, Arrived, dawn(), 6);
    nave.triggered.push_back({se::Area, kAltarLine, theShot()});
    se::add(std::move(nave));
}

battle_guest::Plan fighters(uint32_t allies, std::initializer_list<uint16_t> ids)
{
    battle_guest::Plan p;
    p.allies = allies;
    for (const uint16_t id : ids)
        p.fighters[p.count++] = id;
    return p;
}
} // namespace

void install()
{
    write();
    Story s;
    s.number = kNumber, s.name = "legretta", s.seen = kSeen, s.firstStep = kFirstStep, s.firstFlag = kLetterRead, s.then = kThen;
    s.testFlags = {1242u, 1647u, 1648u, 1649u, 1650u, 1472u}; // the scenes of the letter have been, and the one of everyone in the garden
    s.maps = {kGardenMap, kCityMap, kNaveMap, kOfficeMap, kLibraryMap};
    s.walker = "npc/boc020.npc", s.shown = kGiselle;
    constexpr uint32_t kFormation = 0x115u; // any: battle_guest puts its own in its place
    s.battles = {{Archive, kFormation, 73u, 0u, 0.36f, 0.9f, false, fighters(1u, {kLegrettaFighter, kKnight, kSwordsman})},
                 {Attempt, kFormation, 42u, 0u, 0.3f, 1.0f, true, fighters(1u, {kLegrettaFighter, kVanFighter})},
                 {Assassins, kFormation, 72u, 0u, 0.3f, 0.6f, false, fighters(2u, {kLegrettaFighter, kVanFighter, kAssassin, kAssassin, kAssassin})},
                 {Reformists, kFormation, 72u, 0u, 0.45f, 0.65f, false, fighters(2u, {kLegrettaFighter, kVanFighter, kKnight, kKnight, kRune})}};
    // 0 the garden of the present; 1 the archive, 2 the attempt, 3 the office, 4 the rivals, 5 the pupil, 6 Hod, 7 the last dawn, 8 after the last battle, 9 the motions
    s.tests = {{kGardenMap, 104, 0, 90, 180, 0u, 0u, false}, {kLibraryMap, 0, 0, 0, 180, 0u, Arrived}, {kCityMap, -76, 2, -4422, 170, 1u, Arrived},
               {kOfficeMap, 0, 0, 50, 180, 2u, Arrived},      {kNaveMap, 0, 0, 402, 180, 3u, Arrived},  {kGardenMap, 38, 0, 330, 180, 4u, Arrived},
               {kCityMap, -52, 2, -4640, 172, 5u, Arrived},   {kNaveMap, 0, 0, 1500, 180, 6u, Arrived}, {kNaveMap, 0, 0, 330, 180, 6u, AfterReformists},
               {kCityMap, -52, 2, -4802, 172, 1u, Gallery}};
    add(std::move(s));
}
#else
void install() {}
#endif
} // namespace toa::legretta_story
