# Build your own copy

You can build the same program as the release from this repository and your own disc image. Nothing from the game is in
the repository: the recompiler reads the game's program from your disc.

**One command does it all**, on [Windows](#windows-in-one-command) and on [Linux and Steam Deck](#linux-and-steam-deck-in-one-command). The same
[step by step on Windows](#step-by-step-on-windows) follows, for when you want to do it by hand. The rest of this page is reference: [how the build works](#how-the-build-works),
[Visual Studio's compiler alone](#build), [Linux machines](#on-a-linux-machine) and [test switches](#runtime-switches).

## Windows in one command

You need Windows 10 or 11 (64-bit), 16 GB of memory (8 GB works, slower), about 12 GB of free disk space besides Visual Studio, and a disc image
(`.iso`) of the USA release (SLUS-21386) from your own disc. An undubbed image made from it works too.

1. Get the source into a short path such as `C:\karma`: `git clone https://github.com/Azzulin/tales-of-the-abyss-karma-edition.git C:\karma`, or
   **Code > Download ZIP** on the repository's page.
2. Double-click `build_windows.bat` in that folder and choose your disc image. (Or: `build_windows.bat "D:\path\to\image.iso"`.)

It installs what is missing with winget after asking you (Python, CMake, the C++ tools of Visual Studio 2022), downloads the compiler into the folder,
and ends with the path of the launcher, `build\clang\bin\toa_launcher.exe`. If it stops, or you stop it, start it again: it goes on from where it was.
After a `git pull`, start it again too; only what changed is made anew. The options are at the top of `tools\build_windows.ps1`: `-Jobs 2` for a PC
that runs out of memory, `-Package 0.7.0-karma.2` for a zip like the release.

## Linux and Steam Deck in one command

You need a 64-bit Intel or AMD system, 16 GB of memory (8 GB works, slower) and about 12 GB of free disk space.

```sh
git clone https://github.com/Azzulin/tales-of-the-abyss-karma-edition.git karma
cd karma
./build_linux.sh "/path/to/Tales of the Abyss (USA).iso"
```

On Ubuntu, Debian, Fedora, Arch and what is based on them it installs the packages it needs (through `sudo`), downloads the compiler and CMake into the
folder and ends with `build/linux/bin`: start `toa_launcher` there. Run it again after a stop or a `git pull`.

**On a Steam Deck**, and wherever you cannot or do not want to install packages, add `--container`: everything happens in an Ubuntu 22.04 container
(podman, which SteamOS has, or docker). Then run `build/linux/bin/steam-deck.sh`, which adds the game to Steam. On another PC, copy `build/linux/bin` to
the Deck, or make the release's archive with `--container --package 0.7.0-karma.2`. A copy built with `--container` or on Ubuntu 22.04 runs on every newer system; one
built directly on a newer system needs that system or a newer one.

On Windows the same script works in WSL 2 (`wsl --install`). Clone into the Linux home folder there, not under `/mnt/c`.

## Step by step on Windows

You need Windows 10 or 11 (64-bit), 16 GB of memory, about 10 GB of free disk space besides Visual Studio, and a disc
image (`.iso`) of the USA release (SLUS-21386), from your own disc. An undubbed image made from it works too.

On a 6-core laptop (Intel i5-11400H) steps 5 and 6 took 11 and 33 minutes.

### 1. Install the tools

Open **Command Prompt** and run these lines, one at a time. Leave out what you already have.

```bat
winget install -e --id Git.Git
winget install -e --id Python.Python.3.12
winget install -e --id Kitware.CMake
winget install -e --id Ninja-build.Ninja
winget install -e --id Microsoft.VisualStudio.2022.Community --override "--passive --wait --add Microsoft.VisualStudio.Workload.NativeDesktop --includeRecommended"
```

The last one is Visual Studio 2022 with "Desktop development with C++". It is a download of several GB. It must be
version **2022**.

**Close Command Prompt and open it again**, so that it finds the new programs. Then check them:

```bat
git --version
python --version
cmake --version
ninja --version
```

Python must be 3.10 or newer, CMake 3.28 or newer. If `python` opens the Microsoft Store, turn off its entries under
Windows Settings > Apps > Advanced app settings > App execution aliases.

### 2. Get the source

Use a short path without special characters:

```bat
git clone https://github.com/Azzulin/tales-of-the-abyss-karma-edition.git C:\karma
cd /d C:\karma
```

All the next steps are run in this folder.

### 3. Get the compiler

The release is compiled with LLVM 23.1.3 (900 MB to download, 4 GB unpacked):

```bat
mkdir build\toolchain
curl -L -o build\llvm.tar.xz https://github.com/llvm/llvm-project/releases/download/llvmorg-23.1.3/clang%2Bllvm-23.1.3-x86_64-pc-windows-msvc.tar.xz
tar -xf build\llvm.tar.xz -C build\toolchain
dir build\toolchain\clang+llvm-23.1.3-x86_64-pc-windows-msvc\bin\clang-cl.exe
```

The last line must list `clang-cl.exe`. If `tar` cannot open the file (older Windows 10), unpack it with
[7-Zip](https://www.7-zip.org/), twice: first the `.xz`, then the `.tar`. You can delete `build\llvm.tar.xz` afterwards.
If LLVM is somewhere else, `set TOA_LLVM_ROOT=D:\path\to\that\folder` before step 6.

### 4. Point to your disc image

```bat
set DISC=D:\path\to\your\Tales of the Abyss (USA).iso
```

No quotation marks, also when the path has spaces. This lasts until you close the window.

Optional: `python tools\disc.py check "%DISC%"` compares the whole image with the known good dump. An undubbed image does not match it, which is fine; the next step checks the files that matter.

### 5. Recompile the game

```bat
build.bat generate
```

This takes the program out of your disc image, builds the recompiler and turns the game's program into C++ in
`generated\`. The first run also downloads the libraries. It ends with `Done: generated\`.

### 6. Compile

```bat
set JOBS=8
tools\clang_build_windows.bat
```

`JOBS` is how many files are compiled at a time. Use 4 if the PC runs out of memory. If it stops, or you stop it, run the same line again:
it goes on from where it was. It ends with `Done: build\clang\bin\toa.exe and toa_launcher.exe`.

### 7. Play

```bat
build\clang\bin\toa_launcher.exe
```

Your settings and saves are kept in `build\clang\bin`.

### After you change something, or to update

```bat
git pull
tools\clang_build_windows.bat
```

Only what changed is compiled, usually in a minute or two. Run step 5 again first if something under `recomp\`, `runtime\ps2xRecomp\` or
`build.bat` changed.

### Make a zip like the release

```bat
powershell -ExecutionPolicy Bypass -File tools\package_release.ps1 -Version 0.7.0-karma.2 -Bin build\clang\bin -SourceUrl https://github.com/you/your-fork
```

It writes `dist\TalesOfTheAbyssKarmaEdition-<version>-win.zip` and `dist\SHA256SUMS.txt`. The version needs its own section
in `CHANGELOG.md`. `-SourceUrl` must be where **your** source is: the licence (GPL-3.0) asks that whoever gets the
program can get its source. Never publish `disc\`, `generated\` or `build\`: they hold the game's code.

### Optional: the "Karma Edition" logo on the title

The title scene works in every build, with the game's own logo over it. The "Karma Edition" logo is made from the
game's art, so neither the repository nor the release has it. `tools\karma_logo.py` makes it on your PC from an HD texture
pack in PCSX2's format that replaces the title's logo (`9af4a7dec519f701-55189ba74c9dac15-00006653.dds`), and a font such as
[Rokkitt](https://fonts.google.com/specimen/Rokkitt). The script was written for one particular pack; with another the words may land in the wrong place.

```bat
python -m pip install pillow
python tools\karma_logo.py Rokkitt.ttf "D:\path\to\the\pack"
```

### If the build fails

| Message | What to do |
|---|---|
| `Disc image not found` | `DISC` is not set in this window, or it has quotation marks. Do step 4 again |
| `extract` says that the files are not the retail disc's | The image is another release or is damaged. It must be SLUS-21386 |
| `Visual Studio 2022 has no C++ tools` | Open Visual Studio Installer, **Modify**, and tick **Desktop development with C++** |
| `clang-cl not found` | Step 3: the folder must be `build\toolchain\clang+llvm-23.1.3-x86_64-pc-windows-msvc` |
| `generated\ is empty` | Step 5 has not finished |
| The compiler stops with "out of memory" | `set JOBS=4` and run step 6 again |
| A download fails | Run the same step again. The archives are kept in `.deps\` |
| Paths that are too long | Move the repository to a short path, such as `C:\karma` |

## How the build works

From here on, most of this page is Rebirth PC's own documentation.

### The disc image

```
python tools\disc.py check   "..\Tales of the Abyss (USA).iso"
python tools\disc.py extract "..\Tales of the Abyss (USA).iso" disc
```

`check` hashes the whole image (about a minute) and compares it with the Redump dump. `extract` writes
`SLUS_213.86`, `SYSTEM.CNF`, the IOP modules (`IOPRP300.IMG`, `IRXARC.BIN`, `CEI.IRX`, `PFM.IRX`, `SDM.IRX`)
and the code overlays (`OV_PDVD_{BTL,FIELD,SFD,SKIT}_US.OVL` from `TO7ROOT.CVM`) to `disc\`, and writes
nothing if any of them differs from the retail disc.

## Build

```
build.bat                         :: uses "..\Tales of the Abyss (USA).iso"
set DISC=D:\path\to\image.iso     :: another location, then build.bat
```

`build.bat`:
1. Stops with an error when the disc image is missing or is not the USA disc (SLUS-21386). Then
   `tools\disc.py extract`, configures CMake (Visual Studio 2022, x64) and builds the recompiler
   (`build\bin\Release\ps2_recomp.exe`).
2. Prepares the executables: `tools\prep_elf.py` for the main one, `tools\ovl2elf.py` for the four overlays.
   `tools\funcmap.py` writes their function maps (`build\*_functions.csv`): the functions only reached through
   pointers, which the recompiler would otherwise merge into the function before them.
3. Recompiles them with `recomp\toa.toml` and `recomp\ovl_*.toml` into `build\recomp-out\` (logs:
   `build\recomp*.log`). `tools\gen_local.py` then writes `build\recomp-out\ee_native\` from the recompiled
   functions (the routines `src\ee_native.cpp` runs on a local copy of the context), and `tools\gen_undub_talk.py`
   writes `build\recomp-out\undub_talk_variant.inc`, the copy of one function that undubbed images need.
   `tools\sync_tree.py` copies only the files that changed into `generated\`.
4. Builds `build\bin\Release\toa.exe` with the runtime, `pcsx2gs.dll` and `SDL3.dll`.

`src\sdk_functions.inc` (where the replaced SDK functions are) is generated by
`python tools\find_sdk.py disc\SLUS_213.86 generated src\sdk_functions.inc` and kept in the repository.

The first configure downloads the pinned libraries of `cmake\deps.cmake` into `.deps\`. The first build compiles
about 13,000 generated files of game code and 1,812 of VU1 code and takes a long time: about 4.5 hours with MSVC on
a 4-core laptop (about an hour for the game code, the rest for the VU1 files). A build that was stopped goes on where
it left off when `build.bat` runs again in the same folder; later builds compile only what changed.

Generated functions above 64 KB of C++ (about 800) are compiled with `/Od`, in a second library per module: at
`/O2` they take most of the build time (a 300 KB function takes minutes, at `/Od` a second or two), and the game
runs them slower. For a release, optimise everything (a much longer build):

```
cmake -S . -B build -DTOA_OPTIMIZE_MAX_KB=0
build.bat
```

### With clang-cl on Windows

[The steps above](#step-by-step-on-windows). Against MSVC it takes minutes, not hours, and the game runs faster.

### The Japanese release

This part is Rebirth PC's; Karma Edition's features are for the USA disc, and this build was not tried with them.

The Japanese disc (SLPS-25586) builds to its own program, `toa_jp`, in its own folders: `disc-jp`, `build-jp` and
`generated-jp`. You need your own image of that disc.

The released `toa_jp.exe` is cross-compiled on Linux with clang-cl. [On a Linux machine](#on-a-linux-machine) lists
what that needs; no Windows PC is involved. The steps are those of `toa.exe` with another disc folder,
`--region jp` and `-DTOA_REGION=JP`:

```sh
python3 tools/disc.py extract "../Tales of the Abyss (Japan, Asia).iso" disc-jp
cmake -S . -B build/linux-tools -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/linux-tools --target ps2_recomp vu1_recomp
TOOLS=build/linux-tools/bin sh tools/generate.sh --region jp
cmake -S . -B build/clang-jp -G Ninja -DCMAKE_BUILD_TYPE=Release -DTOA_REGION=JP \
      -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-clang-cl.cmake
cmake --build build/clang-jp --target toa
```

The result is `build/clang-jp/bin/toa_jp.exe`. For the Linux program, replace the last two commands (the sysroot is
described in [The Linux game and launcher](#the-linux-game-and-launcher)); the result is
`build/linux-release-jp/bin/toa_jp`:

```sh
cmake -S . -B build/linux-release-jp -G Ninja -DCMAKE_BUILD_TYPE=Release -DTOA_TOOLS_ONLY=OFF -DTOA_REGION=JP \
      -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-linux-jammy.cmake
cmake --build build/linux-release-jp --target toa
```

On Windows, `build.bat` has a mode for this release. It has not been tried yet:

```
build.bat jp                      :: uses "..\Tales of the Abyss (Japan, Asia).iso", or set DISC first
```

It should write `build-jp\bin\Release\toa_jp.exe`.

### On a Linux machine

`toa.exe` can also be compiled on a faster Linux machine with LLVM's clang-cl and lld-link
(`cmake\toolchain-clang-cl.cmake`), and the game recompiled there too. The machine needs CMake 3.28 or later,
Ninja, an official LLVM release unpacked in `~/toolchains` (tested: 23.1.3) and the MSVC CRT and Windows SDK as
[xwin](https://github.com/Jake-Shadle/xwin) (tested: 0.10.0) lays them out in `~/toolchains/xwin`
(`xwin --accept-license splat --output ~/toolchains/xwin`, which accepts Microsoft's licence for them), and an ssh
key login from Windows. Then, on Windows:

```
python tools\remote_build.py                 :: --host <ssh host>, --jobs <n>, --pdb, --no-generate, --full,
                                             :: --target vu1_replay (more targets, fetched too)
python tools\remote_build.py --remote-generate   :: recompile on the machine as well
```

It runs `build.bat generate` (the recompiler only), sends the sources that changed to `~/toa/port` on the machine,
builds there (`~/toa/build-clang`) and fetches `toa.exe` and its DLLs into `build\bin-clang\`, next to copies of
`resources\`, `shadercache\` and `memcards\`. With `--remote-generate` the recompile runs on the machine
instead: `ps2_recomp` and `vu1_recomp` are built natively there (`~/toa/build-linux`, gcc; without MSVC or clang-cl
the top-level CMake builds only these two tools, which also needs the X11, GL and ALSA development packages for the
runtime they link) and `tools/generate.sh` does what `build.bat generate` does into the machine's `generated/`. The
local `generated\` is then neither updated nor sent. The sources include the game's executables and `generated\`,
the game's code: use your own machine and never publish what it holds.

Once the work itself lives on that machine, build there (`TOOLS=~/toa/build-linux/bin sh tools/generate.sh`, then
`cmake --build ~/toa/build-clang --target toa toa_launcher`); `remote_build.py` then refuses to send this copy
(`--force-send` overrides).

The clang-cl build targets SSE4.1 and contracts no multiply-add, as MSVC's
`/fp:precise` does not; the runtime, which MSVC builds with `/fp:fast`, is built with `/fp:precise` there, since
clang's `/fp:fast` also assumes no NaN or infinity ever occurs.

On six cores of a Ryzen 9 9950X the whole build takes about 7 minutes (MSVC on a 4-core laptop: about 4.5 hours), and
the result runs faster: the manor's garden at about 205 M EE cycles a second against 81 M with MSVC (alternating
runs from the same save state), with the same VU1 checks passing (`PS2X_VU1_NATIVE_VERIFY`, `PS2X_VU1_VARIANT_VERIFY`).

### The Linux game and launcher

The Linux build compiles the game natively with the same LLVM release (`cmake/toolchain-linux-clang.cmake`,
`-DTOA_TOOLS_ONLY=OFF`). For a release that starts on other distributions, build against an Ubuntu 22.04 sysroot
(glibc 2.35) made with docker, with the launcher (GTK 3 + webkit2gtk-4.1) included:

```sh
sh tools/linux_sysroot.sh                      # build/sysroot-jammy (about 1.3 GB); elsewhere: set TOA_JAMMY_SYSROOT
cmake -S . -B build/linux-release -G Ninja -DCMAKE_BUILD_TYPE=Release -DTOA_TOOLS_ONLY=OFF -DTOA_LINUX_LAUNCHER=ON \
      -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-linux-jammy.cmake
cmake --build build/linux-release --target toa toa_launcher
bash tools/package_release_linux.sh --version <x.y.z-karma.n> --build build/linux-release --source <url>
```

The package has `toa_jp` too when `--build-jp` names a folder that holds it. The script strips the programs and refuses one that needs a
newer glibc than 2.35, the shared libstdc++, a library outside its list or a path of the build machine.

**On Windows, in WSL 2** (how 0.7.0-karma.2 was made, about 35 minutes with 8 jobs and 11 GB for WSL). An Ubuntu 22.04 is its own sysroot, so docker is not needed:

1. `wsl --import karma-build <folder> <rootfs.tar.gz> --version 2`, with the image from <https://cloud-images.ubuntu.com/wsl/jammy/current/>.
2. In it, the packages listed in `tools/linux_sysroot.sh` (with its PPA for g++ 14), and `ninja-build git file binutils zstd curl`; CMake 3.28 or later in
   `/opt/cmake`; LLVM 23.1.3 for Linux in `/opt/llvm` (`zstd -dc --long=31 <archive> | tar -x`); shaderc's four headers in `/usr/local/include/shaderc`.
3. Copy the repository and `generated/` to a folder inside Linux, not under `/mnt/c`, where compiling is slow and the scripts may have Windows line ends.
4. `export TOA_JAMMY_SYSROOT=/`, then the `cmake` commands above with `-DTOA_LLVM_ROOT=/opt/llvm`, and the package script.
5. `wsl --unregister karma-build` deletes it all.

### VU1 microprograms

The game draws through VU1 microprograms, which the runtime interprets unless they were compiled ahead of time
(interpreted, the scenes after NEW GAME run at a few percent of full speed). `build.bat` compiles them from the disc
files: `tools\vu1_scan.py` finds every program the executables upload to VU1 (a DMA packet of MPG codes; all 186 are
in `SLUS_213.86`) and writes each as a code image into `build\vu1-images\`, which `vu1_recomp` turns into C++
(`generated\vu1\`) for `toa.exe`. On the console the rest of VU1 code memory still holds what an earlier program
left there, so the image in memory at run time differs from the compiled one there; it runs as the closest compiled
image, with the code that differs from it in the interpreter ([finding 006](findings/006-vu1-renderer.md)), and no
program enters that leftover code.

Images recorded in the game can be added: `build.bat` then compiles the union of both. Record them into
`build\vu1-capture\`, then run `build.bat` again:

```
set PS2X_VU1_CAPTURE=build\vu1-capture
build\bin\Release\toa.exe                                    :: play the scenes to cover, then quit
set PS2X_VU1_CAPTURE=
build.bat
```

A later capture into the same folder only adds images, and only the new ones are compiled (about half a minute per
file). The capture only writes images that ran as a variant of a compiled one, and `interpreted.txt` beside them: per
image, the runs not compiled as the image itself and the pairs the interpreter ran in them (on Linux,
`capture_scenes.py` captures every fps_matrix scene and regression state).
`PS2X_VU1_VARIANTS=0` runs every image that was not compiled as itself in the interpreter,
`PS2X_VU1_RECOMP=0` all of them, `PS2X_VU1_RECOMP_SKIP=<hash>[,<hash>...]` only those; `PS2X_VU1_VARIANT_VERIFY=1`
runs each compiled image also as a variant of the others and reports where the two differ, `PS2X_VU1_VERIFY=obs`
compares the compiled code with the interpreter. The images are the game's code: like the rest of `generated\`,
`build\vu1-images\` and `build\vu1-capture\`, never commit or publish them.

The hottest routines of the field renderer also have native versions (`src\vu1_native.cpp`,
[finding 006](findings/006-vu1-renderer.md)), which `vu1_recomp` enters where an image holds their exact code.
`PS2X_VU1_NATIVE=0` runs the compiled code instead, `PS2X_VU1_NATIVE_VERIFY=1` runs both and reports where they
differ, `PS2X_VU1_NATIVE_ENTRIES=<mask>` keeps only some of them (1, 2, 4: the strip output's three entries, 8: the
transform, 16: the lighting, 32: the strip pre-pass, 64: the character renderer's strip output, 128: the strip output with
smaller packets, 256: the skinning loop, 512: the strip output with the ADC bit, 1024: the strip output without
clipping, 2048: the vertex unpack, 4096: the character renderer's pre-pass, 16384: the lighting of the skinned renderers
(on by default since v1bf, 2026-11-18); 8192: the textured strip output, off unless named in the mask).
`PS2X_VU1_NATIVE_AVX2=1` turns on the natives' AVX2 paths where the CPU and the OS support AVX2 (off by default: the
SSE loops): the skinning loop and the strip pre-pass take two vertices at a time, the vertex unpack loop and the
lighting's ambient and final colour loops work straight on VU memory. `verify` runs the first two beside their SSE
loop and reports differences.
`PS2X_VU1_NATIVE_ENTRIES=<mask>` picks the native VU1 routines by bit (default 0x1FFF); bit 32768 adds the clipper
that fills a vertex buffer (images 9c8f, 4598 and others at 0x1510), bit 65536 its copy at 0x15B8 (not checked on a
recorded scene yet). `PS2X_VU1_NATIVE_CLIP_LEAVE=<n>` (tests) makes every n-th check of that routine hand over to the
compiled code.
`PS2X_VU1_NATIVE_LOG=1` counts what they do (for the strip output also `PS2X_VU1_NATIVE_PATHS=<mask>`,
`PS2X_VU1_NATIVE_HEADS=<n>` and `PS2X_VU1_NATIVE_DEBUG=1`, which hand some triangles to the compiled code or print
each one, to find a wrong one),
`PS2X_VU1_TRACE=<file>:<first field>:<fields>` records the VU1 runs of some fields (state and VU memory, with the
program images next to the file), `PS2X_VU1_STATS=1` prints the programs that take the most host time (`PS2X_VU1_STATS_KEY=1023.y` splits
them by a word of VU memory, here the renderer's mode). `python tools\vudis.py <image.bin> --follow <entry>`
disassembles a captured program.

## Run

```
build\bin\Release\toa.exe                              :: finds disc\ and "..\Tales of the Abyss (USA).iso"
build\bin\Release\toa.exe --iso D:\image.iso --disc D:\port\disc
```

`TOA_ISO` and `TOA_DISC` set the same paths. `TOA_DEBUG_UI=1` opens the runtime debugger at start (F1 toggles it).
`TOA_MISSING_FUNCTION=continue` keeps running past code the recompiler did not find. Memory cards go to
`build\bin\Release\memcards\`. A new card is blank, which the game's start-up check reports as "No memory card";
`python tools\mcformat.py build\bin\Release\memcards\Mcd001.ps2` formats it (only a blank card, or with `--force`).

For following a boot: `TOA_HLE_LOG=1` prints each replaced SDK call (arguments, caller, result; the first 20 of
each function, then every 1000th), `TOA_STATUS=<seconds>` prints the guest threads, their state, what they wait
on and the calls on their stacks (`TOA_STATUS_RAM=<file>` also writes the EE RAM), `PS2X_SIF_CMD_LOG=1` prints the
SIF commands between the EE and the IOP, `PS2X_RPC_LOG=1` the RPC calls with their replies and
`PS2X_SIF_DMA_LOG=1` the IOP-to-EE transfers. The runtime's own switches (`PS2X_*`) are listed in its sources; useful ones are
`PS2X_BRANCH_TRACE=<events>` with `PS2X_BRANCH_TRACE_FILE=<file>` (the last branches, written when code is missing,
a thread ends or the field count reaches `PS2X_BRANCH_TRACE_AT=<field>`), `PS2X_TRACE_SCHED=<first>:<last>:<file>` (thread switches between two field counts) and
`PS2X_PCSX2_SNAPSHOT_DIR=<folder>` (the GS image every 300 fields).

## Runtime switches

Environment variables for testing; players use the launcher.

| Part | Switches |
|---|---|
| Renderer | `PS2X_GS_RENDERER=native-vk` or `pcsx2` (as `Renderer` under `[Display]`; default `native-vk`, the port's own Vulkan renderer in `src/render/`). Above 60 fps the in-between frames are warped ones (`PS2X_FRAME_RATE_WARP_*`). `PS2X_GS_ROBUST=1` (default off): no present while the window is occluded or minimized; a lost GPU device is recreated, or after two losses within 15 s the game commits the memory cards and ends with exit code 3, writing `gs-crash.dmp` |
| Memory card | mcman's ECC and XOR routines run natively (`PS2X_IOP_NATIVE_MCMAN=0` turns them off); a state load refreshes mcman's card cache (`PS2X_STATE_MCMAN_REFRESH=0` turns it off); `PS2X_SAVE_FORMAT=card` keeps the card file; `PS2X_MC_BUFFER` |
| Sound | Native SPU2 engine (`PS2X_SND_NATIVE=0`: the emulated one); IOP sound modules compiled ahead of time by `tools/iop_recomp.py` (`PS2X_IOP_AOT=1`); CRI's music and voices mixed natively (`TOA_CRI_AUDIO=cri`: CRI's own path, [finding 013](findings/013-sound-adx.md)) |
| Movies | Own Sofdec/ADX player with libmpeg2 (`src/fmv/`); `TOA_FMV=ipu`: CRI's player on the emulated IPU |
| VU1 | `PS2X_VU1_GPU=verify` checks the game's VU1 runs against the compute shader ([finding 016](findings/016-vu1-gpu.md)) |

On Linux x86-64 `toa` also builds and runs headless for tests ([finding 012](findings/012-linux.md)).

## Layout

| Folder | What it is |
|---|---|
| `runtime/` | PS2Recomp: `ps2xRecomp` (recompiler), `ps2xRuntime`, `ps2xIOP`, from the Urban Reign port |
| `thirdparty/` | PCSX2's GS and the libraries it needs, DirectX-Headers |
| `cmake/` | Pinned dependency archives (`deps.cmake`) |
| `recomp/` | Recompiler configuration: main executable and overlays |
| `src/` | `toa.exe`: boot, paths, overlay selection |
| `tools/` | Disc check and extraction, executable preparation, staged copy of the generated code, memory card format, VU microcode disassembly |
| `docs/findings/` | What is known about the disc and the program, with the evidence |
| `disc/` | Files extracted from your disc, never committed |
| `generated/` | Output of the recompiler: the game's code, never committed or published on its own |
| `build/` | Build output |
