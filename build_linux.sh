#!/usr/bin/env bash
# Builds Tales of the Abyss Karma Edition for Linux and Steam Deck from your own disc image, in one step:
#
#   ./build_linux.sh "/path/to/Tales of the Abyss (USA).iso"
#
# It installs what is missing (apt, dnf or pacman; asks for your password through sudo), downloads the compiler into build/toolchain, turns the
# game's program into C++ and compiles it. Run it again after a stop or a "git pull": it goes on from where it was.
# The result is build/linux/bin: ./build/linux/bin/toa_launcher (or steam-deck.sh there, without WebKitGTK).
#   --jobs N        files compiled at a time (default: what the memory allows, 8 at most)
#   --no-install    do not install packages: only say which are needed
#   --container     build in an Ubuntu 22.04 container (podman or docker): nothing is installed on this system. The way on SteamOS and
#                   other systems that cannot install packages, and the one whose result runs on the most distributions
#   --package V     also make dist/TalesOfTheAbyssKarmaEdition-V-linux-steamdeck.tar.gz (V: a version of CHANGELOG.md); with --container or on Ubuntu 22.04
#   --source URL    where your source code is, for the package (GPL-3.0)
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")"
iso='' jobs='' install=1 container=0 version='' source=https://github.com/Azzulin/tales-of-the-abyss-karma-edition
die() { printf '\nerror: %s\n' "$*" >&2; exit 1; }
step() { printf '\n== %s\n' "$*"; }
while [[ $# -gt 0 ]]; do
    case $1 in
        --jobs) jobs=${2:?}; shift 2;; --no-install) install=0; shift;; --container) container=1; shift;;
        --package) version=${2:?}; shift 2;; --source) source=${2:?}; shift 2;;
        -h|--help) sed -n '2,/^set /{/^set /d;s/^# \{0,1\}//;p}' "$0"; exit 0;;
        -*) die "unknown option $1 (--help shows them)";; *) iso=$1; shift;;
    esac
done
[[ $(uname -s) == Linux && $(uname -m) == x86_64 ]] || die "this needs a 64-bit Intel or AMD Linux (on Windows: build_windows.bat, or this script in WSL 2)"

name_disc() { # the launcher and the game start with this disc image; settings that are there stay
    [[ -z $1 || -e build/linux/bin/toa.ini ]] || printf '[Game]\nIso=%s\n' "$1" > build/linux/bin/toa.ini
}

# ---- The disc image: needed the first time, and remembered.
mkdir -p build
if [[ -z $iso && -f build/disc-image.txt ]]; then iso=$(cat build/disc-image.txt); fi
if [[ -z $iso && ! -f disc/SLUS_213.86 ]]; then die "name your disc image: ./build_linux.sh \"/path/to/Tales of the Abyss (USA).iso\""; fi
if [[ -n $iso ]]; then
    if [[ -f $iso ]]; then iso=$(readlink -f "$iso"); printf '%s\n' "$iso" > build/disc-image.txt
    elif [[ -f disc/SLUS_213.86 ]]; then iso=
    else die "there is no file $iso"; fi
fi
case $PWD in
    /mnt/[a-z]/*) echo "note: this folder is on a Windows drive, where compiling in WSL is several times slower. Better: git clone into your Linux home folder.";;
esac
free=$(df -Pk . | awk 'NR == 2 { print int($4 / 1048576) }')
[[ -d build/linux/src || $free -ge 12 ]] || die "about 12 GB of free disk space are needed, $free GB are free here"

# ---- In a container: this script again, inside it.
if [[ $container == 1 ]]; then
    engine=$(command -v podman || command -v docker) || die "--container needs podman or docker"
    args=(--jobs "${jobs:-$(($(nproc) < 8 ? $(nproc) : 8))}" --source "$source")
    [[ -z $version ]] || args+=(--package "$version")
    mount=(-v "$PWD:/karma")
    [[ -z $iso ]] || { mount+=(-v "$iso:/disc.iso:ro"); args+=(/disc.iso); }
    # Docker's root would own the files made; podman's is this user already.
    [[ $engine == */podman ]] || mount+=(-e KARMA_OWNER="$(id -u):$(id -g)")
    # --security-opt: Fedora and others keep a container out of the home folder otherwise.
    "$engine" run --rm --security-opt label=disable "${mount[@]}" docker.io/library/ubuntu:22.04 \
        bash /karma/build_linux.sh "${args[@]}"
    [[ -z $iso ]] || printf '%s\n' "$iso" > build/disc-image.txt
    name_disc "$iso"
    exit 0
fi

# ---- Packages.
. /etc/os-release
if [[ -n ${KARMA_OWNER:-} ]]; then export GIT_CONFIG_COUNT=1 GIT_CONFIG_KEY_0=safe.directory GIT_CONFIG_VALUE_0='*'; fi # Docker's root in the user's folder
[[ -z $version || "$ID ${VERSION_ID:-}" == "ubuntu 22.04" ]] || die "--package needs --container here: what this system makes would not start on older ones"
sudo=; [[ $(id -u) == 0 ]] || sudo=sudo
case " $ID ${ID_LIKE:-} " in
    *" steamos "*) die "SteamOS cannot install the packages: use ./build_linux.sh --container \"$iso\"";;
    *" debian "*|*" ubuntu "*)
        packages=(g++-14 libc6-dev ninja-build git curl ca-certificates xz-utils zstd file binutils python3 pkg-config libx11-dev libxext-dev libxrandr-dev libxinerama-dev
            libxcursor-dev libxi-dev libxfixes-dev libxss-dev libxtst-dev libxkbcommon-dev libgl-dev libglu1-mesa-dev libegl-dev libvulkan-dev libwayland-dev
            libdecor-0-dev libpng-dev zlib1g-dev libasound2-dev libpulse-dev libdbus-1-dev libudev-dev libgtk-3-dev libwebkit2gtk-4.1-dev)
        missing=(); for p in "${packages[@]}"; do [[ $(dpkg-query -W -f '${db:Status-Status}' "$p" 2>/dev/null) == installed ]] || missing+=("$p"); done
        manager() {
            export DEBIAN_FRONTEND=noninteractive
            $sudo apt-get update -q
            if ! apt-cache show g++-14 >/dev/null 2>&1; then # Ubuntu 22.04: GCC 14's library comes from Ubuntu's own toolchain archive
                [[ $ID == ubuntu ]] || die "$PRETTY_NAME has no g++-14: use --container"
                $sudo apt-get install -y -q software-properties-common gpg-agent
                $sudo add-apt-repository -y ppa:ubuntu-toolchain-r/test
                $sudo apt-get update -q
            fi
            $sudo apt-get install -y -q --no-install-recommends "$@"
        };;
    *" fedora "*)
        packages=(gcc-c++ ninja-build git curl xz zstd file binutils python3 pkgconf-pkg-config libX11-devel libXext-devel libXrandr-devel libXinerama-devel libXcursor-devel
            libXi-devel libXfixes-devel libXScrnSaver-devel libXtst-devel libxkbcommon-devel mesa-libGL-devel mesa-libGLU-devel mesa-libEGL-devel vulkan-loader-devel
            wayland-devel libdecor-devel libpng-devel zlib-devel alsa-lib-devel pulseaudio-libs-devel dbus-devel systemd-devel gtk3-devel webkit2gtk4.1-devel)
        missing=(); for p in "${packages[@]}"; do rpm -q --whatprovides "$p" >/dev/null 2>&1 || missing+=("$p"); done
        manager() { $sudo dnf install -y "$@"; };;
    *" arch "*)
        packages=(gcc ninja git curl xz zstd file binutils python pkgconf libx11 libxext libxrandr libxinerama libxcursor libxi libxfixes libxss libxtst libxkbcommon libglvnd glu
            vulkan-headers vulkan-icd-loader wayland libdecor libpng zlib alsa-lib libpulse dbus systemd-libs gtk3 webkit2gtk-4.1)
        missing=(); for p in "${packages[@]}"; do pacman -Qq "$p" >/dev/null 2>&1 || missing+=("$p"); done
        manager() { $sudo pacman -S --needed --noconfirm "$@"; };;
    *) die "$PRETTY_NAME: this script knows Ubuntu, Debian, Fedora and Arch. Use --container (podman or docker)";;
esac
if [[ ${#missing[@]} -gt 0 ]]; then
    step "Packages: ${missing[*]}"
    [[ $install == 1 ]] || die "install these packages first"
    manager "${missing[@]}"
fi

# ---- The compiler and CMake, for this folder only (checked against their published SHA-256).
tools=$PWD/build/toolchain llvm=$PWD/build/toolchain/llvm-linux cmake=$PWD/build/toolchain/cmake-linux
mkdir -p "$tools"
fetch() { # url file sha256
    [[ -f $2 ]] && echo "$3  $2" | sha256sum -c --status && return
    curl -fL --retry 5 --retry-delay 3 -C - -o "$2" "$1" || { rm -f "$2"; curl -fL --retry 5 -o "$2" "$1"; }
    echo "$3  $2" | sha256sum -c --status || { rm -f "$2"; die "the download of $1 is damaged: run this again"; }
}
if [[ ! -f $cmake/done ]]; then
    step "CMake 3.31.6"
    fetch https://github.com/Kitware/CMake/releases/download/v3.31.6/cmake-3.31.6-linux-x86_64.tar.gz "$tools/cmake.tar.gz" \
        5a1133ff103c71eb5120e2cc3de922733e7d8a26a98ae716397e8676adb367bf
    rm -rf "$cmake"; mkdir -p "$cmake"; tar -xzf "$tools/cmake.tar.gz" -C "$cmake" --strip-components=1
    touch "$cmake/done"; rm -f "$tools/cmake.tar.gz"
fi
if [[ ! -f $llvm/done ]]; then
    step "LLVM 23.1.3 (1.2 GB to download)"
    fetch https://github.com/llvm/llvm-project/releases/download/llvmorg-23.1.3/LLVM-23.1.3-Linux-X64.tar.zst "$tools/llvm.tar.zst" \
        14d2f701eb68fb799001bdea6231048f3990690fa2f406d563555ff8f744daba
    rm -rf "$llvm"; mkdir -p "$llvm"
    zstd -dc --long=31 "$tools/llvm.tar.zst" | tar -xf - -C "$llvm" --strip-components=1 --wildcards '*/bin/clang' '*/bin/clang++' '*/bin/clang-23' '*/bin/clang-scan-deps' \
        '*/bin/lld' '*/bin/ld.lld' '*/bin/llvm-ar' '*/bin/llvm-ranlib' '*/bin/llvm-strip' '*/bin/llvm-objcopy' '*/lib/clang/*'
    "$llvm/bin/clang" --version >/dev/null || die "the compiler does not start on this system: use --container"
    touch "$llvm/done"; rm -f "$tools/llvm.tar.zst"
fi
for f in env.h shaderc.h status.h visibility.h; do # an optional renderer's header; the library is not needed
    [[ -s $tools/shaderc/shaderc/$f ]] || curl -fsSL --retry 5 --create-dirs -o "$tools/shaderc/shaderc/$f" "https://raw.githubusercontent.com/google/shaderc/v2024.4/libshaderc/include/shaderc/$f"
done
export PATH=$cmake/bin:$PATH

if [[ -z $jobs ]]; then
    memory=$(awk '/MemAvailable/ { print int($2 / 1048576) }' /proc/meminfo) jobs=$(nproc)
    [[ $jobs -le 8 ]] || jobs=8
    [[ $jobs -le $((memory + 1)) ]] || jobs=$((memory + 1)) # about 1 GB each
fi

# ---- The game's program, from the disc image to C++.
if [[ -n $iso ]]; then
    step "Your disc image: $iso"
    python3 tools/disc.py extract "$iso" disc || die "this image cannot be used: it must be the USA release (SLUS-21386) as a plain .iso"
fi
# What another system compiled (in a container and out of it, or before an upgrade) cannot be mixed with this one's. bin keeps the saves and settings.
system="$ID ${VERSION_ID:-}"
if [[ -d build/linux-tools && $(cat build/linux-system.txt 2>/dev/null) != "$system" ]]; then
    rm -rf build/linux-tools
    [[ ! -d build/linux ]] || find build/linux -mindepth 1 -maxdepth 1 ! -name bin -exec rm -rf {} +
fi
printf '%s\n' "$system" > build/linux-system.txt
common=(-G Ninja -DCMAKE_BUILD_TYPE=Release -DTOA_LLVM_ROOT="$llvm" -Wno-dev)
step "The recompiler"
cmake -S . -B build/linux-tools "${common[@]}" -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-linux-clang.cmake > build/linux-tools.log 2>&1 || { tail -20 build/linux-tools.log; die "configuring failed (build/linux-tools.log)"; }
cmake --build build/linux-tools --target ps2_recomp vu1_recomp -j "$jobs" >> build/linux-tools.log 2>&1 || { grep -E "error|FAILED" build/linux-tools.log | head -20; die "see build/linux-tools.log"; }
# Again only when the recompiler, its settings or the disc's files changed.
stamp=$(cat build/linux-tools/bin/ps2_recomp build/linux-tools/bin/vu1_recomp disc/* $(find recomp tools -maxdepth 1 -type f \( -path "recomp/*" -o -name "*.py" -o -name generate.sh \) | sort) | sha256sum | cut -d' ' -f1)
if [[ ! -f generated/register_functions.cpp || $(cat build/generated.stamp 2>/dev/null) != "$stamp" ]]; then
    step "Turning the game's program into C++ (some minutes)"
    TOOLS=build/linux-tools/bin sh tools/generate.sh || die "see build/recomp*.log"
    printf '%s\n' "$stamp" > build/generated.stamp
fi

# ---- The game and the launcher.
step "Compiling with $jobs jobs (half an hour to two hours the first time)"
if [[ $ID == ubuntu && $VERSION_ID == 22.04 ]]; then # Ubuntu 22.04 is its own sysroot: the result runs on every system with glibc 2.35
    export TOA_JAMMY_SYSROOT=/
    toolchain=cmake/toolchain-linux-jammy.cmake
else # for this system and newer ones
    toolchain=cmake/toolchain-linux-clang.cmake
fi
cmake -S . -B build/linux "${common[@]}" -DCMAKE_TOOLCHAIN_FILE=$toolchain -DTOA_TOOLS_ONLY=OFF -DTOA_LINUX_LAUNCHER=ON -DTOA_EMBED_SOURCE_ROOT=OFF \
    -DSHADERC_INCLUDE_DIR="$tools/shaderc" > build/linux.log 2>&1 || { tail -30 build/linux.log; die "configuring failed (build/linux.log)"; }
set +e
nice -n 10 cmake --build build/linux --target toa toa_launcher -j "$jobs" 2>&1 | tee -a build/linux.log | grep --line-buffered -E '^\[[0-9]*(00|[0-9])/[0-9]+\] Linking|^\[[0-9]*00/|error:|FAILED'
status=${PIPESTATUS[0]}
set -e
[[ $status == 0 ]] || die "the build stopped (build/linux.log). Out of memory? Try --jobs 2. Run this again: it goes on from where it was"
[[ -x build/linux/bin/toa && -x build/linux/bin/toa_launcher ]] || die "the build did not finish (build/linux.log)"
cp tools/release/steam-deck.sh build/linux/bin/
[[ $iso == /disc.iso ]] || name_disc "$iso"
python3 tools/icon_png.py resources/toa.ico build/linux/bin/toa.png
if [[ -n $version ]]; then
    step "The package"
    bash tools/package_release_linux.sh --version "$version" --build build/linux --source "$source"
fi
[[ -z ${KARMA_OWNER:-} ]] || chown -R "$KARMA_OWNER" build disc generated .deps $([[ -d dist ]] && echo dist) 2>/dev/null || true
printf '\nDone: %s\nPlay: ./build/linux/bin/toa_launcher\n' "$PWD/build/linux/bin"
