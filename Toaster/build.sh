#!/bin/bash
set -e
cd "$(dirname "$0")"
command -v cmake >/dev/null || { echo "Install CMake first: https://cmake.org/download (or: brew install cmake)"; exit 1; }
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j 8
echo "Done. Quit and reopen GarageBand, then look under Audio Units > Alex."
