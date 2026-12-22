@echo off
rem Builds toa and toa_launcher with clang-cl and Ninja into build\clang (docs\BUILDING.md, "With clang-cl on Windows").
rem Before it: build.bat generate, with your disc image, writes generated\.
rem   set JOBS=8                    compilers at a time (8 by default; about 1 GB of memory each at most)
rem   set TOA_LLVM_ROOT=D:\llvm     an LLVM release somewhere else than build\toolchain
setlocal
cd /d "%~dp0.."
if not defined JOBS set "JOBS=8"
set "LLVM_NAME=clang+llvm-23.1.3-x86_64-pc-windows-msvc"
if not defined TOA_LLVM_ROOT set "TOA_LLVM_ROOT=%CD%\build\toolchain\%LLVM_NAME%"
set "TOA_LLVM_ROOT=%TOA_LLVM_ROOT:\=/%"
if not exist "%TOA_LLVM_ROOT%/bin/clang-cl.exe" (
  echo clang-cl not found in "%TOA_LLVM_ROOT%". Download
  echo   https://github.com/llvm/llvm-project/releases/download/llvmorg-23.1.3/%LLVM_NAME%.tar.xz
  echo and unpack it in build\toolchain, or set TOA_LLVM_ROOT to an unpacked LLVM release.
  exit /b 1
)
if not exist generated\register_functions.cpp (
  echo generated\ is empty: run "build.bat generate" first, with your disc image.
  exit /b 1
)
set "PATH=%PATH%;%ProgramFiles(x86)%\Microsoft Visual Studio\Installer"
where vswhere.exe >nul 2>nul || (echo Visual Studio 2022 or its Build Tools are not installed. & exit /b 1)
set "VS="
for /f "usebackq delims=" %%i in (`vswhere.exe -products * -version "[17.0,18.0)" -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
if not defined VS (echo Visual Studio 2022 has no C++ tools: add "Desktop development with C++". & exit /b 1)
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
if exist "%CD%\..\toa-recomp\build\toolchain\ninja\ninja.exe" set "PATH=%CD%\..\toa-recomp\build\toolchain\ninja;%PATH%"
rem Visual Studio's own Ninja comes with its component "C++ CMake tools for Windows".
where ninja >nul 2>nul || set "PATH=%PATH%;%VS%\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja"
where ninja >nul 2>nul || (echo Ninja not found: put ninja.exe in the PATH ^(winget install Ninja-build.Ninja^). & exit /b 1)
where cmake >nul 2>nul || set "PATH=%PATH%;%ProgramFiles%\CMake\bin"
if not exist build\clang\build.ninja (
  cmake -S . -B build\clang -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-clang-cl-windows.cmake "-DTOA_LLVM_ROOT=%TOA_LLVM_ROOT%" || exit /b 1
)
cmake --build build\clang --target toa toa_launcher -j %JOBS% || exit /b 1
echo Done: build\clang\bin\toa.exe and toa_launcher.exe
