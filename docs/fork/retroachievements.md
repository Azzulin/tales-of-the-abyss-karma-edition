# RetroAchievements and the quick menu

Built on 2026-12-22, asked for by the owner. The achievements of [RetroAchievements](https://retroachievements.org) for the game, in casual mode, and a menu over the game to
reach them and what else the port has. **Checked against a server of our own on the PC only**: no real unlock on the site has been seen yet, see "Not checked".

## For the player

1. Launcher, **Settings > Karma Edition > RetroAchievements**: Sign in. The password goes to the site once and is not kept.
2. Play. A note in the upper right corner says how many achievements are unlocked, and each new one.
3. **F1**, or **SELECT + START** held for a second, opens the quick menu: Achievements, Journal, Music, Save state, Load state, Settings (the panel those buttons opened before).

| | |
|---|---|
| Hardcore, leaderboards | never: the site does not allow them for ports |
| While a side story is played, or a cheat is on | nothing is followed. After a side story it goes on by itself; after a cheat, from the next start without it |
| Without the internet | the sign-in is tried again every minute. An unlock without a connection is sent when it is back, **as long as the game stays open** |
| Save states | keep the achievements' progress |
| Off | `[Game] Achievements = 0`, `[Game] QuickMenu = 0` (F1 is the settings panel again), or their switches. Without a sign-in nothing is ever sent |

## The rules it follows

From the site's [rules for recompilations](https://docs.retroachievements.org/general/recomps-and-decomps) (read on 2026-12-22): existing sets, casual mode, no approval needed.

- `rc_client_set_hardcore_enabled(client, 0)` right after the client is made, never 1. `serverCall` also holds back every leaderboard entry and every unlock that is not `h=0`.
- The game is told by the hash of the player's own disc, never by a number in the code. The owner's undubbed image: `465cb75c5a080449141029d9717b0a66`, game 3298, asked of the site once.
- The client says who it is: `TalesOfTheAbyssKarmaEdition/<version> (Windows) rcheevos/<version>`. Until the site has registered the name it may show "Unknown Emulator"; the owner can ask
  for it with a message to RAdmin.

## How it works

| File | What |
|---|---|
| `src/achievements.*` | the client: [rcheevos](https://github.com/RetroAchievements/rcheevos) 12.5.0 (`cmake/rcheevos.cmake`) with the game's memory, once a field on the EE's thread (`ps2x::pnach::addFrameHook`) |
| `launcher/ra_account.*` | in both programs: the requests (WinHTTP), the sign-in, the kept account |
| `src/quick_menu.*` | the menu and the notes. It stands in front of the settings panel and the journal and passes the input on (`ps2x::hold::panelTick`) |
| `src/ui_kit.h` | colours, letters and shapes shared with the journal |

- **Memory.** rcheevos' PS2 is 32 MB of RAM and, from 0x02000000, 16 KB of scratchpad. The port's extended RAM begins at that address, so `readMemory` sends those 16 KB to `getScratchpad()`.
- **Requests** go out on a thread of their own; the answers are taken on the game's thread, or on the main one while the game stands still behind a menu (`idle`). The game never waits for one,
  except up to 3 s when it is closed with a request on its way.
- **The account** is `retroachievements.dat` next to `toa.ini`: name and token, encrypted for this Windows user (DPAPI). On another PC, or for another user, one signs in again. No log has the token, the
  password or a request's text.
- **Save states**: an extension, "achievements". A state without it (an older one) starts the progress anew.
- **Side stories**: they set the story's step, the map and the party, and put the game back at the end. The progress is kept when one begins and restored at its end.

## Tests

`TOA_RA_HOST=http://127.0.0.1:PORT` uses a server on this PC; any other place is refused. **A run with test switches** (`PS2X_PAD_FIFO`, a side story's test, a guest) **follows nothing without it, so a test never
touches the player's account.** `TOA_ACHIEVEMENTS_LOG=1` logs what a field costs.

Checked on 2026-12-22 with a stand-in server (`tools/ra_stand_in.py`) and made-up achievements:

| | Result |
|---|---|
| Sign-in in the launcher: wrong password, right one, page loaded again, signed out | good; the file has no readable token |
| Loaded, one unlocked, sent once with `h=0`; the note, the list, the progress "273/600" | good |
| Progress saved in a state, 200 fields more, state loaded | goes on from the saved number |
| Legretta's story from its last part to the garden | nothing followed meanwhile, on again after it |
| No server; a server that answers late; a refused token | said once, tried every minute, on when it answers; "sign in again" |
| A cheat on; both switches off | nothing sent; F1 is the settings panel |
| Menu to journal, music, settings and back; save and load with the second press; SELECT + START | good |

**What it costs**, walking at 3x with 120 pictures a second asked for on a 60 Hz monitor, the last 10 s of each run (`PS2X_WARP_SHOW_STAMPS`):

| | A field | Pictures |
|---|---|---|
| Off, 3 runs | - | 60.0 a second, p99 16.8 ms, longest 17.4, none over 20 |
| 277 achievements of 8 conditions over 500 addresses, 3 runs | 0.07 ms, 0.33 at most | 59.9 to 60.0, p99 17.0 to 17.8, longest 20.4: one over 20 in the three runs |
| 300 of 30 conditions, each at an address of its own (far more than a real set has), 2 runs | 0.6 ms, 2.8 at most | 59.8 and 55.6, 4 and 105 over 20 |

The real set's cost is to be read with `TOA_ACHIEVEMENTS_LOG=1` once somebody plays with it. With 25 small achievements one run of two had 2 over 20 ms, so part of this is the PC, not the achievements.


**Not checked**: a real unlock; the real set (its conditions are only given to a signed-in player); a real pad; a connection lost in the middle of a game; the Linux and macOS programs, which have the menu but no achievements.

**Open**: what Karma Edition changes in the game's memory. Swapping in battle changes the line-up, and in Mirror Resonance Asch fights with a record of his own, so an achievement like "with only these characters"
could come out wrong. To be looked at with the real set. The number of achievements (277, 2,500 points) is from a search result.
