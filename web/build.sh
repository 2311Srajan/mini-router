#!/usr/bin/env bash
# Compiles the routing code to WebAssembly for the browser demo. Needs: pip install ziglang
set -euo pipefail
cd "$(dirname "$0")/.."
python3 -m ziglang c++ -target wasm32-wasi -std=c++17 -Os -s -mexec-model=reactor -fno-exceptions \
  web/bindings.cpp src/routing.cpp src/prefix_trie.cpp -o docs/router.wasm
