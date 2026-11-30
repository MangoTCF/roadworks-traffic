# Building Roadworks Traffic

On Linux, install the MinGW-w64 x64 C++ compiler and run `./build.sh`. On Windows, use Visual Studio 2022 or newer C++ x64 build tools and the Windows SDK. `build.bat` locates the installation using vswhere and builds with `/std:c++17 /O2 /MT /W4 /EHsc`. Both scripts write `build/RoadworksTraffic.dll` and its default INI.

The API header in `include` is the TesmioLoader plugin API 4 contract. The game offsets target WRSR 1.2.0.9 SOVIET64.exe (PE timestamp 0x6B05A574) and SOVIET.exe (0x6B05AA52), 1.1.1.10 SOVIET64.exe (0x6A8D4087) and SOVIET.exe (0x6A8D4223), and 1.1.1.9 x64 (0x6A3EB6AD), one site table per build. Updating to another game executable requires new analysis and validation; see IMPLEMENTATION.md.

## Native-code fixtures

Tests require Python 3 with `pefile`, accessible as `python` in PATH, plus the same C++ tools and MASM. Run:

```bat
build.bat
tests\run.bat "C:\path\to\SovietRepublic\SOVIET64.exe"
```

The fixture generator reads your local game executable and creates `analysis/image-<PE timestamp>.bin`. Run it once per game build you have. For each image, `test.exe` executes the game's native routing and speed functions against synthetic infrastructure objects. `dll_harness.exe` loads the release DLL against the same image and accepts the optional final argument `per-surface`, `legacy-speed` or `legacy-builds-off`. Pass SOVIET.exe and SOVIET64.exe in turn to cover both Windows executables. MASM checks register preservation in generated gateways.

Do not distribute `analysis`, game code, decompiled output, or the mapped image. The Workshop package contains only plugin source, settings, documentation, tests, and original artwork.

## Artwork

`artwork/make_preview.py` renders the original schematic thumbnail using Python and Pillow. Run it with the desired output path as its argument. The Windows Bahnschrift font is used if available, with a Pillow font fallback. Font files are not distributed.
