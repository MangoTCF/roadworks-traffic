# Traversable Construction Zones — 0.2.3 experimental

Vehicles can cross eligible ground roads under construction at a default maximum of **20 km/h**. Pedestrians can cross eligible ground footpaths under construction at **normal mud-footpath speed (50%)**. Finished surfaces regain their native speeds. Lower native vehicle limits still apply.

## Requirements and installation

Requires Workers & Resources: Soviet Republic **1.2.0.9, 1.1.1.10 or 1.1.1.9 (SOVIET64.exe or SOVIET.exe), 64-bit Windows**, and **TesmioLoader with plugin API 4 in a version that supports your game build** (b0.3.6 supports 1.1.1.9; check the loader page for 1.1.1.10 support):
https://steamcommunity.com/sharedfiles/filedetails/?id=3773169177

1. Install TesmioLoader following its Workshop instructions.
2. Close the game. Copy `plugins/RoadworksTraffic.dll` and `plugins/RoadworksTraffic.ini` from this download to `SovietRepublic/tesmioloader/build/plugins`.
3. Run `tesmioloader/build/tesmiolauncher.exe` with Steam running, enable RoadworksTraffic, and launch from there.
4. Load your save. Walking connections are refreshed on load by default.

Workshop subscription alone does not activate this plugin. Repeat the DLL copy after updates; preserve your installed INI if you customized it. Disable the launcher checkbox or set `enabled=0` to turn it off. No save conversion is required.

## Settings

Edit the installed INI while the game is closed, then restart:

```ini
[RoadworksTraffic]
enabled=1
speed_kmh=20
pedestrians=1
rebuild_walking_on_load=1
```

`speed_kmh` accepts integers from 1 to 60. `pedestrians=0` retains only the road feature. `rebuild_walking_on_load=0` skips regeneration, but previously saved walking connections may remain stale. Native regeneration also refreshes parking connections and can increase loading time in large cities.

## Scope and validation

Eligible segments have a committed, non-demolition construction job. Blueprints and unfinished bridges/tunnels remain closed. Ground roads and ground pedestrian paths are supported. Paused construction jobs remain eligible. Construction progress, materials, and workers stay under the game's control. Native tram and trolleybus requirements still apply.

Version 0.2.3 adds game version 1.2.0.9 (both SOVIET64.exe and SOVIET.exe). Earlier builds remain supported: 1.1.1.10 (both executables) and 1.1.1.9. The road feature was confirmed working in gameplay on 1.1.1.9 by its tester; on 1.1.1.10 SOVIET64.exe the plugin has loaded in a running game, and 1.2.0.9 and SOVIET.exe have passed native-code tests but have not yet been tested in a running game. The pedestrian extension is experimental and needs broader live validation of upgrades, cached routes, and people already in motion. For each supported build, **292 native-code checks plus 42 checks of the release DLL pass**, including walking costs identical to mud paths, completion restoring normal surface speeds, walking reach, and road regressions. These checks use that build's actual game instructions in separate test executables; they do not simulate a live city.

The plugin checks the game fingerprint and patch-site bytes before activation. Unknown signatures and unsupported builds are refused. Other mods changing the same functions may conflict. Check the TesmioLoader log for a refusal or `RoadworksTraffic: WRSR 1.1.1.10; installed 10 patches` (`WRSR 1.2.0.9`, `WRSR 1.2.0.9 SOVIET.exe`, `WRSR 1.1.1.10 SOVIET.exe` or `WRSR 1.1.1.9` on those builds) with default settings.

## Source

Complete corresponding source and build instructions are included under `source`. See `source/BUILDING.md`, `IMPLEMENTATION.md`, `THIRD-PARTY-NOTICES.txt`, and `LICENSE`.

GPL-3.0-only. Independent fan-made plugin. The installed plugin files are named RoadworksTraffic.dll and RoadworksTraffic.ini.
