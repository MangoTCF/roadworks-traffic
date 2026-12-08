# Traversable Construction Zones — Roadworks Traffic 0.3.1

[Читать по-русски](README.ru.md)

Vehicles can cross eligible ground roads under construction at a default maximum of **20 km/h**. Individual road types can use their own limits. Pedestrians can cross eligible ground footpaths under construction at **normal mud-footpath speed (50%)**. Finished surfaces regain their native speeds. Lower native vehicle limits still apply.

## Requirements and installation

Subscribe to [Roadworks Traffic - Per-Road Speeds](https://steamcommunity.com/sharedfiles/filedetails/?id=3848820629) and TesmioLoader, then enable RoadworksTraffic in TesmioLauncher. Works alongside [Republic UI](https://steamcommunity.com/sharedfiles/filedetails/?id=3851990205) and the stock interface. This build is a fork of the [original Roadworks Traffic item](https://steamcommunity.com/sharedfiles/filedetails/?id=3815518570).

Requires Workers & Resources: Soviet Republic **1.2.0.9, 1.1.1.10 or 1.1.1.9 (SOVIET64.exe or SOVIET.exe), 64-bit Windows**, and **TesmioLoader with plugin API 4 in a version that supports your game build** (b0.3.6 supports 1.1.1.9; check the loader page for 1.1.1.10 support):
https://steamcommunity.com/sharedfiles/filedetails/?id=3773169177

1. Install TesmioLoader following its Workshop instructions.
2. Close the game. Copy `RoadworksTraffic.dll` and `RoadworksTraffic.ini` into `SovietRepublic/tesmioloader/plugins/` for TesmioLoader 0.4.6. Use the plugin directory next to your installed loader on older releases.
3. Run TesmioLauncher with Steam running, enable RoadworksTraffic, and launch from there.
4. Load your save. Walking connections are refreshed on load by default.

TesmioLoader 0.4.6 selects the local DLL ahead of a subscribed copy with the same name. To use the Workshop version again, move the local DLL and default INI out of the plugin directory. Use one copy of Roadworks Traffic per launch. On 0.4.6, keep personal settings in `tesmioloader/user_config/RoadworksTraffic.ini`. Disable the launcher checkbox or set `enabled=0` to turn it off. Existing saves work with either version.

## Settings

Edit the installed INI while the game is closed, then restart:

```ini
[RoadworksTraffic]
enabled=1
speed_kmh=20
speed_gravel_kmh=15
speed_asphalt_kmh=30
legacy_speed_mode=0
allow_legacy_game_builds=1
pedestrians=1
rebuild_walking_on_load=1
```

`speed_kmh` sets the fallback for any eligible ground road. It accepts integers from 1 to 60. Each road-type override accepts 1 to 60 km/h, with zero or an omitted setting inheriting the fallback. Both route costs and vehicle speeds use the cap for the section under construction. The [default INI](RoadworksTraffic.ini) lists mud, gravel, asphalt, panels, brick, sidewalk variants, trolleybus variants, tram variants and single-lane roads.

`legacy_speed_mode=1` applies the single `speed_kmh` cap from Roadworks Traffic 0.2.3. Existing INIs containing only `speed_kmh` already use one cap. `allow_legacy_game_builds=0` disables the verified executable fingerprints for 1.1.1.9 and 1.1.1.10. A compatible TesmioLoader release is still required for each older game executable.

`pedestrians=0` keeps the road feature only. `rebuild_walking_on_load=0` skips regeneration, which can leave previously saved walking connections stale. Native regeneration also refreshes parking connections and can increase loading time in large cities. When [Increase Walking Distance](https://steamcommunity.com/sharedfiles/filedetails/?id=3773771138) (`walking.dll`) is loaded with `regen_on_load=1`, Roadworks Traffic automatically defers the shared regeneration patch to it so both plugins activate cleanly.

## Scope and validation

Eligible segments have a committed, non-demolition construction job. Blueprints and unfinished bridges/tunnels remain closed. Ground roads and ground pedestrian paths are supported. Paused construction jobs remain eligible. Construction progress, materials, and workers stay under the game's control. Native tram and trolleybus requirements still apply.

Version 0.3.0 exercises both Steam 1.2.0.9 executables using the game's own route and vehicle speed functions in a test harness. The harness covers individual overrides, both fallback modes, normal speed after completion and the legacy build switch. In a loaded republic on 1.2.0.9, both native speed functions returned the configured 11 km/h for an active gravel work zone and 32 km/h for an active asphalt work zone. The 1.1.1.x patch tables come from the upstream 0.2.3 release. Its gameplay and native-code validation are recorded in [the original implementation notes](IMPLEMENTATION.md).

The plugin checks the game fingerprint and patch-site bytes before activation. Unknown signatures and unsupported builds are refused. Other mods changing the same functions may conflict. Check the TesmioLoader log for a refusal or `RoadworksTraffic: WRSR 1.1.1.10; installed 10 patches` (`WRSR 1.2.0.9`, `WRSR 1.2.0.9 SOVIET.exe`, `WRSR 1.1.1.10 SOVIET.exe` or `WRSR 1.1.1.9` on those builds) with default settings.

## Source

See [building and testing](BUILDING.md), [implementation notes](IMPLEMENTATION.md), [third-party notices](THIRD-PARTY-NOTICES.txt) and [license](LICENSE). The upstream source is included with the [original Workshop item](https://steamcommunity.com/sharedfiles/filedetails/?id=3815518570).

GPL-3.0-only. Independent fan-made plugin. The installed plugin files are named RoadworksTraffic.dll and RoadworksTraffic.ini.
