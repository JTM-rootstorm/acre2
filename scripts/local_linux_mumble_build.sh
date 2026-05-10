#!/usr/bin/env bash
set -euo pipefail

build_dir="${1:-build/linux-mumble}"

cmake -S extensions -B "$build_dir" -G Ninja \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DACRE_BUILD_MUMBLE_LINUX=ON \
  -DACRE_BUILD_MUMBLE_WIN=OFF \
  -DACRE_BUILD_TEAMSPEAK=OFF \
  -DACRE_BUILD_ARMA_EXTENSION=OFF \
  -DACRE_BUILD_STEAM_HELPER=OFF \
  -DACRE_BUILD_EXTRAS=OFF \
  -DACRE_ENABLE_DIRECTX=OFF \
  -DACRE_ENABLE_SOCKET_IPC=ON

cmake --build "$build_dir" --target ACRE2Mumble --verbose

printf "\nBuilt files that look like Mumble plugins:\n"
find "$build_dir" -type f \( -name "*mumble*.so" -o -name "acre2*.so" \) -print | sort
