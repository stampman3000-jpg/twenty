"""Read packaged XPL chunks and render their musical parameters through host_sim."""
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

sdk = Path(os.environ["MPC_SDK"])
sys.path.insert(0, str(sdk / "tools"))
import presets

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / "tools"))
from xpl import convert

for kind, count, indices in (("mpc", 56, [0, 1, 2]), ("fx", 22, [0])):
    project = root / "plugins" / ("at20_" + kind)
    manifest = presets.load_manifest(str(project))
    desc = presets.describe(str(project), manifest)
    paths = sorted((project / "build" / presets.folder_name(manifest) / "Presets").glob("*.xpl"))
    assert len(paths) == count and not desc["programs"]
    if kind == "mpc":
        instrument_factory = [p.name for p in paths]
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

# A bank that used to sort before Factory. Re-export cleans up the old duplicate
# without touching another file in the output folder.
with tempfile.TemporaryDirectory() as tmp:
    scratch = Path(tmp)
    bank = scratch / "A Bank.json"
    bank.write_text(json.dumps({"base": {"volume": 0.5}, "candidates": [{"name": "Preset", "params": {}}]}))
    convert(bank, output_root=scratch)
    output = scratch / "A Bank"
    preset_name = "057-A Bank-Preset.xpl"
    assert sorted(p.name for p in output.iterdir()) == [preset_name]
    assert sorted(instrument_factory + [preset_name], key=str.lower) == instrument_factory + [preset_name]
    (output / preset_name).rename(output / "001-A Bank-Preset.xpl")
    other = output / "001-A Bank-User file.xpl"
    other.write_text("User file")
    convert(bank, output_root=scratch)
    assert sorted(p.name for p in output.iterdir()) == [other.name, preset_name]
    assert other.read_text() == "User file"
    assert presets.read_xpl(output / preset_name)["plugin"]["file"] == "VST:Twenty"
    print("PASS  Converted bank follows Factory and replaces its previous export")


with tempfile.TemporaryDirectory() as tmp:
    scratch = Path(tmp)
    banks = scratch / "Twenty Banks"
    folder = banks / "Folder Pack"
    folder.mkdir(parents=True)
    single = folder / "Solo.json"
    single.write_text(json.dumps({"name": "Solo", "params": {}}))
    (folder / "More.json").write_text(json.dumps({"presets": [{"name": "More", "params": {}}]}))
    pack = banks / "File Pack.json"
    pack.write_text(json.dumps({"presets": [{"name": "One", "params": {}}]}))

    convert(banks, scratch / "root")
    convert(folder, scratch / "folder")
    convert(pack, scratch / "file")
    convert(single, scratch / "single")
    assert sorted(p.name for p in (scratch / "root/File Pack").glob("*.xpl")) == [
        "057-File Pack-One.xpl"]
    assert sorted(p.name for p in (scratch / "root/Folder Pack").glob("*.xpl")) == [
        "058-Folder Pack-More.xpl", "059-Folder Pack-Solo.xpl"]
    assert (scratch / "folder/Folder Pack/058-Folder Pack-Solo.xpl").is_file()
    assert (scratch / "file/File Pack/057-File Pack-One.xpl").is_file()
    assert (scratch / "single/Solo/057-Solo-Solo.xpl").is_file()
    print("PASS  Banks root, pack folder, pack file and single-preset names")
