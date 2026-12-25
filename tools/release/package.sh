#!/bin/sh
# package.sh VERSION ARTIFACTS DIST: the release's downloads, from the build workflow's artifacts
#   ProjectS11-VERSION-windows-x64.zip, ProjectS11-VERSION-linux-x64.tar.gz (the Steam Deck too),
#   ProjectS11-VERSION-android.apk
set -eu
V=$1
A=$2
mkdir -p "$3"
D=$(cd "$3" && pwd)
HERE=$(cd "$(dirname "$0")" && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT

# what both desktop downloads have besides the program, README, changelog and licenses
extras() {  # extras FOLDER PROGRAM
    mkdir -p "$1/gamefiles"
    sed -e "s|@VERSION@|$V|" -e "s|@PROGRAM@|$2|" "$HERE/START-HERE.txt" > "$1/START-HERE.txt"
    cp "$HERE/gamefiles-README.txt" "$1/gamefiles/README.txt"
}

w=ProjectS11-$V-windows-x64
mkdir "$T/$w"
cp -R "$A/ps11-windows/." "$T/$w/"
extras "$T/$w" ProjectS11.exe
(cd "$T" && zip -qr "$D/$w.zip" "$w")

l=ProjectS11-$V-linux-x64
mkdir "$T/$l"
tar -C "$T/$l" -xzf "$A/ps11-linux/ProjectS11-linux.tar.gz"
extras "$T/$l" "./ProjectS11 (on the Steam Deck: add it to Steam as a non-Steam game)"
cp "$HERE/../../res/ps11.png" "$T/$l/ProjectS11.png"     # for a shortcut or Steam
chmod +x "$T/$l/ProjectS11"
tar -C "$T" --owner=0 --group=0 -czf "$D/$l.tar.gz" "$l"

cp "$A/ps11-android/app-release.apk" "$D/ProjectS11-$V-android.apk"
ls -l "$D"
