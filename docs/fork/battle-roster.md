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

**Parked.** An actor runs through its units (B+0x3480, 0x300 bytes each: itself, its bodies, its weapons), each in two lists: the
order it runs in (five heads at +0x60010) and its kind's (four at +0x60F10). A parked fighter's units are out of both, and the fighter
is out of the order table: nothing updates, draws, targets or hits them, and time stands still for them.

**A swap** parks one, puts the other's index in the order table and links its units. Position, target, control mode and pad are taken
over; the pointers that mean "whoever is in this slot" follow (camera B+0x10C, leader B+0x2240, B+0x67DE8 + slot * 12, targets
+0x3C and +0x40 of the others). Effects and artes in flight keep pointing at who made them, who is still there. Nothing is loaded or
freed. The line-up (G+0x661) changes with it: the HUD and results read it; the game puts its own back after the battle.

**The end.** The one who leaves is written to their record with the game's `0x667EE0`. Before the battle's own clean-up
(`0x69D6E0`) the first four return to their places and the reserves are freed.

## Playing

Hold **L2** (free since the left stick runs): cards show the reserves with portrait, HP and TP. **Left, down, right** call the one in
that place; **up** moves the mark to another member, who would leave instead of the one you control.

| Rule | Value |
|---|---|
| Time between swaps | 8 s of battle time (`TOA_SWAP_INTERVAL` in seconds); the first is free |
| When | the member stands, walks or runs; asked during an attack or an arte it waits up to 4 s for its end |
| Fallen | a fallen member may be taken out; a fallen reserve cannot come in |
| Button | `TOA_SWAP_BUTTON=l2, r2, l1, r1, l3, r3, select` |

`TOA_ROSTER=0` turns it off; `TOA_ROSTER_LOG=1` logs set-up and swaps. Pad FIFO: `!cmd swap SLOT ID` (no rules), `!cmd roster`.

## Overlay layers (`src/host_ui.h`)

`toa::host_ui::addLayer` draws over the game's picture with ImGui's primitives in window pixels, `image` makes a picture for it. The
cards (`src/battle_roster_ui.cpp`) are the first user; portraits are read from `BTL_FACE0n.SLZ` by `src/battle_files.*`.
