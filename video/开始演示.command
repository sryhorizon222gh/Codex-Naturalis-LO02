#!/bin/zsh
set -eu
cd "$(dirname "$0")"
export PATH="$HOME/.local/bin:/usr/local/bin:/opt/homebrew/bin:$PATH"
if [[ ! -x build/codex_naturalis ]]; then
  cmake -S ../Projet/Codex-Naturalis-V3.5.1 -B build -DCMAKE_BUILD_TYPE=Release
  cmake --build build --target codex_naturalis --parallel 4
fi
exec /usr/bin/python3 demo.py "$@"
