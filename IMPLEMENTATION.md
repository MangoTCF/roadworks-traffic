# Implementation evidence

## Configurable road types in 0.3.0

The 1.2.0.9 infrastructure tool loader at RVA `0x309b78` through `0x30a18a` pairs the stock road tool names with their placement level and sublevel. Roadworks Traffic reads those fields from the road segment at `+0x120` and `+0x124`.

| Ground road | Level and sublevel |
| --- | --- |
| Mud / gravel | `-1/0`, `0/0` |
| Asphalt / concrete panels / brick | `1/0`, `1/1`, `1/2` |
| Asphalt / brick with sidewalks | `2/0`, `2/1` |
| Asphalt / brick with trolley wires | `3/0`, `3/1` |
| Asphalt / concrete panels / brick with tram tracks | `4/0`, `4/1`, `4/2` |
| Single lane | `8/0` |

The brick tram placement tool also specifies `2/2`, so both pairs read the same override. Unlisted ground-road variants use the fallback. The existing route and vehicle speed wrappers share the same cap lookup. The routing eligibility patches and the pedestrian behavior are inherited from 0.2.3.

## Upstream 0.2.3 evidence

Supported executables (exact match on PE timestamp, SizeOfImage and machine; anything else is refused before any write):

| Game | PE timestamp | SizeOfImage | SOVIET64.exe SHA-256 |
| --- | --- | --- | --- |
| 1.1.1.9 | 0x6A3EB6AD | 0xA9D000 | 296644a9f207d609031fc2ae73fed2dcb34619a1d55a35d1c7b51965ce6841b8 |
| 1.1.1.10 (SOVIET64.exe) | 0x6A8D4087 | 0xA9D000 | 4df5fbecc75300e3b843ae4e6426761c84ae2e989321c011c6f560be79122125 |
| 1.1.1.10 (SOVIET.exe) | 0x6A8D4223 | 0xB10000 | bd37d705d2b5ae8e7bc289f343f68ba1405fd3e082de5ef0effb17e9d0c85c3d |
| 1.2.0.9 (SOVIET64.exe) | 0x6B05A574 | 0xAE9000 | see VALIDATION.txt |
| 1.2.0.9 (SOVIET.exe) | 0x6B05AA52 | 0xB44000 | see VALIDATION.txt |

The DLL selects one per-build site table by that fingerprint, then checks the exact bytes of every patch site, its routing branch and the regeneration guards. No address from one build is used on the other. Addresses below are executable-relative RVAs and use the ASLR base provided by TesmioLoader.

## Observed road layout (unchanged in 1.1.1.10)

- +0x120: infrastructure level (ground range -1..8; bridge 10; tunnel 20).
- +0x124: sublevel.
- +0x12c: infrastructure system; pedestrian path=4, road=0 (distinct from the scripting API's index enum).
- +0x138: construction building pointer.
- +0x140: blueprint byte.
- +0x141: finished byte.
- +0x178: visible byte.
- construction building +0x879: active construction byte.
- construction building +0x608/+0x609: funding flags.
- construction building +0xea8: demolition discriminator used by route evaluators.

Blueprint/finished/active/funding mappings were cross-checked against the Road structure declaration in media_soviet/scripts/SOVIETInstructions.txt and the native script adapter (1.1.1.9 RVAs 0x5C6768 through 0x5C6905). We do not change these fields. Requiring an existing construction object, excluding blueprints and demolition, distinguishes roadworks from an uncommitted path. Paused jobs remain eligible.

For 1.1.1.10 these offsets were re-confirmed indirectly: every instruction of the route evaluators, speed functions, walking builder and resolver (including every `[reg+offset]` operand) is identical to 1.1.1.9.

## Patches

| Patch | 1.1.1.9 RVA | 1.1.1.10 RVA | Change |
| --- | --- | --- | --- |
| route construction tracking | 0x57969B | 0x57962B | Replace finished comparison (RBX) |
| road route access | 0x5796B0 | 0x579640 | Replace finished comparison (RBX) in primary evaluator |
| alternate route access | 0x57A1D7 | 0x57A167 | Replace finished comparison (RBX) in alternate evaluator |
| special route access | 0x57AAA1 | 0x57AA31 | Replace finished comparison (RDI) in special evaluator |
| route speed | 0x3BD3F0 | 0x3BD330 | Wrap route-speed function; min(native speed, work-zone cap) |
| vehicle speed | 0x3BD5F0 | 0x3BD530 | Wrap vehicle-speed function; min(native speed, work-zone cap) |

Following conditional branches (checked): `74 06`, `74 9e`, `75 56`, `74 d9` in both builds.

Each seven-byte comparison becomes a five-byte relative CALL plus two NOPs. A nearby generated predicate preserves all registers and the stack and supplies only the ZF consumed by the original conditional branch. Finished paths keep the original outcome; only eligible unfinished ground roads and pedestrian paths gain access. Other filtering (one-way direction, vehicle class, signs, etc.) stays in the native evaluator.

The speed trampolines copy 14 and 17 bytes respectively (identical prologues in both builds). All copied instructions are complete and position-independent. TesmioLoader's inline-hook helper is not used because this plugin prepares and validates its complete patch set before installation and rolls writes back if installation fails. All pointers/trampolines live for the process lifetime.

The vehicle tick (1.1.1.9 0x699420, 1.1.1.10 0x6995C0) calls the vehicle-speed function at 0x6A27A5/0x6A27E7 (1.1.1.10: 0x6A2945/0x6A2987). The main route search calls the primary evaluator at 0x579610 (1.1.1.10: 0x5795A0); native evaluation is exercised by tests with synthetic road/node objects and the actual executable instructions.

## Pedestrian extension (0.2.0)

System 4 is a pedestrian path. Supported ground levels are -1 through 2; eligibility also requires an unfinished, non-blueprint path with a non-demolition construction object. No infrastructure state fields are written.

The native infrastructure resolver (1.1.1.9 0x3BCF50, 1.1.1.10 0x3BCE90) returns a walking coefficient of approximately 0.5 for level -1, sublevel 0, system 4, units 0. Ground levels 0, 1, and 2 return approximately 0.875, 0.958333, and 1.0. We substitute the native mud parameters for eligible construction paths.

| Patch | 1.1.1.9 RVA | 1.1.1.10 RVA | Change |
| --- | --- | --- | --- |
| walking connection timing | 0x12BDDA (`e8 71 11 29 00`) | 0x12BDDA (`e8 b1 10 29 00`) | Replace resolver call in walking connection builder; path in RSI |
| walking route cost | 0x579A51 (`e8 fa 34 e4 ff`) | 0x5799E1 (`e8 aa 34 e4 ff`) | Replace resolver call in route evaluator; path in RBX |
| walking cache regeneration | 0x438406 | 0x438396 | Raise native save-version regeneration threshold from 110 to 127 |
| regeneration guard | 0x438413 | 0x4383A3 | Clear AL at native regeneration guard, enabling regeneration on load |

In 1.1.1.10 the walking builder (0x12B4E0) did not move, so the timing call keeps its RVA; only its rel32 changed because the resolver moved by -0xC0. Both calls were decoded and resolve to 0x3BCE90. The resolver's calling convention is unchanged: level in EDX, sublevel in R8D, system in R9D, two byte arguments on the stack (`[rsp+28h]`, `[rsp+30h]`), result in XMM0; all 329 instructions and every constant it loads are identical.

The connection builder caches cumulative walking-point timing using distance divided by the coefficient. Both call replacements use nearby gateways which preserve registers except the resolver's level/sublevel arguments for eligible construction. Each gateway tail-jumps to the original six-argument resolver with the original stack layout. R10/R11 preservation is necessary because the native walking builder relies on them across the resolver call.

The regeneration branch compares the loaded save version (data global 0x9E9C3C in both builds) with 0x6E and tests a byte flag (0x9E9C50 in both builds). 1.1.1.10 contains the same set of save-version comparisons as 1.1.1.9 (highest 0x7B), so the raised threshold 127 still covers every save version the game knows. Native walking/parking regeneration on load refreshes saved connections. It does not alter walking-distance limits. The setting can disable it independently. Identical regeneration bytes from another plugin are accepted; unknown changes are refused. Both regeneration branches are signature checked before installation.

## How 1.1.1.10 was retargeted (0.2.1)

The old sites were not assumed to have shifted. The analysis scripts are binary-derived local artifacts and are not distributed:

1. Both executables were mapped and their .pdata function fragments aligned (14168 vs 14165 fragments). Only 12 alignment blocks differ between the builds, none of them in or adjacent to a hooked function.
2. For each hooked function (all chained fragments) the instruction streams were compared with only rip/branch displacements masked: route evaluator (11 fragments), alternate (7), special (7), route speed (1), vehicle speed (3), walking builder (9), and the load routine holding the regeneration branch (7501 instructions). All identical, including every field offset.
3. Every call/jump target was resolved and checked to map to the corresponding new function; leaf callees without unwind data (the resolver and four helpers) were compared separately. Every .rdata constant they load was compared by value and every import slot by name (for example `sqrtf`).
4. Callers were compared: route speed 3/3, vehicle speed 2/2, resolver 186/186, primary evaluator 9/9, walking builder 6/6, all one-to-one under the mapping.
5. The bytes at every old site in the new image were confirmed to no longer match, and the new site bytes and following branches were confirmed directly.

The generated report is kept with the local analysis. Disassembly was done with Capstone over the mapped images; no decompiler output was needed.

## SOVIET.exe, a second 64-bit executable in Steam build 24922914 (0.2.2)

The 11 Nov 2026 update ships two 64-bit executables. `SOVIET64.exe` (above) is built with Visual Studio 2015+ (linker 14, VCRUNTIME140) and is what TesmioLoader b0.3.7 launches. `SOVIET.exe` (PE 0x6A8D4223, SizeOfImage 0xB10000) is built with Visual Studio 2012 (linker 11, MSVCR110) and links `C3DDLL.dll`; other loaders start it. Its machine code is generated differently, so byte comparison does not apply.

Each hooked function was found by matching what it does: the set of structure offsets it reads, the values of the constants it loads, its immediates, and its call structure. The best candidate scored 0.70 to 0.94, every runner-up 0.53 or lower. The building dispatcher (0x139A70 in SOVIET64.exe) maps to 0xBC480, independently matching an outside report. Each match was then read instruction by instruction against SOVIET64.exe:

| Patch | SOVIET64.exe 1.1.1.10 | SOVIET.exe | Notes |
| --- | --- | --- | --- |
| route construction tracking | 0x57962B | 0x2DA7FE | same compare (RBX), branch `74 06`, same preceding demolition/flag tests |
| road route access | 0x579640 | 0x2DA813 | same compare (RBX), branch `74 9e` |
| alternate route access | 0x57A167 | 0x2DB3C4 | same compare (RBX), branch `75 46` (same meaning, shorter skip) |
| special route access | 0x57AA31 | 0x2DBBD1 | road in **RSI** (was RDI); branch `74 d9` |
| route speed | 0x3BD330 | 0x564CA0 | same arguments, fields, resolver call, slope and sign caps; 16-byte entry copied |
| vehicle speed | 0x3BD530 | 0x564E90 | same; calls route speed internally as before; 15-byte entry copied |
| infrastructure resolver | 0x3BCE90 | 0x564800 | not patched; bit-identical results on 161,280 calls |
| walking connection timing | 0x12BDDA | 0xACF64 (`e8 97 78 4b 00`) | path in RSI; R10 live after the call, preserved |
| walking route cost | 0x5799E1 | 0x2DABBD (`e8 3e 9c 28 00`) | path in RBX; the evaluator's second resolver call (unpatched) maps to 0x2DAC94 |
| walking cache regeneration | 0x438396 / 0x4383A3 | 0x5E5CED / 0x5E5CFA | jumps `0f 8d 20 03 00 00`, `0f 85 18 03 00 00`; skipped block logs "Import - Regenerating walking and parking connections" in both |

Callers match: route speed 3/3, vehicle speed 2/2 (the vehicle tick, 0x6995C0 to 0x6FB5F0), primary evaluator 9/9, alternate 2/2, special 4/4, walking builder 6/6. The resolver has 178 direct callers instead of 186 because the older compiler inlines it in a few places; the plugin patches only the two call sites above, never the resolver. The save-version global has the same set of version comparisons (highest 0x7B), so the raised threshold 127 still covers every save.

The site table now also records per build: the register holding the road at the special site, the four following branches, both regeneration jumps, and the speed-function entry bytes.

## Game version 1.2.0.9, Steam build 26898154 (0.2.3)

The 25 Nov 2026 update replaced both 64-bit executables again. The main-menu version line reads v1.2.0.9 (for reference, the 11 Nov build labelled "1.1.1.10" in this document reads v1.1.1.13). Each new executable was compared with its own predecessor (same compiler), by aligning function fragments and comparing masked instruction streams.

| Patch | SOVIET64.exe 1.2.0.9 | SOVIET.exe 1.2.0.9 | Road register |
| --- | --- | --- | --- |
| route construction tracking | 0x59F9FB | 0x2DFA6E | RBX / RBX |
| road route access | 0x59FA10 | 0x2DFA83 | RBX / RBX |
| alternate route access | 0x5A0541 (`75 56`) | 0x2E0638 (`75 52`) | RBX / **RDI** |
| special route access | 0x5A0F91 | 0x2E0FB1 | RDI / RSI |
| route speed | 0x3DC450 (14-byte entry) | 0x572430 (16) | |
| vehicle speed | 0x3DC650 (17) | 0x572620 (15) | |
| walking connection timing | 0x14465A | 0xAEF74 | RSI |
| walking route cost | 0x59FDB1 | 0x2DFE2D | RBX |
| infrastructure resolver | 0x3DBFB0 | 0x571F90 | not patched |
| walking cache regeneration | 0x45CA64 / 0x45CA71 | 0x5F896C / 0x5F8979 | |

What changed and what did not:

- The route-search settings object gained fields: every settings offset from +0x24 moved by 4 bytes, and from +0xB0 by 8. The world object grew by 0x28-0x30 bytes in the region read by the speed functions (+0x5B0/+0x5C4/+0xE74 became +0x5D8/+0x5EC/+0xEA4). The plugin reads neither object; the fixtures use the new settings offsets.
- Road and construction-job fields are unchanged: every use of +0x11C, +0x120, +0x124, +0x12C, +0x138, +0x140, +0x141, +0x328, +0x330 and job +0xEA8 appears the same number of times in each hooked function of both builds, and the patched comparisons have identical bytes.
- The alternate evaluator gained code after its finished check; the check itself (finished, then route flag, then the construction job and its demolition byte) is unchanged. In SOVIET.exe the road now lives in RDI there, so the site table records the road register for every comparison.
- The resolver gives bit-identical results to the previous build on every input once its one moved world field (+0xE78, now +0xEA8; read only for system 0, level -1) is placed at both offsets, and the two 1.2.0.9 executables agree with each other on all 161,280 test calls. The plugin's walking gateways only use system 4.
- Callers match one-to-one: route speed 3, vehicle speed 2, evaluator 9, alternate 2, special 4, walking builder 6; resolver 186 (SOVIET64.exe) and 178 (SOVIET.exe).
- New saves are written with save version 0x7D (125); the highest version the game compares is 0x7C. The raised regeneration threshold 127 still covers every save, with less margin than before.

## Validation

`tests\run.bat` runs, for each available mapped game image:

- `test.exe` (source built with ROADWORKS_TEST): 292 checks per build (the predicate is exercised for RBX, RDI and RSI), executing the game's own route evaluator, speed functions and resolver from the mapped image with synthetic road/node objects. New in 0.2.1: fingerprint selects the right build table, a changed timestamp or SizeOfImage is refused without writes.
- `dll_harness.exe` with the release `build\RoadworksTraffic.dll`: 42 checks per build: exports and API version, installation, that only declared patch bytes change, that each comparison site calls a predicate reading the register that holds the road there, routing at 20 km/h (18.000 per 100 m), speed caps and their restoration on completion, exclusion of blueprints, demolition, bridges and tunnels, construction footpath walking cost 200 (mud) vs 100 finished, and refusal of a second installation.
- Previous DLLs against builds they do not support: 0.2.0 refuses 1.1.1.10, 0.2.1 refuses SOVIET.exe 1.1.1.10 and 0.2.2 refuses both 1.2.0.9 executables, image untouched (7 checks each).

Results for 0.2.3: 1.1.1.9, 1.1.1.10 (both executables) and 1.2.0.9 (both executables) each 292 + 42 passed; all refusal checks passed. The alternate and special evaluators are covered by the site, branch and predicate checks but are not executed in the fixtures. These are native image fixtures. They do not run a live city simulation and are not gameplay tests.

## Remaining validation

Native fixtures do not reproduce all game-world lifecycle behavior. In particular, a live upgrade may invalidate cached routes or trigger another condition not represented in the fixture. The road feature was confirmed in gameplay on 1.1.1.9. On 1.1.1.10 SOVIET64.exe, 0.2.1 loaded live through TesmioLoader b0.3.7 (10 patches installed, a save loaded with walking regeneration, clean exit) but roadworks behavior was not observed. SOVIET.exe (any version) and 1.2.0.9 have not been run live. The pedestrian lifecycle has not been tested live on any build.

## Reference sources

- https://github.com/MaxLegend/TesmioLoader (API header and loader contract)
- https://github.com/Ultimate-Universe/WRSR-TesmioLoader-ForceNodes (road-object layout reference and matching executable fingerprint)
- https://github.com/SosseTurner/Railspeed-Plugin-for-Workers-and-Resources (infrastructure speed-resolver identification)

Analysis database and decompiled output are local development artifacts, excluded from release packages.
