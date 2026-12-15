#!/bin/sh
# The recompile half of build.bat on Linux: generated/ from the executables in disc/ (tools/remote_build.py
# --remote-generate runs it on the build host). Expects ps2_recomp and vu1_recomp built natively in $TOOLS
# (default ../build-linux/bin: cmake -S . -B ../build-linux -G Ninja && cmake --build ../build-linux --target
# ps2_recomp vu1_recomp). Logs go to build/recomp*.log as with build.bat.
# --region jp: the Japanese release (SLPS-25586, toa_jp) from disc-jp/ into generated-jp/ (build-jp/, recomp/jp/).
set -e
cd "$(dirname "$0")/.."
TOOLS=${TOOLS:-../build-linux/bin}
PYTHON=${PYTHON:-python3}
REGION=usa
if [ "${1:-}" = "--region" ]; then REGION=${2:-}; fi
case "$REGION" in
usa) DISC=disc B=build GEN=generated CFG=recomp ELF=SLUS_213.86 SUF=_US MAP= ;;
jp) DISC=disc-jp B=build-jp GEN=generated-jp CFG=recomp/jp ELF=SLPS_255.86 SUF= MAP="--region-map src/region/region_jp.h" ;;
*) echo "error: --region must be usa or jp" >&2; exit 2 ;;
esac
mkdir -p "$B"

# The input: the files tools/disc.py extract wrote from the player's disc (SLUS-21386, or SLPS-25586 with --region
# jp), checked first.
"$PYTHON" tools/disc.py verify "$DISC" || exit 1
[ -f "$DISC/$ELF" ] || { echo "error: $DISC/ holds another release's files (no $ELF)" >&2; exit 1; }

"$PYTHON" tools/prep_elf.py "$DISC/$ELF" "$B/$ELF.elf"
for o in BTL SKIT FIELD SFD; do
    "$PYTHON" tools/ovl2elf.py "$DISC/OV_PDVD_${o}${SUF}.OVL" "$B/OV_PDVD_${o}${SUF}.elf"
done

# Function maps: the functions only reached through pointers (each module also searches the others' data).
OVLS="$B/OV_PDVD_BTL${SUF}.elf $B/OV_PDVD_SKIT${SUF}.elf $B/OV_PDVD_FIELD${SUF}.elf $B/OV_PDVD_SFD${SUF}.elf"
"$PYTHON" tools/funcmap.py "$B/$ELF.elf" "$B/toa_functions.csv" $OVLS
for o in btl skit field sfd; do
    O=$(echo "$o" | tr a-z A-Z)
    "$PYTHON" tools/funcmap.py "$B/OV_PDVD_${O}${SUF}.elf" "$B/ovl_${o}_functions.csv" "$B/$ELF.elf"
done

# The recompiler writes into build/recomp-out/; only the files that changed reach generated/.
rm -rf "$B/recomp-out"
echo "Recompiling (logs: $B/recomp*.log)..."
"$TOOLS/ps2_recomp" "$CFG/toa.toml" > "$B/recomp.log" 2>&1
for o in btl skit field sfd; do
    "$TOOLS/ps2_recomp" "$CFG/ovl_$o.toml" > "$B/recomp_$o.log" 2>&1
done
# ee_native.cpp's routines made from recompiled functions (generated/ee_native).
# They are made from the exact form of their functions (ram_fast = "off"), also when recomp/toa.toml has "fast":
# tools/recomp_variant.py writes that toml copy, recompiled into build/recomp-exact only for this.
"$PYTHON" -I tools/recomp_variant.py "$CFG/toa.toml" "$B/toa_exact.toml" "$B/recomp-exact"
rm -rf "$B/recomp-exact"
"$TOOLS/ps2_recomp" "$B/toa_exact.toml" > "$B/recomp_exact.log" 2>&1
"$PYTHON" tools/gen_local.py $MAP "$B/recomp-exact" "$B/recomp-out/ee_native/ee_native_gen.inc" > "$B/gen_local.log"
rm -rf "$B/recomp-exact"
if [ "$REGION" = usa ]; then
    # src/undub_talk.cpp's copy of the talk command for undubbed images (generated/undub_talk_variant.inc).
    "$PYTHON" -I tools/gen_undub_talk.py "$B/recomp-out" "$B/recomp-out/undub_talk_variant.inc" > "$B/gen_undub_talk.log"
fi
# The VU1 microprograms as C++: every program the executables upload (tools/vu1_scan.py), with the images recorded
# with PS2X_VU1_CAPTURE=build/vu1-capture (docs/BUILDING.md) when that folder exists.
"$PYTHON" -I tools/vu1_scan.py "$DISC" "$B/vu1-images" build/vu1-capture > "$B/vu1_scan.log"
"$TOOLS/vu1_recomp" "$B/vu1-images" "$B/recomp-out/vu1" > "$B/vu1_recomp.log" 2>&1
# IOP sound modules compiled ahead of time (docs/findings/014, runtime/ps2xIOP/src/emulator/native/iop_aot.h).
"$PYTHON" tools/iop_recomp.py --disc "$DISC" --out "$B/recomp-out/iop" libsd modhsyn modmidi modsein cei pfm sdm \
    > "$B/iop_recomp.log"
"$PYTHON" tools/sync_tree.py "$B/recomp-out" "$GEN"
if [ "$REGION" = jp ]; then
    # The HLE list of the Japanese executable (src/sdk_functions_jp.inc is this file, checked in): stop on a change.
    "$PYTHON" tools/find_sdk.py "$DISC/$ELF" "$GEN" "$B/sdk_functions_jp.inc" > "$B/find_sdk.log"
    cmp -s "$B/sdk_functions_jp.inc" src/sdk_functions_jp.inc ||
        { echo "error: $B/sdk_functions_jp.inc differs from src/sdk_functions_jp.inc" >&2; exit 1; }
fi
