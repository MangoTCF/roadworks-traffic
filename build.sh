#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")"
mkdir -p build
"${CXX:-x86_64-w64-mingw32-g++}" -std=c++17 -O2 -Wall -Wextra -static -shared \
    -o build/RoadworksTraffic.dll src/RoadworksTraffic.cpp
install -m 644 RoadworksTraffic.ini build/RoadworksTraffic.ini
