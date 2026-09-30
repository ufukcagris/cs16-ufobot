#!/bin/sh
# Builds the two Android APKs (arm64): the Xash3D engine and the CS client that carries
# client, ReGameDLL and ufoBot. Optional: installs them on a connected phone and pushes the game data.
#
# usage: tools/android/build.sh [--install] [--push-data]
# needs: Android command line tools with ndk;29.0.14206865 and cmake;3.22.1, Android Studio's JDK
set -eu

G=${GAME:-$HOME/Games/xash3d}
DEPS=$G/_deps
OUT=${OUT:-$HOME/Games/ufoBot_release}/android
export ANDROID_HOME=${ANDROID_HOME:-/opt/homebrew/share/android-commandlinetools}
export JAVA_HOME=${JAVA_HOME:-"/Applications/Android Studio.app/Contents/jbr/Contents/Home"}
mkdir -p "$OUT"

for d in "$DEPS/xash3d-fwgs/android" "$DEPS/cs16-client/android"; do
   echo "sdk.dir=$ANDROID_HOME" > "$d/local.properties"
done

(cd "$DEPS/xash3d-fwgs/android" && ./gradlew assembleRelease --no-daemon -q)
(cd "$DEPS/cs16-client/android" && ./gradlew assembleGitRelease --no-daemon -q)

cp "$DEPS/xash3d-fwgs/android/app/build/outputs/apk/release/app-release.apk" "$OUT/1-Xash3D-motor.apk"
cp "$DEPS/cs16-client/android/app/build/outputs/apk/git/release/app-git-release.apk" "$OUT/2-Counter-Strike-ufoBot.apk"
ls -lh "$OUT"/*.apk

for arg in "$@"; do
   case $arg in
   --install)
      adb install -r "$OUT/1-Xash3D-motor.apk"
      adb install -r "$OUT/2-Counter-Strike-ufoBot.apk"
      adb shell appops set su.xash.engine MANAGE_EXTERNAL_STORAGE allow # game data lives in /sdcard/xash
      ;;
   --push-data)
      D=$OUT/data/xash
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
      # Android shared storage has no symlinks
      find "$D" -type l | while read -r l; do t=$(readlink -f "$l"); rm "$l"; cp "$t" "$l"; done
      adb push "$D" /sdcard/
      ;;
   esac
done
