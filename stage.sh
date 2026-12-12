#!/bin/sh
# stage.sh DEPOT BUILD EMPTY_DESTINATION
set -eu
depot=$1
out=$2
dest=$3
check() {
    actual=$(sha256sum "$1" | cut -d ' ' -f1)
    test "$actual" = "$2" || { echo "Unsupported file: $1" >&2; exit 1; }
}
check "$depot/Awesome_Data/Managed/Assembly-CSharp.dll" 5cf071b3717923ab22111754867f8091f9977c7088bcca82963d34f033688d97
check "$out/openvr_api.dll" 6fed734924b4b38faa6417a6c711e3a78d1b162b1fd3042b7d9908ec8d41d2b5
test -f "$out/OculusPlugin.dll"
src=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d)
trap 'rm -f "$work/PatchLaser.exe" "$work/pad.dll" "$work/PatchInput.exe" "$work/camera.dll"; rmdir "$work"' EXIT
mcs -r:"${CECIL:-Mono.Cecil}" -out:"$work/PatchInput.exe" "$src/PatchInput.cs"
mkdir "$dest"
python3 "$src/bindings.py" "$dest"
cp -R "$depot/Awesome_Data" "$dest/"
cp "$depot/Awesome.exe" "$depot/steam_api.dll" "$out/openvr_api.dll" "$dest/"
cp "$out/OculusPlugin.dll" "$dest/Awesome_Data/Plugins/"
managed=Awesome_Data/Managed/Assembly-CSharp.dll
python3 "$(dirname "$0")/patch_camera.py" "$depot/$managed" "$work/camera.dll"
mono "$work/PatchInput.exe" "$work/camera.dll" "$work/pad.dll"
refs=$depot/Awesome_Data/Managed
laser=$dest/Awesome_Data/Managed/FrameLaser.dll
mcs -r:"${CECIL:-Mono.Cecil}" -out:"$work/PatchLaser.exe" "$src/PatchLaser.cs"
mcs -nostdlib -target:library -out:"$laser" -r:"$refs/mscorlib.dll" -r:"$refs/System.dll" \
    -r:"$refs/UnityEngine.dll" -r:"$refs/Assembly-CSharp.dll" \
    -r:"$refs/Assembly-CSharp-firstpass.dll" "$src/FrameLaser.cs"
mono "$work/PatchLaser.exe" "$work/pad.dll" "$laser" "$dest/$managed.new"
mv "$dest/$managed.new" "$dest/$managed"
effects=Awesome_Data/Managed/Assembly-UnityScript-firstpass.dll
python3 "$(dirname "$0")/patch_bloom.py" "$depot/$effects" "$dest/$effects.new"
mv "$dest/$effects.new" "$dest/$effects"
# A steam_appid.txt beside the player makes Steam track the store entry
# instead of the VR shortcut. Pass the store ID only to the game process.
printf '%s\n' 'Steam shortcut launch options' 'SteamAppId=15560 WINEDLLOVERRIDES=winepulse.drv=d %command% -vr -force-d3d11 -force-gfx-direct -screen-fullscreen 0 -screen-width 1280 -screen-height 720 -adapter 0 -logFile awesome-unity.log'
