# Reserve swap in battle: how the battle sets up a party member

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

## Open, for the run-time spike

1. **Unpack target.** M+0xC3000 is free at the start; mid-battle, M+0x12C000 onward is handed to `0x651FE0` and M+0x140000+0xC800 is
   used for weapons (`0x6A1600`). Either find a guest area that is free during battle (dump RAM in a battle and watch it) or
   take ~0xC7000 bytes from the heap for the unpack.
2. Free heap in the heaviest battles (the swap holds both members' objects only if destroy comes first; check the heap after it).
3. The HUD portrait and name (`btl_face0N.slz` from the main executable) and AI state for a newcomer.
4. 100 swaps of one slot: heap before and after, no stale pointers, no crash.
5. Results and experience: they read the line-up at G+0x661 at the end.
