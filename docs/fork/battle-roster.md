# The whole party in every battle, and extended RAM

Since 2026-12-18. Replaces the first swap (`reserve_swap.*`, [reserve-swap.md](reserve-swap.md): its notes on the battle's
structures still hold), which destroyed one member and loaded another in the middle of the fight. This is a port, not a patch
for the console: the console's limits (32 MB, four members loaded) are lifted instead of worked around.

## Extended RAM (`src/extended_ram.*`, `runtime/ps2_memory.h`)

The EE has 128 MB here (`PS2_RAM_SIZE`), the development console's size. The first 32 (`PS2_RETAIL_RAM_SIZE`) are laid out as on the
retail console: stacks, kernel pools and the game's heap stay where they were. The 96 MB above are given to the game's own
heap as one more free block: its free list is in address order and first fit, so the game fills its own part first and goes on above.

- Grafted at the first allocation that finds the mark at 0x02000000 missing: at boot, and after loading a state made before this.
- Save states hold the pages in use (extension "extended-ram"); older states load, with the new part empty.
- `TOA_EXT_RAM=0`: the game's 32 MB. `TOA_EXT_RAM=only`: a test that takes the low part's free blocks away, so that everything
  allocated from then on lives above 32 MB (finds code that cannot take such addresses).
- Anything the port adds can simply use the game's `malloc` (`0x32AAB0`). Never write `0x01FFFFFF`: use `PS2_RAM_MASK`.

## The roster (`src/battle_roster.*`)

**The fighters.** The battle's state block (B, `0xC8C20` bytes) is allocated larger (`0xD6000`). Actors are reached as
`B + 0x99070 + index * 0x2D10` with an index from the party's order table (B+0x2292, a byte a slot; 209 of the 212 reads of the table in
the overlay do just that), so actors 17 to 19 sit after the retail block and need no change in the game's code. The same holds for
their model slots (35 to 37) and weapon sets.

**Set-up.** While the battle opens (state 5), each reserve is loaded and set up with the game's calls, in the order of
`0x68B330` and `0x64E1C0`, at most 4 ms a frame. Only with a party of four: in an event's smaller party there is no one to swap with.
A battle that follows another without an opening (the last boss's second, formation 37) goes from state 2 to 6: there the set-up runs in
the first moments of the fight.

**Parked.** An actor runs through its units (B+0x3480, 0x300 bytes each: itself, its bodies, its weapons), each in two lists: the
order it runs in (five heads at +0x60010) and its kind's (four at +0x60F10). A parked fighter's units are out of both, and the fighter
is out of the order table: nothing updates, draws, targets or hits them, and time stands still for them.

**A swap** parks one, puts the other's index in the order table and links its units. Position, target, control mode and pad are taken
over; the pointers that mean "whoever is in this slot" follow (camera B+0x10C, leader B+0x2240, B+0x67DE8 + slot * 12, targets
+0x3C and +0x40 of the others). Effects and artes in flight keep pointing at who made them, who is still there. Nothing is loaded or
freed. The line-up (G+0x661) changes with it: the HUD and results read it; the game puts its own back after the battle.

**The end.** The one who leaves is written to their record with the game's `0x667EE0`. Before the battle's own clean-up
(`0x69D6E0`) the first four return to their places and the reserves are freed.

**How a swap looks.** The member dissolves into light in 12 frames (colour and solidity, actor +0x27F8 and +0x27FE), the fighters change
places, the newcomer comes out of white in 18. Two of the game's common effects go with it, made by its own `0x689120(actor, where,
follows, bank, id, also while paused; f12 size)`: bank 0 id 2 (shafts of light with sparks) at the feet, id 8 (the magic ring with a
rainbow rim) around the place. `!cmd effect ID BANK` shows others (0xD and 0x13 are strong flashes; bank 1 showed nothing).

**Cutting an action short.** An AI chains its artes, so waiting for a free moment often took more than 4 s. After 20 frames an attack,
arte or cast on the ground (state 7 or 8) is ended with the game's own return to standing (`0x658340(actor, 0, 1, 1)`, blend 8). Someone
hit, down or in the air is waited for (4 s at most). Who goes out is also put back to standing, or they would finish the old
action when they return.

**Never during a mystic arte.** B+0x233C is the fighter whose mystic arte runs (get `0x67AFA0`, set `0x67AFB0`); while it is set the
game hides their side and the HUD. Cut short it is never cleared, and the party stayed invisible for good (found by the stress
test). Swaps wait for its end and the choice does not open.

## Experience (`0x694390`, the results)

The game gives its reserves (places 5 and on in the line-up) the battle's whole experience as long as they stand, and the active
ones the same plus the bonus. As a swap changes the line-up, both sides of it are right without any code. Measured in formation 1:
164 for Luke, who was taken out, and Tear, who never came in; 169 for Jade, who came in, and the other three. With levels due: the
newcomer's box says "Level Up!", they learn their skills, and the reserves level up as well. Who fell and was not raised gets
nothing, inside or outside, as in the game.

## Story battles

- **The last boss** (enemy 0x11A and formation 37, script `0x6B9EF0`) needs Luke and Tear: it looks them up by id once (`0x67CDD0`) and
  later uses them without a check. Whoever it has found stays in the field until that battle's end (bits at B+0xD4820): they cannot be
  marked to leave. A script went over all 297 calls of the lookup: 260 test the result at
  once, nearly all the others are victory lines that ask about the party first (not read one by one); the only boss script that does not is this one.
- **Scenes in a battle** hold the party in state 22: the choice does not open.
- A battle with a smaller party set by the story (formation 17, where the third joins half way) has no swaps.

## Playing

Press **L2**: the battle stands still, as under its own menu, and cards show the reserves with portrait, HP and TP. **Left, down,
right** call the one in that place; **up** moves the mark to another member, who would leave instead of the one you control. Held, the
choice closes when L2 is let go; tapped, it stays until someone is called or L2, circle, triangle or Start is pressed.

| Rule | Value |
|---|---|
| Time between swaps | 8 s of battle time (`TOA_SWAP_INTERVAL` in seconds), not counted while the battle stands still; the first is free |
| When | at once when the member stands, walks or runs; an attack, arte or cast gets a third of a second to end and is then cut short; hit, down or in the air: waits up to 4 s; never in a mystic arte or a scene |
| Fallen | a fallen member may be taken out; a fallen reserve cannot come in |
| Button | `TOA_SWAP_BUTTON=l2, r2, l1, r1, l3, r3, select` |

The pause is the battle menu's bit (2) in the pause word B+0x2278, with the list and the sign that slide in under that menu
(`0x66AE30`, `0x67C2F0`) kept away. Other bits: 1 Start, 4 target selection, 8 an overlimit's or mystic arte's still (owner B+0x2264), 0x20 defeat. The
time fought is B+0x224C (stops in any pause; the results show it); B+0x2254 goes on and only drives the HUD's blinking.

`TOA_ROSTER=0` turns it off; `TOA_ROSTER_LOG=1` logs set-up, swaps, battle states and everyone's level and
experience at both ends of a battle. Pad FIFO, for tests: `!cmd call SLOT ID` (as the pad does it, without the 8 s), `!cmd swap SLOT ID` (at
once), `!cmd roster`, `!cmd records`, `!cmd weaken` (the enemies have 1 HP), `!cmd experience N` (N more for everyone), `!cmd effect ID BANK`.
`tools/battle_stress.py` plays battles with random swaps and reports the ones that do not end.

## Overlay layers (`src/host_ui.h`)

`toa::host_ui::addLayer` draws over the game's picture with ImGui's primitives in window pixels, `image` makes a picture for it. The
cards (`src/battle_roster_ui.cpp`) are the first user; portraits are read from `BTL_FACE0n.SLZ` by `src/battle_files.*`.
