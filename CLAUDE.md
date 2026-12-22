# Working on this fork

*Tales of the Abyss Karma Edition* (`Azzulin/tales-of-the-abyss-karma-edition`, before 2026-12-22 the private
`Azzulin/toa-rebirth`), the owner's fork of *Tales of the Abyss: Rebirth PC* (`upstream`: LostTheCodeInside/tales-of-the-abyss-rebirth-pc). Since 2026-12-17 the owner's port continues here; their earlier
port, `../toa-recomp`, is kept as a reference (its `docs/STATUS.md`, findings and tools).

Read first: [docs/fork/STATUS.md](docs/fork/STATUS.md) (what was asked, what is checked, what is next) and [docs/fork/README.md](docs/fork/README.md) (features, buttons, switches, tools,
how new things are made), then upstream's
[docs/BUILDING.md](docs/BUILDING.md) and the findings a task needs ([docs/findings/](docs/findings/)).

## Rules

- Talk to the owner in **Brazilian Portuguese**. Code, file names, commits and documents are in English.
- Never push to `upstream` (its push URL is disabled). Commits and pushes to `origin` are authorized, also now that it is public (the owner, 2026-12-22).
- **`origin` is public since 2026-12-22**: whatever is pushed is published. No pictures in the repository (the owner's rule), nothing personal.
- The HD texture pack stays optional: nothing may need it to play (the owner, 2026-12-22).
- **Everything the fork adds stays optional** (the owner, 2026-12-22): each new feature gets a `[Game]` key, a line under `KarmaEdition` in `src/main.cpp`, a switch in the launcher's
  Settings > Karma Edition and a row in docs/PLAYING.md. Off means not installed: the game's own rules and buttons.
- **No game data in the repository**: no disc image, executable, overlay, IRX, save, texture, screenshot, save state or C++ generated from
  the game (`disc/`, `generated/`, `build/`, `states/` are ignored). Look at `git diff --cached --stat` before each commit.
- Never change the ISO (`../Tales of the Abyss (USA) [Partial Undub - JP Skits].iso`), the owner's PCSX2 (`Downloads/PCSX2`) or their memory cards.
- Never edit `generated/`. Fix the tools, the recompiler or write a hook in `src/`.
- Guest addresses go through `TOA_A(...)` (the JP build maps them, `src/region/`); code only for the USA release goes under
  `#if !(defined(TOA_REGION_JP) && TOA_REGION_JP)`.
- PCSX2 is the reference. Say exactly which state was reached and how it was checked. Optimize only with a measurement before and after:
  late frames (over 20 ms) and repeated or skipped pictures, not only the average.
- The owner does not want inconclusive test runs: one scene, about a minute, a picture before and after (`tools/play_plan.py`). Measure with one game running, never several.
- Tests never write the owner's files: `PS2X_MEMCARD=0`, `TOA_MUSIC_FILE`, and `states/quick.state` put back after it was replaced.
- Builds must not make the PC (16 GB) unusable: `-j 8` at most, below-normal priority.
- Update [docs/fork/STATUS.md](docs/fork/STATUS.md) before ending a session, including what failed and why.
