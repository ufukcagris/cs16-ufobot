# Patches for the bundled GPL binaries

| binary | upstream | base commit | patch |
|---|---|---|---|
| libxash.dylib, Android engine APK | https://github.com/FWGS/xash3d-fwgs | b606848 | xash3d-fwgs.patch (Turkish cp1254 text, Android build fixes, single-APK launcher) |
| client_arm64.dylib, Android CS APK | https://github.com/Velaron/cs16-client | e30e27c | cs16-client.patch (Turkish cp1254 text, ufoBot in the Android APK) |
| cstrike/dlls/cs_arm64.dylib | https://github.com/Velaron/ReGameDLL_CS | 7be9d59 | regamedll.patch (hostage AI crash fix and following, spectator health after the death cam) |

Apply with `git apply <patch>` on the base commit and build as upstream documents.
