"""Read packaged XPL chunks and render their musical parameters through host_sim."""
import os
from pathlib import Path
import re
import subprocess
import sys

sdk = Path(os.environ["MPC_SDK"])
sys.path.insert(0, str(sdk / "tools"))
import presets

root = Path(__file__).resolve().parents[1]
for kind, count, indices in (("mpc", 56, [0, 1, 2]), ("fx", 22, [0])):
    project = root / "plugins" / ("at20_" + kind)
    manifest = presets.load_manifest(str(project))
    desc = presets.describe(str(project), manifest)
    paths = sorted((project / "build" / presets.folder_name(manifest) / "Presets").glob("*.xpl"))
    assert len(paths) == count and not desc["programs"]
    legacy = os.getenv("TWENTY_LEGACY")
    chunks = []
    for i, path in enumerate(paths):
        uid, _, _, chunk = presets.fxb_unwrap(presets.read_xpl(path)["state"])
        assert uid == desc["vst"]["uniqueID"] and "-Factory-" in path.name
        values, extra = presets.parse_chunk(chunk)
        assert len(values) == 182 and len(extra) == 31
        if kind == "mpc" and i in (0, 10):
            (root / "build_tests" / f"{i}.chunk").write_bytes(chunk)
        if legacy:
            chunks.append(root / "build_tests" / f"{kind}{i}.chunk")
            chunks[-1].write_bytes(chunk)
        if i not in indices:
            continue
        wav = root / "build_tests" / (path.stem + ".wav")
        cmd = [sdk / ".sdk-tools/host_sim", desc["_library"], "render", "--seconds", "2", "--out", wav]
        for p in desc["params"][:99]:
            value = values[p["id"]]
            label = p["choices"][round(value)] if p["choices"] else f"{value:.9g}"
            cmd.extend(["--set", f'{p["name"]}={label}'])
        log = subprocess.check_output(cmd, text=True)
        print(log.splitlines()[0])
        peak, rms = map(float, re.search(r"peak ([-.\d]+) dBFS, RMS ([-.\d]+)", log).groups())
        assert -65 < rms <= peak <= 0 and wav.stat().st_size > 100000, log

    if legacy:
        exe = root / "build_tests/legacy"
        subprocess.run(["clang++", "-std=c++17", "-I", sdk / "framework",
                        root / "tests/legacy_chunks.cpp", "-ldl", "-o", exe], check=True)
        lib = Path(desc["_library"])
        subprocess.run([exe, Path(legacy) / lib.name, lib, *chunks], check=True)
