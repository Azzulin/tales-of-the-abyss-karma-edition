@echo off
rem Builds Tales of the Abyss from your disc image: extracts the program, recompiles it and builds toa.exe.
rem   build.bat                     uses "..\Tales of the Abyss (USA).iso"
rem   build.bat generate            stops once generated\ is up to date (tools\remote_build.py compiles elsewhere)
rem   build.bat jp [generate]       the Japanese release (SLPS-25586): "..\Tales of the Abyss (Japan, Asia).iso" into
rem                                 disc-jp\, build-jp\ and generated-jp\, builds toa_jp.exe (tools/generate.sh --region jp)
rem   set DISC=path\to\image.iso    to use another location
setlocal
cd /d "%~dp0"
rem One set of folders per release (the USA one is the old layout): D disc files, B build folder, G generated code.
set "R=usa" & set "D=disc" & set "B=build" & set "G=generated" & set "CFG=recomp" & set "ELF=SLUS_213.86" & set "SUF=_US"
set "REGION_ARGS=" & set "MAP=" & set "GAME=toa"
set "LABEL=USA, SLUS-21386" & set "DISC_DEFAULT=..\Tales of the Abyss (USA).iso"
if /i "%~1"=="jp" (
    set "R=jp" & set "D=disc-jp" & set "B=build-jp" & set "G=generated-jp" & set "CFG=recomp\jp" & set "ELF=SLPS_255.86" & set "SUF="
    set "REGION_ARGS=-DTOA_REGION=JP" & set "MAP=--region-map src\region\region_jp.h" & set "GAME=toa_jp"
    set "LABEL=Japan, SLPS-25586" & set "DISC_DEFAULT=..\Tales of the Abyss (Japan, Asia).iso"
    shift
)
if not defined DISC set "DISC=%DISC_DEFAULT%"
set "CMAKE=cmake"
where cmake >nul 2>nul || set "CMAKE=%ProgramFiles%\CMake\bin\cmake.exe"

if not exist "%DISC%" (
    echo Disc image not found: "%DISC%"
    echo Put your Tales of the Abyss ^(%LABEL%^) image there, or set DISC=path\to\image.iso first.
    goto :fail
)
rem extract refuses any other disc: SYSTEM.CNF must boot the release's program and every file must match its retail disc.
python tools\disc.py extract "%DISC%" %D% || goto :fail
if not exist "%D%\%ELF%" (echo %D%\ holds another release's files ^(no %ELF%^). & goto :fail)
rem The recompilers are the same for both releases: built once in build\.
"%CMAKE%" -S . -B build -G "Visual Studio 17 2022" -A x64 || goto :fail
"%CMAKE%" --build build --config Release --target ps2_recomp vu1_recomp --parallel || goto :fail
if not exist %B% mkdir %B%
python tools\prep_elf.py %D%\%ELF% %B%\%ELF%.elf || goto :fail
for %%o in (BTL SKIT FIELD SFD) do (
    python tools\ovl2elf.py %D%\OV_PDVD_%%o%SUF%.OVL %B%\OV_PDVD_%%o%SUF%.elf || goto :fail
)

rem Function maps: the functions only reached through pointers (each module also searches the others' data).
set "OVLS=%B%\OV_PDVD_BTL%SUF%.elf %B%\OV_PDVD_SKIT%SUF%.elf %B%\OV_PDVD_FIELD%SUF%.elf %B%\OV_PDVD_SFD%SUF%.elf"
python tools\funcmap.py %B%\%ELF%.elf %B%\toa_functions.csv %OVLS% || goto :fail
for %%o in (btl skit field sfd) do (
    python tools\funcmap.py %B%\OV_PDVD_%%o%SUF%.elf %B%\ovl_%%o_functions.csv %B%\%ELF%.elf || goto :fail
)

rem The recompiler writes into build\recomp-out\; only the files that changed reach generated\, so the next build
rem compiles only those.
if exist %B%\recomp-out rd /s /q %B%\recomp-out
if exist %B%\recomp-out (echo %B%\recomp-out is in use and cannot be replaced. & goto :fail)
echo Recompiling (logs: %B%\recomp*.log)...
build\bin\Release\ps2_recomp.exe %CFG%\toa.toml > %B%\recomp.log 2>&1 || goto :fail
for %%o in (btl skit field sfd) do (
    build\bin\Release\ps2_recomp.exe %CFG%\ovl_%%o.toml > %B%\recomp_%%o.log 2>&1 || goto :fail
)
rem ee_native.cpp's routines made from recompiled functions (generated\ee_native).
rem They are made from the exact form of their functions (ram_fast = "off"), also when recomp\toa.toml has "fast":
rem tools\recomp_variant.py writes that toml copy, recompiled into build\recomp-exact only for this.
python tools\recomp_variant.py %CFG%\toa.toml %B%\toa_exact.toml %B%/recomp-exact || goto :fail
if exist %B%\recomp-exact rd /s /q %B%\recomp-exact
build\bin\Release\ps2_recomp.exe %B%\toa_exact.toml > %B%\recomp_exact.log 2>&1 || goto :fail
python tools\gen_local.py %MAP% %B%\recomp-exact %B%\recomp-out\ee_native\ee_native_gen.inc > %B%\gen_local.log || goto :fail
rd /s /q %B%\recomp-exact
rem src\undub_talk.cpp's copy of the talk command for undubbed images (generated\undub_talk_variant.inc), USA only.
if /i "%R%"=="usa" (
    python -I tools\gen_undub_talk.py %B%\recomp-out %B%\recomp-out\undub_talk_variant.inc > %B%\gen_undub_talk.log || goto :fail
)
rem The VU1 microprograms as C++: every program the executables upload (tools\vu1_scan.py), with the images recorded
rem with PS2X_VU1_CAPTURE=build\vu1-capture (docs\BUILDING.md) when that folder exists.
python -I tools\vu1_scan.py %D% %B%\vu1-images build\vu1-capture > %B%\vu1_scan.log || goto :fail
build\bin\Release\vu1_recomp.exe %B%\vu1-images %B%\recomp-out\vu1 > %B%\vu1_recomp.log 2>&1 || goto :fail
rem Japanese release: the IOP sound modules compiled ahead of time, as tools/generate.sh does (its checks ran with them).
if /i "%R%"=="jp" (
    python tools\iop_recomp.py --disc %D% --out %B%\recomp-out\iop libsd modhsyn modmidi modsein cei pfm sdm > %B%\iop_recomp.log || goto :fail
)
python tools\sync_tree.py %B%\recomp-out %G% || goto :fail
rem Japanese release: the HLE list of its executable must equal src\sdk_functions_jp.inc, checked in: stop on a change.
if /i "%R%"=="jp" (
    python tools\find_sdk.py %D%\%ELF% %G% %B%\sdk_functions_jp.inc > %B%\find_sdk.log || goto :fail
    fc /b %B%\sdk_functions_jp.inc src\sdk_functions_jp.inc >nul || (echo %B%\sdk_functions_jp.inc differs from src\sdk_functions_jp.inc. & goto :fail)
)
if /i "%~1"=="generate" (echo Done: %G%\ & exit /b 0)

rem Configure again: the game's targets exist once generated\ is filled.
"%CMAKE%" -S . -B %B% -G "Visual Studio 17 2022" -A x64 %REGION_ARGS% || goto :fail
rem One project at a time (-m:1): each game library already compiles on every core (/MP); projects in parallel on
rem top of that ran ~40 compilers on 8 cores and slowed everything down.
"%CMAKE%" --build %B% --config Release --target toa toa_launcher -- -m:1 || goto :fail
echo Done: %B%\bin\Release\%GAME%.exe and toa_launcher.exe
exit /b 0

:fail
echo Build failed.
exit /b 1
