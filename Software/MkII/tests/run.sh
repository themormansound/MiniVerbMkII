#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build-host
c=vendor/CloudSeed
${CXX:-g++} -std=c++17 -O1 -g -DMINI_HOST -DDSY_SDRAM_BSS= \
  -fsanitize=address,undefined -fno-omit-frame-pointer -Isrc -I"$c" \
  tests/smoke.cpp src/cloud.cpp "$c/FastSin.cpp" "$c/AudioLib/Biquad.cpp" \
  "$c/AudioLib/ShaRandom.cpp" "$c/AudioLib/ValueTables.cpp" "$c/Utils/Sha256.cpp" -o build-host/smoke
ASAN_OPTIONS=detect_leaks=0 build-host/smoke
