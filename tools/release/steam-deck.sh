#!/usr/bin/env bash
# Sets Tales of the Abyss Karma Edition up on a Steam Deck (or any Linux without WebKitGTK): run it once, in Desktop Mode.
#   1. asks for your disc image (.iso, USA release), when none is in this folder and none was chosen before
#   2. adds the game to the application menu
#   3. adds it to Steam, where SteamOS's own helper is there, so that it starts from Game Mode
# It changes nothing outside this folder but the menu entry (and Steam's list). Nothing needs a password.
set -u
cd "$(dirname "$(readlink -f "$0")")" || exit 1
here=$PWD title="Tales of the Abyss Karma Edition"
say() {
    echo "$1"
    if command -v kdialog >/dev/null; then kdialog --title "$title" --msgbox "$1" 2>/dev/null
    elif command -v zenity >/dev/null; then zenity --info --no-markup --title "$title" --text "$1" 2>/dev/null; fi
}
if [[ $(uname -m) != x86_64 ]]; then say "This version needs a 64-bit Intel or AMD processor."; exit 1; fi
if [[ ! -w $here ]]; then say "This folder cannot be written to. Move it to your home folder and run this again."; exit 1; fi
chmod +x toa toa_launcher 2>/dev/null

# 1. The disc image: remembered in toa.ini, or an .iso in this folder, or the player's choice.
iso=$(sed -n 's/^Iso=//p' toa.ini 2>/dev/null | tr -d '\r' | tail -1)
[[ -n $iso && -f $iso ]] || iso=
shopt -s nullglob nocaseglob
images=(*.iso)
shopt -u nullglob nocaseglob
if [[ -z $iso && ${#images[@]} -eq 1 ]]; then iso=$here/${images[0]}; fi
if [[ -z $iso ]]; then
    if command -v kdialog >/dev/null; then iso=$(kdialog --title "Choose your disc image (USA, SLUS-21386)" --getopenfilename "$HOME" "*.iso *.ISO" 2>/dev/null)
    elif command -v zenity >/dev/null; then iso=$(zenity --file-selection --title "Choose your disc image (USA, SLUS-21386)" --file-filter "*.iso *.ISO" 2>/dev/null)
    else read -r -p "Path of your disc image (.iso, USA, SLUS-21386): " iso; fi
fi
if [[ -z $iso || ! -f $iso ]]; then say "No disc image was chosen. Run this again, or put your .iso into this folder: $here"; exit 1; fi
iso=$(readlink -f "$iso")
if ! grep -qxF "Iso=$iso" toa.ini 2>/dev/null; then
    touch toa.ini
    if grep -q '^Iso=' toa.ini; then new=$(ISO=$iso awk '/^Iso=/ { print "Iso=" ENVIRON["ISO"]; next } { print }' toa.ini)
    elif grep -q '^\[Game\]' toa.ini; then new=$(ISO=$iso awk '{ print } /^\[Game\]/ && !done { print "Iso=" ENVIRON["ISO"]; done = 1 }' toa.ini)
    else new=$(cat toa.ini; printf '[Game]\nIso=%s\n' "$iso"); fi
    printf '%s\n' "$new" > toa.ini
fi

# 2. The menu entry. It starts the game itself: the launcher needs WebKitGTK, which SteamOS does not have.
menu=${XDG_DATA_HOME:-$HOME/.local/share}/applications
entry=$menu/tales-of-the-abyss-karma-edition.desktop
quoted=$(printf '%s' "$here/toa" | sed -e 's/[\\"`$]/\\\\&/g' -e 's/%/%%/g')
mkdir -p "$menu"
cat > "$entry" <<END
[Desktop Entry]
Type=Application
Version=1.0
Name=$title
Exec="$quoted"
Path=$here
Icon=$here/toa.png
Terminal=false
Categories=Game;
END
chmod +x "$entry"

# 3. Steam.
if command -v steamos-add-to-steam >/dev/null && steamos-add-to-steam "$entry" >/dev/null 2>&1; then
    say "Ready. The game is in your Steam library: go back to Game Mode and start \"$title\"."
else
    say "Ready. The game is in the application menu, under Games. To have it in Steam: Games > Add a Non-Steam Game to My Library > $title."
fi
