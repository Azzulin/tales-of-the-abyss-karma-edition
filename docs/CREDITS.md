# Credits

Tales of the Abyss Karma Edition is a fork. Most of what makes the game run on a PC was made by the people below.

## The game

*Tales of the Abyss* was developed by **Namco Tales Studio** and published by **Namco** (now **Bandai Namco
Entertainment**). The game, its story, characters, art, music and voices are theirs and of the people who made it. This
project is not affiliated with them.

## The port

**[Tales of the Abyss: Rebirth PC](https://github.com/LostTheCodeInside/tales-of-the-abyss-rebirth-pc)** by
**[LostTheCodeInside](https://github.com/LostTheCodeInside)** is the base of this fork (version 0.7.0, commit `939e834`,
GPL-3.0-or-later). Their work includes:

- the recompiler set-up for this game, the boot, the overlays and the documented [findings](findings/);
- the native Vulkan renderer, widescreen, 60 fps and above, and texture upscaling;
- the launcher, saves, save states, cheats, texture packs and the settings panel;
- the autosave, the title menu with New Game+, skipping cutscenes, volume sliders and the import of PCSX2 saves;
- the Japanese disc, Linux and macOS;
- the program's icon and most of the documents in this repository.

You can support their work on [Ko-fi](https://ko-fi.com/lostthecodeinside).

## Karma Edition

- **[Azzulin](https://github.com/Azzulin)**: idea, direction, side stories and decisions. What was added is in the
  [README](../README.md#what-karma-edition-adds) and the [changelog](../CHANGELOG.md).
- **Claude** (Anthropic): the AI assistant the fork's code, tools and documents were written with. The commits say so.

## The projects the port rests on

| Project | By | Used for | Licence |
|---|---|---|---|
| [PS2Recomp](https://github.com/ran-j/PS2Recomp) | ran-j and [contributors](https://github.com/ran-j/PS2Recomp/graphs/contributors) | the static recompiler and the PS2 runtime (`runtime/`) | GPL-3.0, `runtime/LICENSE` |
| PS2Recomp's `sotc-port` branch, now at [LightVelox/PS2Recomp](https://github.com/LightVelox/PS2Recomp) (before: TaylorNAlbarnaz/PS2Recomp) | LightVelox / TaylorNAlbarnaz | the version of PS2Recomp the runtime comes from | GPL-3.0 |
| [Shadow of the Colossus port](https://github.com/LightVelox/sotc-vibe-pc) | LightVelox | the port that branch was made for | GPL-3.0 |
| [Urban Reign port](https://github.com/thiagordsfx/urban-reign-recomp) | thiagordsfx | the runtime with its changes, the IOP, the bridge to PCSX2's GS (`runtime/`, `thirdparty/pcsx2-gs`) | GPL-3.0 |
| [PCSX2](https://github.com/PCSX2/pcsx2) (commit `2954ebe`) | the PCSX2 team | the GS renderer (`thirdparty/pcsx2`), and the reference for how the game should look and behave | GPL-3.0, `thirdparty/pcsx2/COPYING.GPLv3` |
| [Ace Combat 5 static recompilation](https://github.com/sal063/Ace-Combat-5-Static-recompilation) | sal063 | the IPU decoder (`runtime/ps2xRuntime/src/lib/ipu/`) | Apache-2.0, `licenses/AC5-Recomp-APACHE-2.0.txt` |

## Libraries and assets in the program

| Library | By | Used for | Licence |
|---|---|---|---|
| [raylib](https://github.com/raysan5/raylib) | Ramon Santamaria (raysan5) and contributors | the game's window | zlib, `licenses/raylib-zlib.txt` |
| [GLFW](https://github.com/glfw/glfw) (in raylib) | Marcus Geelnard, Camilla Löwy and contributors | the game's window | zlib, `licenses/GLFW-zlib.txt` |
| [miniaudio](https://github.com/mackron/miniaudio) (in raylib) | David Reid | sound output | public domain or MIT-0, `licenses/miniaudio-PublicDomain-or-MIT0.txt` |
| [SDL3](https://github.com/libsdl-org/SDL) | Sam Lantinga and contributors | controllers | zlib, `licenses/SDL3-zlib.txt` |
| [hidapi](https://github.com/libusb/hidapi) (in SDL3) | Alan Ott, Signal 11 Software | PlayStation, Switch and other controllers | BSD-3-Clause, `licenses/SDL3-hidapi-BSD.txt` |
| [Dear ImGui](https://github.com/ocornut/imgui) | Omar Cornut and contributors | the panels over the game | MIT, `licenses/DearImGui-MIT.txt` |
| [rlImGui](https://github.com/raylib-extras/rlImGui) | Jeffery Myers | Dear ImGui with raylib | zlib, `licenses/rlImGui-zlib.txt` |
| [libmpeg2](https://libmpeg2.sourceforge.io/) 0.5.1 | Aaron Holtzman, Michel Lespinasse, Sam Hocevar, Christophe Massiot and contributors | the movies' video (`src/fmv`) | GPL-2.0-or-later, `licenses/libmpeg2-GPL-2.0.txt` |
| [Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN) | Xintao Wang and contributors | the network weights of "AI" texture upscaling (`models/`) | BSD-3-Clause, `licenses/Real-ESRGAN-BSD-3.txt` |
| [xBRZ](https://sourceforge.net/projects/xbrz/) 1.9 | Zenju | texture upscaling (`thirdparty/xbrz`) | GPL-3.0 with the author's exception, `licenses/xBRZ-GPL-3.0.txt` |
| [Anime4K](https://github.com/bloc97/Anime4K), commit `7684e95` | bloc97 | sharper movies (`src/render/anime4k`: its GLSL networks ported to HLSL, weights unchanged) | MIT, `licenses/Anime4K-MIT.txt` |
| [zlib](https://github.com/madler/zlib) 1.3.1 | Jean-loup Gailly, Mark Adler | texture packs (`thirdparty/zlib`) | zlib, `licenses/zlib-Zlib.txt` |
| [dr_libs](https://github.com/mackron/dr_libs) | David Reid | Karma Edition's music player: MP3, FLAC, WAV | public domain or MIT-0, `licenses/dr_libs-PublicDomain-or-MIT0.txt` |
| [stb](https://github.com/nothings/stb) | Sean Barrett | Karma Edition's music player: Ogg Vorbis | MIT or public domain, `licenses/stb-MIT-or-PublicDomain.txt` |
| [rcheevos](https://github.com/RetroAchievements/rcheevos) 12.5.0 | RetroAchievements and contributors | Karma Edition's achievements. The achievements themselves are made by the [RetroAchievements](https://retroachievements.org) community, which has no part in this project | MIT, `licenses/rcheevos-MIT.txt` |
| [WebView2 SDK](https://www.nuget.org/packages/Microsoft.Web.WebView2) | Microsoft | the launcher's window | BSD-3-Clause, `licenses/WebView2-SDK-LICENSE.txt` |
| [Material Icons](https://fonts.google.com/icons) | Google | the launcher's icons (`launcher/ui/icons.svg`) | Apache-2.0, `licenses/Material-Icons-APACHE-2.0.txt` |
| [Roboto](https://github.com/googlefonts/roboto) | Christian Robertson, Google | the text of the panels over the game | Apache-2.0, `licenses/Roboto-APACHE-2.0.txt` |
| [Noto Serif](https://github.com/notofonts/latin-greek-cyrillic) | Google | the autosave notice's text | OFL-1.1, `licenses/NotoSerif-OFL.txt` |
| [Vulkan Headers](https://github.com/KhronosGroup/Vulkan-Headers) | The Khronos Group | the renderers | Apache-2.0 or MIT, `licenses/Vulkan-Headers.txt` |
| [Vulkan Memory Allocator](https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator), [D3D12 Memory Allocator](https://github.com/GPUOpen-LibrariesAndSDKs/D3D12MemoryAllocator) | AMD | the renderers | MIT, `licenses/VulkanMemoryAllocator-MIT.txt`, `licenses/D3D12MemoryAllocator-MIT.txt` |
| [DirectX-Headers](https://github.com/microsoft/DirectX-Headers), [WIL](https://github.com/microsoft/wil) | Microsoft | PCSX2's Direct3D renderer | MIT, `licenses/DirectX-Headers-MIT.txt`, `licenses/WIL-MIT.txt` |
| [FidelityFX CAS](https://github.com/GPUOpen-Effects/FidelityFX-CAS) | AMD | sharpening in PCSX2's renderer | MIT, in `resources/shaders/common/ffx_cas.h` |
| [fmt](https://github.com/fmtlib/fmt) | Victor Zverovich and contributors | text formatting | MIT, `licenses/fmt-MIT.txt` |
| [fast_float](https://github.com/fastfloat/fast_float) | the fast_float authors | reading numbers | MIT, `licenses/fast_float-MIT.txt` |
| [cpuinfo](https://github.com/pytorch/cpuinfo), clog | Marat Dukhan, Google, Facebook and contributors | what the processor can do | BSD-2-Clause, `licenses/cpuinfo-BSD-2.txt`, `licenses/clog-BSD-2.txt` |
| [Xbyak](https://github.com/herumi/xbyak) | MITSUNARI Shigeo (herumi) | PCSX2's code generator | BSD-3-Clause, `licenses/xbyak-BSD-3.txt` |
| [xxHash](https://github.com/Cyan4973/xxHash) | Yann Collet | hashing | BSD-2-Clause, `licenses/xxHash-BSD-2.txt` |
| [sse2neon](https://github.com/DLTcollab/sse2neon) | the sse2neon contributors | Apple Silicon builds only | MIT, `thirdparty/licenses/sse2neon-MIT.txt` |
| Visual C++ runtime | Microsoft | `msvcp140.dll`, `vcruntime140*.dll` in the release | Microsoft's redistribution terms |

## Tools used to build and study the game

These are not part of the released program.

| Tool | By | Used for | Licence |
|---|---|---|---|
| [ELFIO](https://github.com/serge1/ELFIO) | Serge Lamikhov-Center | the recompiler | MIT |
| [toml11](https://github.com/ToruNiina/toml11) | Toru Niina | the recompiler | MIT |
| [rabbitizer](https://github.com/Decompollaborate/rabbitizer) | Decompollaborate | the recompiler | MIT |
| [libdwarf](https://github.com/davea42/libdwarf-code) | David Anderson and contributors | the recompiler | LGPL-2.1 |
| [LLVM](https://llvm.org/) (clang-cl, lld) | the LLVM project | compiling the release | Apache-2.0 with LLVM exception |
| [DirectX Shader Compiler](https://github.com/microsoft/DirectXShaderCompiler) | Microsoft and contributors | compiling the shaders | University of Illinois/NCSA |
| [xwin](https://github.com/Jake-Shadle/xwin) | Jake Shadle | Rebirth PC's builds on Linux | MIT or Apache-2.0 |
| [Redump](http://redump.org/disc/3798/) | the Redump community | the reference hashes of the USA disc (`tools/disc.py`) | - |
| [decomp.me compilers](https://github.com/decompme/compilers), [wibo](https://github.com/decompals/wibo) | the decompilation community | finding out which compiler made the game ([finding 002](findings/002-compiler.md)) | - |

## Missing or wrong?

If your work is here and is not credited, or is credited wrongly, please
[open an issue](https://github.com/Azzulin/tales-of-the-abyss-karma-edition/issues) and it will be corrected.
