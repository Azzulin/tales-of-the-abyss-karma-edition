# Side quest: "The other half of the note"

Since 2026-12-21, asked for by the owner: Luke accepts that he is a replica, and out of that comes "Mirror Resonance"
([battle-roster.md](battle-roster.md)). The arte is **not there until the quest is done**. `src/mirror_quest.*`, on [script-events.md](script-events.md).

| | Where | What |
|---|---|---|
| 1 | Baticul, Luke's Room (map 103): examine the practice sword on the window sill | Luke and Mieu; he decides to go back to Choral Castle. Flag 3200 |
| 2 | Choral Castle, Strange Facility (map 110): walk up to the machine | Luke calls Asch, instead of being called; the two talk inside the link; Luke learns the arte. Flag 3201 |

- **When**: story steps 3030000 to 4039119 (until Asch waits for Luke in Eldrant). Afterwards it can be missed, as the journal says.
- **Why it works both ways**: at the castle Sync opened Luke's fon slots, and a perfect replica has the same fonon frequency: the game's own reasons.
- **Texts** are the port's, in English as the game's, without voices (many of the game's side quests have none).
- **Light**: the arte's two waves join the scenes, drawn by the port (`battle_roster::showLight`) while script variable 0xF00 is 1 (gather) or 2 (open).
- **Inside the link**: the two stand 20,000 under the map, where nothing else is drawn.
- **Journal and marks**: `Finder::mirror` in `src/quest_journal.cpp`; `about` is the short description under the title.
- Tests: `TOA_RESONANCE=1` gives the arte without the quest (also for `tools/battle_stress.py`), `0` turns it off. `!poke8 6D2A48 N`: 1 begun, 3 learned.

Checked on 2026-12-21, from the owner's save at 3031080: both parts played in one run through the pad FIFO, from the sword to the notice, then control back;
the area is absent before part 1 and after part 2, the sword's object after part 1; without the flag no Asch is prepared in a battle and R3 does nothing, with it the arte works;
the journal's page and the mark; the copies are freed on leaving; 2,942 presents during part 2, mean 16.63 ms, none over 20.
The cut under the white was looked at frame by frame in a second recording. The cameras draw from 50 in the castle's close pictures and from the game's own 150 in the room,
where 50 brought in the wall behind one camera and Luke's arm before another.
**Not checked**: walking over the machine's line instead of being put on it, the way there on foot or by air (the tests jump to the maps), saving and loading after it (the flags lie among the game's own),
the sounds by ear, another member as the one shown on the field, a story after 4034000.
