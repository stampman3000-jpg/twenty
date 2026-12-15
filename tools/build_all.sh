#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
export MPC_SDK="${MPC_SDK:-$HOME/work/mpc-plugin-builder-sdk-1.2}"
tools="$MPC_SDK/tools"
mkdir -p dist
python3 tools/gen_ui_assets.py
python3 tools/gen_skins.py
for project in plugins/at20_{mpc,fx}; do
    python3 "$tools/build.py" "$project" --target native --no-presets
done
python3 tools/gen_presets.py
python3 tools/desktop.py
for project in plugins/at20_{mpc,fx}; do
    python3 "$tools/build.py" "$project" --desktop --desktop-platforms macOS-arm64,macOS-intel64 --mac-sign none
    python3 "$tools/preview_ui.py" "$project" --out "docs/previews/${project##*/}"
    python3 "$tools/package.py" "$project" --out dist
done
