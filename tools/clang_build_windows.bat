@echo off
rem Builds toa and toa_launcher with clang-cl and Ninja into build\clang (docs/fork/STATUS.md). set JOBS=8 first.
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d "%~dp0.."
set "PATH=%CD%\..\toa-recomp\build\toolchain\ninja;%PATH%"
if not exist build\clang\build.ninja (
  cmake -S . -B build\clang -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-clang-cl-windows.cmake || exit /b 1
)
cmake --build build\clang --target toa toa_launcher -j %JOBS% || exit /b 1
