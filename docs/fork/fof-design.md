# Draft: elements and Fields of Fonons for the melee fighters

2026-12-21. **A concept, nothing of it is in the game.** Asked for by the owner: Luke, Guy and the like hardly make a Field of Fonons (FOF) themselves.

## What the game has (read from its data and code)

The artes' table is at 0xE667F0 with a map loaded (60 bytes an arte, number n at +60n; the address was the same in every run here, but it is on the heap):

| At | What |
|---|---|
| +0, +0x38 | name, description |
| +4, +6 | level it is learned at (0: otherwise); number |
| +0x10, +0x12, +0x13 | TP; its own element; **the element of the field that changes it** (1 earth, 2 water, 3 fire, 4 wind, 5 light, 6 dark) |
| +0x18 | the arte it changes into |

- Guy has **no** arte with an element of its own that he can learn (136 to 162), and nine that a field changes: fire 2, water 2, wind 2, earth 3.
- Luke learns his first at level 32 (Guardian Field, light), then Devil's Inferno (fire, 49); others come from a side quest (Lightning Blade, Slag Assault, Sonic Blast).
  Nine of his are changed by a field: fire 3, wind 2, water 2, earth 2.
- Natalia's bow artes have none; Anise's strikes one (Surge Breaker, wind, 56), besides her fonic artes. Tear has the four Invokes, Jade Thunder Lance and his fonic artes.
- A **light** field also serves artes that ask for fire or wind, a **dark** one those that ask for earth or water (`0x67B8E0(actor, position, element, ...)`).
- A field is made by `0x69EA50(owner, position, 0, size, life, element, level)`, called by events inside an arte's motion or effect (`0x690CE0`, `0x6794F0`),
  **not** by the arte's own element: with +0x12 set to fire for all of Luke's base artes no fire field was seen in a battle. Called from a hook (a probe,
  not kept) it makes one at his feet with the element's sign, without colour at level 3. Skill 0x12 allows changes in a low field.
- Some damage sums look for a field under the fighter and add 5 % (`0x697CD4`): to be read before any number is chosen.

## The idea

**Infusion**: a fighter picks one of two elements; for a while each arte that hits leaves a little charge of it. The marks: small fields that need several artes to take colour, so that
Tear's Invokes and the fonic artes stay the quick way.

| | First | Second | Why |
|---|---|---|---|
| Luke | fire | earth | three of his nine changes ask for fire; Devil's Inferno |
| Guy | wind | water (ice) | Void Tempest, Severing Wind, Tempest; Frigid Moon, Final Glacier |
| Anise | earth | dark | Stone Dragon Ascent, Tokunaga's weight; her fonic artes |
| Natalia | light | wind | Star Stroke, Astral Laser; light serves fire and wind |
| Asch | as Luke | | |
| Jade, Tear | as they are | | |

Open: does it also change the damage's element; do enemies use the fields; how the AI chooses; the button; where the numbers are kept (not in the save).
