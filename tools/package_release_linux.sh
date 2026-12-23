#!/usr/bin/env bash
# The Linux and Steam Deck release asset: dist/TalesOfTheAbyssKarmaEdition-<version>-linux-steamdeck.tar.gz, one folder:
#   toa_launcher  launcher-ui/   the launcher (GTK 3 + webkit2gtk-4.1 from the system)
#   toa  libSDL3.so.0            the game (USA release; toa_jp too when it was built), SDL3 found next to it ($ORIGIN)
#   steam-deck.sh                sets the game up without the launcher: the disc image, a menu entry, Steam
#   toa.png       LICENSE  licenses/  CHANGELOG.md  PLAYING.md  INSTALL.md  CREDITS.md  README.txt
#   recomplauncher.json   tells launchers that install from GitHub releases (Quiver) to start toa_launcher
# The game keeps toa.ini, memcards, savedata and the disc files in this folder, so it must stay writable.
# The binaries come from the release build (cmake/toolchain-linux-jammy.cmake, -DTOA_LINUX_LAUNCHER=ON): every ELF
# must need glibc 2.35 at most, no shared libstdc++, and load nothing from a build folder. They are stripped here.
# No disc data, no AI models, no PCSX2 GS (the hidden Renderer=pcsx2 option is not offered on Linux).
#
# Usage (tree root): bash tools/package_release_linux.sh --version 0.7.0-karma.2 --source <source code URL> [--build <build dir>]
#        [--build-jp <build dir of -DTOA_REGION=JP>] [--out dist] [--test]
# --test: skip the CHANGELOG "## <version>" check and allow no --source (a test package, never a release).
set -euo pipefail
cd "$(dirname "$0")/.."
version= build=build-linux-release buildjp=build-linux-release-jp out=dist test=0 source=
while [[ $# -gt 0 ]]; do
    case $1 in
        --version) version=$2; shift 2;; --source) source=$2; shift 2;;
        --build-jp) buildjp=$2; shift 2;; --build) build=$2; shift 2;; --out) out=$2; shift 2;; --test) test=1; shift;;
        *) echo "unknown argument: $1" >&2; exit 2;;
    esac
done
die() { echo "error: $*" >&2; exit 1; }
[[ $(uname -s) == Linux ]] || die "Linux only"
[[ $source =~ ^https://[A-Za-z0-9./_-]+$ || ( $test == 1 && -z $source ) ]] || die "--source https://... (the source code page)"
[[ $version =~ ^[0-9]{1,4}\.[0-9]{1,4}\.[0-9]{1,4}(-karma\.[0-9]{1,4})?$ ]] || die "--version x.y.z-karma.n"
base=${version%%-*}
if [[ $test == 0 ]]; then
    grep -qE "^## ${version//./\\.}([^0-9.]|$)" CHANGELOG.md || die "CHANGELOG.md has no '## $version' section"
fi
bin=$build/bin
for f in toa toa_launcher libSDL3.so.0; do [[ -e $bin/$f ]] || die "no $bin/$f"; done
jp=(); [[ -e $buildjp/bin/toa_jp ]] && jp=(toa_jp)
built=$(sed -n 's/^CMAKE_PROJECT_VERSION:STATIC=//p' "$build/CMakeCache.txt")
[[ $built == "$base" || $test == 1 ]] || die "$build was configured as version ${built:-?}, not $base"
if [[ ${#jp[@]} -gt 0 ]]; then
builtjp=$(sed -n 's/^CMAKE_PROJECT_VERSION:STATIC=//p' "$buildjp/CMakeCache.txt")
[[ $builtjp == "$base" || $test == 1 ]] || die "$buildjp was configured as version ${builtjp:-?}, not $base"
fi
llvm=$(sed -n 's/^TOA_LLVM_ROOT:PATH=//p' "$build/CMakeCache.txt")
strip=${llvm:+$llvm/bin/}llvm-strip
command -v "$strip" >/dev/null || strip=strip

name=TalesOfTheAbyssKarmaEdition-$version-linux-steamdeck
stage=$out/$name
rm -rf "$stage" "$out/$name.tar.gz"
mkdir -p "$stage/licenses"
install -m 755 "$bin/toa" ${jp:+"$buildjp/bin/toa_jp"} "$bin/toa_launcher" tools/release/steam-deck.sh "$stage/"
install -m 644 "$bin/libSDL3.so.0" "$stage/libSDL3.so.0" # -L: the soname file, not the symlink chain
cp -r launcher/ui "$stage/launcher-ui" # the page from this tree, as the Windows package takes it
"$strip" --strip-all "$stage/toa" ${jp:+"$stage/toa_jp"} "$stage/toa_launcher"
"$strip" --strip-unneeded "$stage/libSDL3.so.0"
# the window and desktop icon: the 256 px PNG frame of resources/toa.ico
python3 tools/icon_png.py resources/toa.ico "$stage/toa.png"
# licenses: the repo's, without the Windows-only WebView2 SDK and the AI model (not shipped on Linux)
for l in licenses/*; do
    case $(basename "$l") in WebView2-*|Real-ESRGAN-*) continue;; esac
    cp -r "$l" "$stage/licenses/"
done
cp LICENSE "$stage/LICENSE"
cp recomplauncher.json "$stage/recomplauncher.json"
cp CHANGELOG.md docs/PLAYING.md docs/INSTALL.md docs/CREDITS.md "$stage/"
cp CHANGELOG.md "$stage/launcher-ui/CHANGELOG.md"
sed -e "s/{VERSION}/$version/g" -e "s|{SOURCE}|$source|g" tools/release/README-fork-linux.txt > "$stage/README.txt"
# text files in a Windows checkout have CR LF ends: a script with them does not start
find "$stage" -maxdepth 1 \( -name "*.sh" -o -name "*.md" -o -name "*.txt" -o -name LICENSE \) -exec sed -i 's/\r$//' {} +
chmod -R u=rwX,go=rX "$stage"

# checks: x86-64 ELF, glibc 2.35 at most, no shared libstdc++, only system libraries or the bundled SDL3, $ORIGIN only
allowed='^(libc|libm|libdl|libpthread|librt|ld-linux-x86-64|libX11|libOpenGL|libGLX|libGLU|libwebkit2gtk-4\.1|libjavascriptcoregtk-4\.1|libgtk-3|libgdk-3|libpangocairo-1\.0|libpango-1\.0|libcairo-gobject|libcairo|libgdk_pixbuf-2\.0|libatk-1\.0|libharfbuzz|libsoup-3\.0|libgio-2\.0|libgobject-2\.0|libglib-2\.0|libgmodule-2\.0|libSDL3)\.so'
for e in "$stage/toa" ${jp:+"$stage/toa_jp"} "$stage/toa_launcher" "$stage/libSDL3.so.0"; do
    b=$(basename "$e")
    file -b "$e" | grep -q 'ELF 64-bit LSB.*x86-64' || die "$b is not an x86-64 ELF"
    g=$(objdump -T "$e" | grep -o 'GLIBC_[0-9.]*' | sed 's/GLIBC_//' | sort -Vu | tail -1)
    python3 -c 'import sys; sys.exit(tuple(map(int, sys.argv[1].split("."))) > (2, 35))' "$g" || die "$b needs glibc $g (> 2.35)"
    ! objdump -T "$e" | grep -q GLIBCXX || die "$b needs the shared libstdc++"
    for n in $(readelf -d "$e" | sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p'); do
        [[ $n =~ $allowed ]] || die "$b needs $n (not a system library on the list)"
    done
    r=$(readelf -d "$e" | sed -n 's/.*R\(UN\)\?PATH.*\[\(.*\)\]/\2/p')
    [[ -z $r || $r == '$ORIGIN' ]] || die "$b has the library path '$r'"
    ! grep -aqF "$PWD" "$e" || die "$b holds the path of this source tree ($PWD): configure with -DTOA_EMBED_SOURCE_ROOT=OFF"
    leak=$(strings -n 5 "$e" | grep -m3 -E '/home/|/Users/|C:\\Users' || true)
    [[ -z $leak ]] || die "$b holds a build machine path: $leak"
    echo "glibc $g  $b"
done

epoch=${SOURCE_DATE_EPOCH:-$(git log -1 --format=%ct 2>/dev/null || date +%s)}
tar -C "$out" --sort=name --owner=0 --group=0 --numeric-owner --mtime="@$epoch" -cf - "$name" | gzip -n -9 > "$out/$name.tar.gz"
rm -rf "$stage"
tgz=$out/$name.tar.gz
echo "archive: $tgz"
echo "size: $(stat -c %s "$tgz") bytes"
echo "sha256: $(sha256sum "$tgz" | awk '{print $1}')"
echo "files:"; tar -tzf "$tgz" | grep -v '/$' | sed 's/^/  /'
