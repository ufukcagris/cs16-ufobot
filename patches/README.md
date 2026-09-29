# Patches for the bundled GPL binaries

| binary | upstream | base commit | patch |
|---|---|---|---|
| libxash.dylib | https://github.com/FWGS/xash3d-fwgs | b606848 | xash3d-fwgs_cp1254.patch (Turkish cp1254 text) |
| cstrike/cl_dlls/client_arm64.dylib | https://github.com/Velaron/cs16-client | e30e27c | cs16-client_cp1254.patch (Turkish cp1254 text) |
| cstrike/dlls/cs_arm64.dylib | https://github.com/Velaron/ReGameDLL_CS | 7be9d59 | regamedll.patch (hostage AI crash fix and following, spectator health after the death cam) |

Apply with `git apply <patch>` on the base commit and build as upstream documents.
