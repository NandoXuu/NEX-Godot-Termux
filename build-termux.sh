#!/data/data/com.termux/files/usr/bin/bash
set -e
cd "$(dirname "$0")"
if [ ! -d godot-cpp ]; then
  echo "godot-cpp não encontrado. Rode: git submodule update --init --recursive"
  exit 1
fi
scons platform=android target=template_debug arch=arm64
