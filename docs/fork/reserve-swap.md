# Reserve swap in battle: how the battle sets up a party member

**History: replaced on 2026-12-18 by [battle-roster.md](battle-roster.md). The structures described here still hold.**

Static reading of the USA build's battle overlay (BTL, base 0x64B880) and main executable, 2026-12-17. Not yet checked at run
time. B = battle state block `*(gp-0x4E10)`, G = game data `*(0x5D7808)`, M = `*(*(gp-0x54C4) + 4)`, a large work area.

## Load at battle start

| Step | Where | What |
|---|---|---|
| Work buffers | `0x68FF00` (from battle init `0x64F8D0`) | B+0xC7D10 = malloc(0x20000); B+0xC7D14..+0xC7D24 = M, M+0x61800, M+0xC3000, M+0x140000 (four scratch areas) |
| Load state machine | `0x68B670`, state in B+0x5FC, 9 states (table `0x6C5D30`) | 0: request the first slot's file; 1: poll and unpack (`0x68B330`); then weapons, faces, other banks |
| File name | table `0x6C2030`, `[7 characters][11 costumes]` of names, indexed by G+0x661+slot and the costume `record+0x11 & 0x7F` | `btl/btl_XXXnn.slz` |
| File read | `0x67A380` (request into B+0x604), `0x32BF80` polls it | asynchronous; the state machine waits for it |
| Unpack | `0x68B330` | **every slot unpacks into the same scratch area, M+0xC3000** (`0x68FEE0(2)`), not into one area per slot |
| Register | `0x68B330` | per sub-file of the archive: `0x20F420` (animation, RenderWare chunk 0x1B, stored at slot+0x34 + i*0x20, count at slot+0xA34) and `0x20CB00` (model and textures, slot+4; Anise, id 4, has her own path). These open a RenderWare memory stream and **allocate on the heap**: the scratch can be reused afterwards |
| Model slots | B+0xBB4A0 + slot*0xA38, four of them | followed at +0x28E0 by other tables: **there is no room for a fifth slot** |

Unpacked sizes (header of each file): Luke 520 to 526 KB, Tear 246 to 303, Jade 338, Anise 715 to 792, Guy 503, Natalia 286 to 327,
Asch 625 (or 199 for his second costume). The largest, Anise at 0xC6080 bytes, unpacked at M+0xC3000, ends at M+0x189080: past the
fourth scratch area (M+0x140000) and past M+0x12C000, which a later load state hands to `0x651FE0`/`0x6518E0`.

## Actor set-up

`0x64E1C0` (after loading), for each active slot s, actor A = B+0x99070 + B[0x2292+s]*0x2D10:

1. `0x6886F0(A)` (reset).
2. A+0x24C = G[0x661+s] (character id, 1-based); `0x667C10(A, 0, s)`.
3. `0x667DB0(A, model slot = A+0x249 bits 3..5, id)`: `0x20BA70(A+0x270, slot model)` (the actor's own instance of the model),
   A+0x380.. pointers to the slot's animations, and copies 0x2C and 0x278 bytes of the character's tables
   (B+0xBB4A0+0x2D3C + id*4 and +0x2D5C + id*4). **These tables are filled for every character** from a common archive by `0x68B8C0`,
   reserves included.
4. `0x6678F0(A)`; A+0x2B90 = s; A+0x2BA5 = 1; position by slot.
5. Later in the same function: AI and arte set-up (`0x660420`, `0x665B20`, `0x6A11C0`, `0x6A1070`, `0x666360`, `0x6601F0`, `0x662F60`).

`0x668010(A)` (called from `0x694390` and `0x69D650`) refreshes the actor from its character record: control mode
(G+0x669+index into A+0x249), HP and the other values, statuses.

## Teardown at battle end: `0x69D6E0` (from `0x67D220`)

For each party actor: `0x6601F0(A)`, `0x208730(A+0x2C8)`, `0x668830(A)`. For each model slot: `0x20F330(slot+0x34 + i*0x20)` per
animation, then `0x20C9C0(slot+4)`. So every object a slot creates has the game's own destroy call: a slot can be emptied and
filled again with the game's code.

## The mid-battle join of enemy 0x11C: `0x6B6A90`

It only shows an actor that was fully set up at the start and hidden (A+0x246 flags, timer A+0x2578), raises B+0x2290 and calls
`0x230B50` (line-up). It cannot bring in a member that was never loaded, but its hide and show is what a swap should use while the
slot reloads.

## Choice: reload a slot in place, reusing the same actor

Preloading the reserves is out: there are four model slots with tables right after them, and actors 4 and up belong to enemies.
Reloading in place reuses actor A and model slot k, so every pointer held elsewhere (enemy targets +0x40, camera, HUD, the order list)
stays valid and now points at the newcomer. Sequence:

1. Hide A as `0x6B6A90` does; stop its actions.
2. Destroy as `0x69D6E0` does, for that actor and that slot only.
3. G+0x661+s = reserve id (and its control mode); file request, poll, unpack, register as `0x68B330` does for slot k.
4. Set up as `0x64E1C0` steps 1 to 5 for that slot, then `0x668010(A)`; show A at its place.

## Measured: memory in a battle (run r15, 2026-12-17)

The ruins (map 315, the owner's save), battle on stage 0x61, formation 0x15B: Luke, Anise, Natalia, Guy against four enemies, all on
auto. RAM dumped with the pad FIFO's `!dump PATH` in the field, 15 s into the battle and 40 s later; game mode G+0x3AC = 0x8008, B =
0x1660D40, B+0x2290 = 4, B+0x2291 = 4 confirm the battle.

The game's heap: `malloc` `0x32AAB0` = `0x32B4E0(heap *(gp-0x6C44) = 0, size)`, `free` `0x32AA70`; RenderWare's allocator
(`*(gp-0x6C2C)`) is the same `0x32AAB0`. Heap table `*(0x5D8010)`, 12 bytes a heap: +4 free list, +8 used list; a block is
+0 previous, +4 next, +8 size. Heap 0 spans 0x7F4F00..0x1FDB000. Walker: `heap.py` in the session's notes (walk +4 from each head).

| | Free | Largest free block | Used |
|---|---|---|---|
| Field, before the battle | 10,529 KB in 7 blocks | 9,705 KB | 13,943 KB in 9,138 blocks |
| Battle, +15 s | 2,630 KB in 9 blocks | 2,625 KB | 21,842 KB in 24,416 blocks |
| Battle, +55 s | 2,630 KB in 9 blocks | 2,624 KB | 21,842 KB in 24,416 blocks |

The battle does not allocate while it runs (same numbers 40 s apart), and the free space is one block.

M (0x7F4F40) is itself a heap block of 2 MB (0x200000). During the fight only M+0..M+0x18000 changes, and B holds pointers only into
that part (and the four scratch addresses). The rest of M keeps no party file: at +15 s M+0xC3000 matches none of the unpacked
`btl_*.slz`, later load states wrote over it. Whether the rest of M is still read (sound, textures) could not be told from pointers:
too many values in that range are data. **Decision: do not use M; take the unpack buffer from the heap** (`0x32AAB0`, at most
0xC6080 bytes for Anise) and free it right after the slot is registered.

Worst case for one swap, estimating a member's objects at about the size of its unpacked file: Tear (246 KB) out, Anise (792 KB)
in, destroy first: +546 KB kept, +792 KB during the load, a peak of about 1.35 MB against the 2.6 MB free here.

### Heavier battles (same run, one launch each: a state load during a battle freezes the picture)

Formations from the table at `B+0x5E8` (990 entries of 64 bytes, `BTEG`, +4 enemies, +5 kinds, +0x18 kind ids): the most kinds is 4
(formations 59, 67), the most enemies 8 (464 and others). All on stage 0x61, RAM dumped 20 s into the battle; each dump confirms mode
8, four members and the formation asked for.

| Formation | Enemies (kinds) | Party | Heap free | Largest block |
|---|---|---|---|---|
| 347 | 4 (3) | Luke, Anise, Natalia, Guy | 2,630 KB | 2,625 KB |
| 67 | 4 (4) | Luke, Anise, Natalia, Guy | **1,537 KB** | 1,532 KB |
| 67 | 4 (4) | Luke, **Tear**, Natalia, Guy (`!poke8 6D2EC2 2`) | 2,138 KB | 1,994 KB |
| 132 | 6 (3) | Luke, Anise, Natalia, Guy | 3,340 KB | 3,332 KB |
| 464 | 8 (1) | Luke, Anise, Natalia, Guy | 3,769 KB | 3,762 KB |

Kinds of enemy cost memory, not their number. **Anise costs 601 KB more heap than Tear** (unpacked files differ by 456 KB): a
member's objects are about 1.3 times its unpacked file. The worst swap measured, Tear out and Anise in on formation 67: +601 KB kept
plus a 760 to 792 KB unpack buffer, a peak of about 1.4 MB against 2.1 MB free (largest block 1.9 MB). It fits, with about 0.7 MB to
spare; a heavier battle than these may not. **Rule: before a swap, check the heap's largest free block against the unpack size plus
1.3 times the size difference, and refuse the swap (with the game's error sound) when it does not fit.**

## HUD and AI (run r16 and the code, 2026-12-17)

**HUD: nothing to do.** `btl_face0N.slz` (three files of 140,896 bytes unpacked, 7 entries each: one per character) holds every
character's portrait, reserves included. Run r16 (the ruins, formation 347, Luke, Anise, Natalia, Guy) changed only data, 20 s
into the battle: line-up `!poke8 6D2EC2 2`, actor 1's id `!poke8 16FCD0C 2` and its record `!poke 16FCAE8 6D3240` (Tear's), with
B = 0x1660D40 checked in a dump just before. The second HUD box showed Anise's portrait before and Tear's 2 s and 10 s after
(`!shot` pictures); the battle went on, no error in the log. The HUD picks the portrait from the actor's id each frame.

**AI and weapons: rerun the set-up.** In `0x64E1C0`, after the binding of step 3, the per-actor set-up continues with `0x68A950`
(per motion, into A+0x254..), `0x660420`, `0x665B20` (A+0x2824..), then one weapon per entry of the record's +0x118:
`0x6A11C0` (weapon object in B+0xC3BD8/B+0xC3DB8, by party slot; Anise, id 4, and Guy, id 5, have their own cases) and `0x6A1070`
(attached at A+0x4E0 + i*0x278, A+0x2504 + i), then `0x666360`, `0x6601F0`, the first target A+0x40 (first enemy), A+0x3C = A,
A+0x28 = the record (`0x231520`), `0x662F60`. The control mode comes from G+0x669 + index in `0x668010`. All of this is per actor,
so a swap reruns it as at the start. **The weapons are per slot too**: their files (`btl_wep.bin`, loaded in the load state
machine) must be reloaded with the model, and their objects destroyed with it. Left for the first real swap: AI state kept
outside the actor, if any.

## Pieces for the first swap (2026-12-17)

**Where to run it.** `0x64FBB0` runs every battle frame and dispatches on B+0x68 through the table at `0x6C0E00` (0 `0x64F8D0`
init, 1 `0x64F3C0`, 2 `0x64F260` load, 3 `0x64E1C0` set-up, 4 `0x64E110`, 5 `0x64DEF0`, 6 `0x64D7B0`, ...). **The fight is state
6** (dump 20 s into a battle). A hook on `0x64FBB0` can run the swap's calls before the frame's logic, all in one frame (the file
is read by the host, see below), so the actor never needs hiding.

**Reserves.** G+0x661..0x664 the party, **G+0x665.. the reserves** (the owner's save: 1, 4, 6, 5 then 3, 2: Jade, Tear).

**The model is not in `btl_XXX.slz`** (except Anise's doll). `0x68B330` takes it from the game's resource registry:
`0x69D9E0(id)` = `0x293630(0x5E5400, key *(0x5F4DEC + id*4), 0)`, a `std::map` (root *(0x5E5400+4); node +0 left, +4 right,
+0xC key, +0x10 object), then `0x668950(object+4, 0)` (a vector: +4 count, +8 data, 8-byte elements, +4 the model). Keys: Luke
0xC00, Tear 0x300, Jade 0x800, Anise 0x900, Guy 0xA00, Natalia 0xB00, Asch 0xE00. **In the field all seven are loaded; in the
battle Jade and Asch were not** (object +0x9C = 1, empty vector), Tear was. When the object is pending, `0x293630` loads it
from the disc at once (`0x32C3C0`): the game's own path, but its heap cost comes on top of the 601 KB measured for Anise against
Tear (Tear's model was loaded in both runs). **Measure the heap after such a load before relying on the margin.**

**Archive layout** (`0x68B330`): u32 count, then offsets; entry 1 is the model (Anise only, through `0x20CB00(slot+4, {ptr,
size})`), entries 2.. are animations (`0x20F420(slot+0x34 + i*0x20, {ptr, size})`, count - 2 of them at slot+0xA34; an entry
whose offset is 0 is skipped, the size runs to the next nonzero offset). slot+0 = the model.

**Weapons.** Loaded per party slot by `0x6A1790(slot)` (driven by B+0xC3BD0) from `btl/btl_wep.bin`, the piece chosen by the
record's equipped weapon +0x88 (Tear, Jade and Anise have costume cases), read asynchronously into M; sets at B+0xC3DB8 +
set*0x64 (and B+0xC3BD8 + set*0x50), set = party slot, Guy's second weapon set 5, Anise her own path; `0x6A1A90(set)` frees one,
`0x6A1B10` all six. First swap without them: the newcomer keeps the old weapon objects; weapons are a second step.

**Reading the file.** Host side, from the image (`PS2CdImage`): `TO7BTL.CVM` holds an ISO 9660 volume (its `CD001` within the first
0x20000 bytes); unpack the SLZ there (type 0 stored, 1 LZSS, 3 LZSS + runs: `../toa-recomp/tools/analysis/slz.py`) and copy into one
heap block from `0x32AAB0`, freed with `0x32AA70` after registering. No async read, no packed copy in the heap.

## First swap: `src/reserve_swap.*` (runs r17, r18, 2026-12-17)

Pad FIFO `!cmd swap SLOT ID` (a new FIFO line, `!cmd TEXT`, queued for the hooks). The hook on `0x64FBB0` takes it in the fight
state, checks the heap (largest free block against the unpacked file plus 1.3 times it) and then, in one frame: `0x20B5F0`
(actor+0x270, the model instance), `0x20F330` per animation of the model slot, `0x20C9C0` (slot+4), zeroes the slot; reads
`TO7BTL.CVM/BTL_xxxnn.SLZ` from the image and unpacks it on the host; `0x32AAB0` one block, registers the model (`0x20CB00` for
Anise, else `0x69D9E0` + `0x668950`) and the animations (`0x20F420`), `0x32AA70`; line-up, actor id and record; `0x667DB0`,
`0x668010`. Weapons are not swapped yet.

Run r17 (ruins, formation 347): Anise for herself, then Tear for Anise. Both done, the game on at 60 fps. In RAM afterwards: line-up
1, 2, 6, 5 then 3, 4; actor 1 id 2, Tear's record, its model instance on Tear's registry model (0xBCAE58), still on auto; the HUD
shows Tear and her TP went down between pictures (she cast). Tear was off camera in the pictures.

Run r18: ten swaps of Anise for herself, then five Tear/Anise round trips, one a second. **No leak**: the heap's total free comes
back to 2,629 to 2,632 KB with Anise every time (2,630 KB in a battle with no swap, run r15) and 3,160 to 3,163 KB with Tear; at
the end 2,586 and 3,118 (43 KB fewer, the battle's own effects at that moment, to check in the 100-swap test). The largest free
block falls from 2,573 KB to about 1,940 KB at the first swap (fragmentation) and then stays. The last picture, after the 20
swaps, shows Anise on her doll beside the party and the fight going on.

Not checked yet: the newcomer seen on screen in a picture, weapons, a member the battle had unloaded (Jade, Asch: the registry's
own load), the pad combination, the rules (8 s interval, fallen reserves), the results screen and experience after a swap.

## Weapons, Jade and the sound crash (runs r19 to r24, 2026-12-17)

**The crash below is solved; its cause is in the next section.**

**State of `src/reserve_swap.cpp` (committed as work in progress; not safe yet, see the crash below).** A swap now runs in
three phases from the frame hook: the member leaving is hidden as `0x6B6A90` hides one (actor +0x246 bits 0 and 1, timer +0x2578
= 0), 45 battle frames later the swap's calls run in one frame, then it is shown (+0x246 bits cleared, timer 1). The calls:

1. Destroy: `0x668830(actor)` (the battle end's own clean-up of one actor: its motion objects +0x254.., `0x666150`, the chain at
   +0x2D0, the model instance, its weapons through `0x6A1BC0`, the block at +0x20 that `0x666360` allocates), the model slot's
   animations (`0x20F330`) and model (`0x20C9C0`), the slot's weapon set (`0x6A1A90(W+0x1F8+slot*0x64)`, W = B+0xC3BC0).
2. Load: one heap block with the character's file and the weapon piece; model, animations, `0x6A1310(piece, set, W+0x18+slot*0x50)`.
3. Set up as `0x64E1C0`: `0x667C10(actor, 0, slot)`, `0x667DB0`, `0x6678F0`, `0x68A950` per motion object (t0 = *0x5D6AB8,
   f12 75 or 85 for Anise and Guy, f13 75), `0x665B20` (three floats to +0x2824), per weapon `0x6A11C0` and `0x6A1070` (set =
   slot, a second weapon in set 4 for Anise, 5 for Guy), `0x666360`, `0x6601F0(actor, 0, 0)`, `0x662F60`, the parts
   `0x68EC80` (Luke 0x10C5, Natalia 0x1043, Asch 0x1156, Guy 0x1317, 0x1318 and 0x136E on +0x764), `0x668010`, free the block.
   `0x660420` (the first motion) is left out, see below. `0x6886F0` must not be called again: it allocates the actor's unit
   (`0x68AE90`) and the old one would leak.

The weapon piece: sub-file 12 of the battle's common archive (*(B+0x6C), sub-file i at base + *(base+4+4i)) is btl_wep.bin's
offset table; piece = record +0x88 (u16) - 0xBE; read from `TO7BTL.CVM/BTL_WEP.BIN` on the host and unpacked (SLZ). The costume
cases of `0x6A1790` (Tear 0x15D, Jade 0x15C, Anise 0x15B under a battle condition) are not done.

**Jade's file has 82 entries** (80 animations, the most a model slot holds): the first version refused it; fixed. The animation
loop also went one entry past the end (harmless with Anise: that word is the file's end); fixed.

**Reserves kept loaded.** The battle's start (`0x117800`, main loop) drops from the resource registry every character outside
the four of the battle request (+0x40..+0x43) that the map does not use (`0x2163C0`): `0x293630(registry, key, 1)` then
`0x296600` (marks +0x9C pending). In the owner's save Jade and Asch were dropped, Tear kept. Jade's model then came back
through the registry's own load in the middle of the fight. The module now hooks `0x296600` and skips it when called from
`0x117800` (return 0x1178C4, s3 = id) for a character in the reserve list: in run r24 Jade stays loaded, Asch (not a reserve) is
dropped, and the heap at the fight's start is 2,338 KB instead of 2,630 (Jade's model, about 290 KB).

**Results.**
- r19: Jade in for Luke (slot 0, so the camera follows him): he shows on the field, runs, casts later. Right after the swap a
  T pose for about a second and Luke's sword hanging over him (weapons were not swapped yet then). His TP stayed at 312 in three
  pictures: whether his AI uses artes is not checked.
- r23 (hide, full clean-up and set-up, weapons): 20 swaps Tear/Anise, no crash, no leak (2,630 KB with Anise and 3,168 with Tear
  every time; dips are the battle's own effects). The fight ended normally afterwards.
- r20, r22, r24: **a crash in the sound command code** whenever Jade had come in: `0x2CFF40` (it handles one sound command, a
  `switch` on its first byte through the table at 0x57C040) jumps to 0 or 0xBC2E1240; the command it reads is garbage (first word
  0xBF800000, -1.0). The table itself was checked unchanged (TOA_SWAP_CHECK, 0x570000..0x580000), so the bad value comes with the
  command or the thread's registers. With the call trace (TOA_SWAP_TRACE=1): first inside `0x660420` during Jade back to Luke;
  without `0x660420` that swap finishes (r24, last run) but the same crash follows a moment later, outside any swap. So it is
  the state Luke is left in after Jade (likely an animation's sound event, or a sound handle of the actor), not one call.

**Next for the crash.** Find what queues the bad command: hook the queueing side of the sound commands (`0x2D0650` calls
`0x2CFF40`; the queue is at *(gp-0x56A8)) and log who adds a command whose first word is not a valid one, with the caller's
return address; compare the actor's sound fields (+0x2B8 and what `0x6A1070` sets through `0x68E8C0`, `0x68A570`) before and
after a swap. Also try Luke to Jade to Luke without weapons, to rule the weapon attach (`0x6A1070` creates sound or effect
objects) in or out.

## The crash solved: our own decompressor (runs r25 to r32, 2026-12-18)

**Cause.** Not Jade and not the sound. The host's SLZ decoder (`unslz`, ported from toa-recomp's `slz.py`) started from a window of
zeros; the game's decoders (`0x335560` type 1, `0x3351E0` type 3) start from a filled one: 256 runs of n,0,n,0,n,0,n,0, then 256 of
n,FF,n,FF,n,FF,n, the rest zero. A few bytes of some files came out wrong: in every Luke file (and Asch's `BTL_ASH01`) the frame
count of animation 0, his idle, read 0 (its chunk, 0x1A18 bytes, holds 185 frames). So the crash came when **Luke came back**; every
run with Jade had then swapped that slot back to Luke, while the good runs (Tear, Anise) never loaded Luke's file.

**How it crashed.** `0x660420` starts motion 0, `0x1863D0` looks for the second key frame of an animation without any and returns
0x38E38E nodes, the allocation of 128 MB fails, and `0x186418` fills the interpolator from address 0 up. That writes over the
executable's data; the first reader of it is usually the jump table of `0x2CFF40` (0x57C040). `0x2CFF40` is not a queue of
sound commands as the section above says: it is the state machine of the 7 sound bank slots at 0x608320 (finding 020). The
check of 0x570000..0x580000 saw nothing because it runs once a frame, before the write.

**Found with** `src/ram_guard.*` (`TOA_RAM_GUARD="0-1000,57C000-57D000"`, Windows): ranges of EE RAM made read-only from the first swap
on, each write logged with the EE's registers, the guest call chain and the host stack. The keys of an animation do change in play:
`0x11BFA8` negates quaternions in place, that is the game's.

**Changed in the swap.**
- The decoder's window. A file with an animation without frames is refused.
- `0x660420(actor, 0, 1, 0)`, f12 = 1, f13 = 0, is called again where `0x64E1C0` calls it (it had been left out because of this crash).
- Before the clean-up, the battle end's `0x6601F0(actor, 0, 0)` and `0x208730(actor + 0x2C8)` (`0x69D6E0`).
- The file goes through the guest's memory one entry at a time, in a block as large as the largest entry. With one block for the
  whole file, swaps to Anise and Asch were refused after some thirty swaps (run r30: 2.6 MB free, largest block 1.3 MB). The check is
  now: largest block against that entry, total free against it + 1.33 times the file + 256 KB.
- A character is not swapped for themself.

**Results.**
- r31: 64 swaps in one fight (slot 0 Luke, Jade, Asch; slot 1 Anise, Tear), none refused, no stray write; heap free with Luke and
  Tear 2,648 KB each round, largest block 1,442 KB from the second round on. Won, results screen as usual.
- r32: Jade and Tear in for Luke and Anise, to the fight's end: Jade casts (TP 312 to 199), back in the field, the HP and TP spent are
  in their records, and the line-up is the one from before the battle (1, 4, 6, 5, 3, 2): the game puts it back itself.

Not checked: experience for those who came in and those who left, the results screen with a newcomer in it, sounds and voices by ear.

## Open, for the run-time spike

1. ~~Unpack target~~: the heap, above.
2. ~~Free heap in heavy battles~~: measured above; the swap checks it at run time.
3. ~~HUD~~ (follows the id); AI and weapons: rerun the set-up above, weapons reloaded with the model.
4. ~~100 swaps~~: 64 in one fight (run r31), no leak, no crash.
5. Results and experience: they read the line-up at G+0x661 at the end.
