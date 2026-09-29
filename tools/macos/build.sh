#!/bin/sh
# Builds the engine, the CS client/server and ufoBot, makes the game tree self-contained,
# then packs Counter-Strike.app and Counter-Strike.dmg.
#
# usage: tools/macos/build.sh            (GAME=~/Games/xash3d, OUT=~/Games/ufoBot_release)
# needs: Xcode command line tools, cmake, Homebrew sdl2-compat (pulls sdl3) and freetype
set -eu

HERE=$(cd "$(dirname "$0")" && pwd)
SRC=$(cd "$HERE/../.." && pwd)
G=${GAME:-$HOME/Games/xash3d}
DEPS=$G/_deps
OUT=${OUT:-$HOME/Games/ufoBot_release}
BREW=$(brew --prefix)
J=$(sysctl -n hw.ncpu)
VERSION=$(date +%Y.%m.%d.%H%M)

say() { printf '\n== %s\n' "$1"; }

# copy + rename: a running game maps these files, overwriting one in place kills it with a code-signature fault
put() { cp "$1" "$2.tmp" && mv "$2.tmp" "$2"; }

# point a dylib's dependency on a Homebrew library at a bundled copy
relink() { # <binary> <brew lib name> <new reference>
   old=$(otool -L "$1" | awk -v n="$2" 'index($1, n) { print $1; exit }')
   [ -n "$old" ] && install_name_tool -change "$old" "$3" "$1" 2>/dev/null
   return 0
}

say "ufoBot"
cmake -S "$SRC" -B "$SRC/build" -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build "$SRC/build" -j"$J"
put "$SRC/build/libufobot.dylib" "$G/cstrike/dlls/ufobot_arm64.dylib"

say "engine (xash3d-fwgs)"
FW=$DEPS/sdl2-headers/SDL2.framework # waf wants a framework; headers + lib come from sdl2-compat
mkdir -p "$FW"
ln -sfn "$BREW/include/SDL2" "$FW/Headers"
ln -sfn "$BREW/lib/libSDL2-2.0.0.dylib" "$FW/SDL2"
(
   cd "$DEPS/xash3d-fwgs"
   [ -f build/c4che/_cache.py ] || ./waf configure -T release --sdl2="$FW"
   ./waf build
)
put "$DEPS/xash3d-fwgs/build/engine/libxash.dylib" "$G/libxash.dylib"

say "client and game library (cs16-client, ReGameDLL_CS)"
C=$DEPS/cs16-client
cmake -S "$C" -B "$C/build" -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64 \
   -DBUILD_CLIENT=ON -DBUILD_SERVER=OFF -DBUILD_MAINUI=OFF >/dev/null
cmake -S "$C" -B "$C/build_srv" -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64 \
   -DBUILD_CLIENT=OFF -DBUILD_SERVER=ON -DBUILD_MAINUI=OFF >/dev/null
cmake --build "$C/build" -j"$J"
cmake --build "$C/build_srv" -j"$J"
put "$C/build/cl_dll/client_arm64.dylib" "$G/cstrike/cl_dlls/client_arm64.dylib"
put "$C/build_srv/3rdparty/ReGameDLL_CS/regamedll/cs_arm64.dylib" "$G/cstrike/dlls/cs_arm64.dylib"

say "bundling Homebrew libraries"
# SDL: the stock SDL2 2.32 crashes on macOS 27, so SDL2.framework carries sdl2-compat + SDL3
# (sdl2-compat looks for @loader_path/libSDL3.dylib first)
S=$G/SDL2.framework/Versions/A
put "$BREW/opt/sdl2-compat/lib/libSDL2-2.0.0.dylib" "$S/SDL2"
put "$BREW/opt/sdl3/lib/libSDL3.0.dylib" "$S/libSDL3.dylib"
chmod u+w "$S/SDL2" "$S/libSDL3.dylib"
install_name_tool -id @rpath/SDL2.framework/Versions/A/SDL2 "$S/SDL2"
install_name_tool -id @loader_path/libSDL3.dylib "$S/libSDL3.dylib"
relink "$G/libxash.dylib" libSDL2-2.0.0.dylib @rpath/SDL2.framework/Versions/A/SDL2
otool -l "$G/libxash.dylib" | grep -q '@loader_path' || install_name_tool -add_rpath @loader_path "$G/libxash.dylib"

# the CS menu uses freetype, which uses libpng
L=$G/cstrike/cl_dlls
put "$BREW/opt/freetype/lib/libfreetype.6.dylib" "$L/libfreetype.6.dylib"
put "$BREW/opt/libpng/lib/libpng16.16.dylib" "$L/libpng16.16.dylib"
chmod u+w "$L/libfreetype.6.dylib" "$L/libpng16.16.dylib"
install_name_tool -id @loader_path/libfreetype.6.dylib "$L/libfreetype.6.dylib"
install_name_tool -id @loader_path/libpng16.16.dylib "$L/libpng16.16.dylib"
relink "$L/libfreetype.6.dylib" libpng16.16.dylib @loader_path/libpng16.16.dylib
relink "$L/menu_arm64.dylib" libfreetype.6.dylib @loader_path/libfreetype.6.dylib

for f in "$S/SDL2" "$S/libSDL3.dylib" "$G/libxash.dylib" "$L/libfreetype.6.dylib" "$L/libpng16.16.dylib" "$L/menu_arm64.dylib"; do
   codesign --force --sign - "$f" 2>/dev/null
done

# nothing in the shipped tree may point outside it
bad=$(find "$G" -path "$G/_*" -prune -o -type f \( -name '*.dylib' -o -name SDL2 -o -name xash3d \) -print \
   | while read -r f; do otool -L "$f" | tail -n +2 | grep -E '/opt/homebrew|/usr/local|/private/tmp' | sed "s#^#$f: #"; done)
[ -z "$bad" ] || { echo "non-portable references left:"; echo "$bad"; exit 1; }

say "Counter-Strike.app"
APP=$OUT/Counter-Strike.app
rm -rf "$APP"
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources"
rsync -a "$G/" "$APP/Contents/Resources/game/" \
   --exclude='/_*' --exclude='/CS16.command' --exclude='/cstrike_downloads' --exclude='.DS_Store' \
   --exclude='*.orig' --exclude='*.bak' --exclude='*.tmp' --exclude='engine.log' \
   --exclude='/valve/config.cfg' --exclude='console_history.txt' --exclude='history_servers.lst' \
   --exclude='voice_ban.dt' --exclude='.xash_id' --exclude='.fontcache' --exclude='/cstrike/save' \
   --exclude='/cstrike/logs' --exclude='/cstrike/addons/ufobot/data/logs'
# first-run settings come from the dev install (HUD scale, brightness, binds), minus the player's nick
sed -i '' -e '/^name /d' -e 's/"yb menu"/"ufo menu"/' "$APP/Contents/Resources/game/cstrike/config.cfg"
# fullscreen at whatever resolution the Mac has
printf 'fullscreen "1"\nr_refdll "gl"\nvid_maximized "0"\n' > "$APP/Contents/Resources/game/cstrike/video.cfg"
echo "$VERSION" > "$APP/Contents/Resources/game/.version"

clang -O2 -Wall -framework CoreFoundation -o "$APP/Contents/MacOS/Counter-Strike" "$HERE/launcher.c"
cp "$G/cstrike/game.icns" "$APP/Contents/Resources/AppIcon.icns"
sed "s/@VERSION@/$VERSION/g" "$HERE/Info.plist" > "$APP/Contents/Info.plist"
codesign --force --sign - "$APP"

say "Counter-Strike.dmg"
STAGE=$OUT/dmg-stage
rm -rf "$STAGE" "$OUT/Counter-Strike.dmg"
mkdir -p "$STAGE"
cp -c -R "$APP" "$STAGE/" 2>/dev/null || cp -R "$APP" "$STAGE/"
ln -s /Applications "$STAGE/Applications"
hdiutil create -volname "Counter-Strike" -srcfolder "$STAGE" -fs APFS -format ULMO -ov "$OUT/Counter-Strike.dmg" >/dev/null
rm -rf "$STAGE"

ls -lh "$OUT/Counter-Strike.dmg"
