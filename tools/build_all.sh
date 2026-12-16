#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
export MPC_SDK="${MPC_SDK:-$HOME/work/mpc-plugin-builder-sdk-1.2}"
tools="$MPC_SDK/tools"
mac_targets=macOS-arm64,macOS-intel64
mkdir -p dist
python3 tools/gen_ui_assets.py
python3 tools/gen_skins.py
for project in plugins/at20_{mpc,fx}; do
    python3 "$tools/build.py" "$project" --target native --no-presets
done
python3 tools/gen_presets.py
python3 tools/desktop.py
for project in plugins/at20_{mpc,fx}; do
    python3 "$tools/build.py" "$project" --desktop --desktop-platforms "$mac_targets" --mac-sign none --no-validate
    # The SDK can finish even if a requested desktop target failed. Check the actual manifest.
    python3 - "$project" "$mac_targets" <<'PY'
import json
from pathlib import Path
import sys

project = Path(sys.argv[1])
source = json.loads((project / "plugin.json").read_text())
bundle = project / "build" / f"{source['manufacturer']} - VST - {source['name']}"
manifest = json.loads((bundle / "plugin.json").read_text())
for key in ("file32", "file64", *sys.argv[2].split(",")):
    library = manifest.get(key)
    if not isinstance(library, str) or not library.strip():
        raise SystemExit(f"{bundle.name}: missing {key} in the built plugin.json")
    relative = Path(library)
    if relative.is_absolute() or ".." in relative.parts:
        raise SystemExit(f"{bundle.name}: {key} must point inside the plugin folder")
    paths = (bundle / relative, *(bundle / parent for parent in relative.parents))
    if any(path.is_symlink() for path in paths):
        raise SystemExit(f"{bundle.name}: {key} resolves through a symlink MPC will skip")
PY
    python3 "$tools/validate.py" "$project" --strict
    python3 "$tools/presets.py" check "$project"
    python3 "$tools/preview_ui.py" "$project" --out "docs/previews/${project##*/}"
    python3 "$tools/package.py" "$project" --out dist --allow-unsigned-desktop
done
