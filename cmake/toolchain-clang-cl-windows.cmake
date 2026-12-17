# Builds toa.exe on Windows itself with LLVM's clang-cl and lld-link, against the MSVC CRT and Windows SDK of an
# installed Visual Studio (run from a "x64 Native Tools" environment: vcvars64.bat sets INCLUDE, LIB and PATH).
# The flags are those of cmake/toolchain-clang-cl.cmake, the cross build from Linux, which the releases use.
#
#   cmake -S . -B build-clang -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-clang-cl-windows.cmake
#         -DTOA_LLVM_ROOT=<llvm>
set(TOA_LLVM_ROOT "${CMAKE_CURRENT_LIST_DIR}/../build/toolchain/clang+llvm-23.1.3-x86_64-pc-windows-msvc"
    CACHE PATH "LLVM release with clang-cl and lld-link")
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES TOA_LLVM_ROOT)
set(CMAKE_TRY_COMPILE_CONFIGURATION Release)

set(CMAKE_C_COMPILER "${TOA_LLVM_ROOT}/bin/clang-cl.exe")
set(CMAKE_CXX_COMPILER "${TOA_LLVM_ROOT}/bin/clang-cl.exe")
set(CMAKE_LINKER "${TOA_LLVM_ROOT}/bin/lld-link.exe")
set(CMAKE_AR "${TOA_LLVM_ROOT}/bin/llvm-lib.exe")
set(CMAKE_RC_COMPILER "${TOA_LLVM_ROOT}/bin/llvm-rc.exe")
set(CMAKE_MT "${TOA_LLVM_ROOT}/bin/llvm-mt.exe")

# SSE4.1 (the runtime and PCSX2's GS need it) and no FMA contraction, as in the Linux cross build.
set(CMAKE_C_FLAGS_INIT "-msse4.1 /clang:-ffp-contract=off")
set(CMAKE_CXX_FLAGS_INIT "-msse4.1 /clang:-ffp-contract=off")
set(CMAKE_EXE_LINKER_FLAGS_INIT "/manifest:no /pdbaltpath:%_PDB%")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "/manifest:no /pdbaltpath:%_PDB%")
set(CMAKE_MODULE_LINKER_FLAGS_INIT "/manifest:no /pdbaltpath:%_PDB%")
