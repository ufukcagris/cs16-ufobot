#!/bin/sh
# Builds one Android APK (arm64), Counter-Strike.apk: the Xash3D engine with the CS client, ReGameDLL,
# ufoBot and the game data inside. One launcher icon; the first start unpacks the data (no storage permission).
#
# usage: tools/android/build.sh [--install]
# needs: Android command line tools with ndk;29.0.14206865 and cmake;3.22.1, Android Studio's JDK
set -eu

G=${GAME:-$HOME/Games/xash3d}
DEPS=$G/_deps
OUT=${OUT:-$HOME/Games/ufoBot_release}/android
ENGINE=$DEPS/xash3d-fwgs/android
CS=$DEPS/cs16-client/android
REL=$ENGINE/app/src/release # release overlay: CS libs, assets and icon win over the engine's own
export ANDROID_HOME=${ANDROID_HOME:-/opt/homebrew/share/android-commandlinetools}
export JAVA_HOME=${JAVA_HOME:-"/Applications/Android Studio.app/Contents/jbr/Contents/Home"}
mkdir -p "$OUT"

for d in "$ENGINE" "$CS"; do
   echo "sdk.dir=$ANDROID_HOME" > "$d/local.properties"
done

# 1. CS client + ReGameDLL + ufoBot libs, and the client's extras, taken from its APK
(cd "$CS" && ./gradlew assembleGitRelease --no-daemon -q)
rm -rf "$REL" && mkdir -p "$REL/jniLibs/arm64-v8a" "$REL/assets" "$REL/res"
T=$(mktemp -d)
unzip -q "$CS/app/build/outputs/apk/git/release/app-git-release.apk" 'lib/arm64-v8a/*' 'assets/*' -x 'assets/dexopt/*' -d "$T"
cp "$T"/lib/arm64-v8a/*.so "$REL/jniLibs/arm64-v8a/"
cp -R "$T"/assets/. "$REL/assets/"
rm -rf "$T"

# 2. the CS icon
R=$CS/app/src/main/res
for d in "$R"/mipmap-*; do
   mkdir -p "$REL/res/${d##*/}"
   cp "$d"/ic_launcher.* "$d"/ic_launcher_round.* "$d"/ic_launcher_foreground.* "$REL/res/${d##*/}/"
   cp "$d"/ic_launcher_monochrome.* "$REL/res/${d##*/}/" 2>/dev/null || true
done
mkdir -p "$REL/res/values" && cp "$R/values/ic_launcher_background.xml" "$REL/res/values/"

# 3. game data (valve + cstrike from the desktop install), mobile tweaks, zipped into the APK
D=$DEPS/android_data/xash
mkdir -p "$D"
rsync -a --delete "$G/valve" "$G/cstrike" "$D/" \
   --exclude='*.dylib' --exclude='*.so' --exclude='*.dll' --exclude='.DS_Store' --exclude='*.orig' --exclude='*.bak' \
   --exclude='/valve/config.cfg' --exclude='console_history.txt' --exclude='history_servers.lst' --exclude='voice_ban.dt' \
   --exclude='.xash_id' --exclude='.fontcache' --exclude='/cstrike/save' --exclude='/cstrike/logs' \
   --exclude='/cstrike/addons/ufobot/data/logs' --exclude='/cstrike/video.cfg' --exclude='engine.log'
# no nick; touch controls on with the engine's default layout (the desktop config points at a missing profile)
sed -i '' -e '/^name /d' -e '/^touch_config_file /d' -e '/^touch_enable /d' "$D/cstrike/config.cfg"
echo 'touch_enable "1"' >> "$D/cstrike/config.cfg"
# mobile: newbie bots (touch look speed lives in the APK's touch.cfg, see cs16client-extras)
sed -i '' 's/^ufo_difficulty "[0-9]"/ufo_difficulty "0"/' "$D/cstrike/addons/ufobot/conf/ufobot.cfg"
# phone screens are darker than a monitor: lift dark corners so enemies stay visible
sed -i '' -e 's/^brightness .*/brightness "2.0"/' -e 's/^gamma .*/gamma "2.8"/' "$D/cstrike/config.cfg"
# zip follows symlinks (Android storage has none); .zip is stored uncompressed in the APK
(cd "$D" && rm -f "$REL/assets/xash.zip" && zip -rqX "$REL/assets/xash.zip" valve cstrike)

# 4. the APK
(cd "$ENGINE" && ./gradlew assembleRelease --no-daemon -q)
rm -f "$OUT"/*.apk
cp "$ENGINE/app/build/outputs/apk/release/app-release.apk" "$OUT/Counter-Strike.apk"
ls -lh "$OUT"/*.apk

for arg in "$@"; do
   case $arg in
   --install) adb install -r "$OUT/Counter-Strike.apk" ;;
   esac
done
