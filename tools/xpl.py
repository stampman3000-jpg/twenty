"""Generate SDK sources for factory sounds, or convert an external bank in isolation."""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(Path(os.environ["MPC_SDK"]) / "tools"))
import presets as sdk


def source(project, sounds, folder, first_number=None):
    desc = sdk.describe(str(project), sdk.load_manifest(str(project)))
    ids = [p["id"] for p in desc["params"]]
    entries = []
    for sound in sounds:
        values = sound["values"]
        if not isinstance(values, dict):
            values = dict(zip(ids, values))
        values = {k: int(v) if isinstance(v, float) and v.is_integer() else v for k, v in values.items()}
        name = re.sub(r'[/\\:*?"<>|\-]', ' ', sound["name"])
        entries.append(dict(name=" ".join(name.split()), folder=folder, values=values))
    if entries and first_number is not None:
        entries[0]["number"] = first_number
    data = {"presets": entries}
    # Supply the derived jack frames in the chunk, preserving all host-saved values on load.
    resolved = sdk.resolve(data, desc, sdk.Report())
    commands = []
    for r in resolved:
        v = r["values"]
        commands.append(" ".join(f"{int(v[i])} {int(v[i+15])}" for i in range(69, 84)))
    with tempfile.TemporaryDirectory() as tmp:
        helper = Path(tmp) / "jack_frames"
        subprocess.run(["clang++", "-std=c++17", ROOT / "tools/jack_frames.cpp", "-o", helper], check=True)
        rows = subprocess.check_output([helper], input="\n".join(commands), text=True).splitlines()
    if len(rows) != len(entries):
        raise ValueError("incomplete router output")
    for entry, row in zip(entries, rows):
        entry["values"].update(zip(ids[99:134], map(int, row.split()), strict=True))
    path = project / "presets" / "presets.json"
    path.parent.mkdir(exist_ok=True)
    path.write_text(json.dumps(data, indent=2))


def factory(sounds):
    fx = sorted((p for p in sounds if p["fxOrder"] >= 0), key=lambda p: p["fxOrder"])
    for kind, bank in (("mpc", sounds), ("fx", fx)):
        source(ROOT / "plugins" / ("at20_" + kind), bank, "Factory")


def previous_exports(output, folder, manifest):
    """Identify earlier converter output without claiming other user files."""
    exports = set()
    for path in output.glob(f"*-{folder}-*.xpl"):
        parts = sdk.parse_preset_filename(path.stem)
        if path.is_symlink() or not path.is_file() or parts["group"] or parts["folder"] != folder:
            continue
        try:
            plugin = sdk.read_xpl(path)["plugin"]
        except (sdk.PresetError, ValueError):
            continue
        if (plugin.get("sdkPresets") == sdk.SDK_STAMP_VERSION and plugin.get("file") == sdk.plugin_identifier(manifest)
                and plugin.get("uid") == f"{sdk.plugin_uid(manifest):x}"
                and plugin.get("manufacturer") == manifest["manufacturer"]):
            exports.add(path.name)
    return exports


def bank_sounds(path, defaults):
    """Presets the old Twenty bank loader appended: start from Init, then base, then params.

    `pick: false` is a spare and was not loaded."""
    bank = json.loads(path.read_text())
    presets = bank.get("candidates", bank.get("presets"))
    if presets is None:
        presets = [{**bank, "name": bank.get("name", path.stem)}] if "params" in bank else []
    sounds = []
    for preset in presets:
        if preset.get("pick") is False:
            continue
        sounds.append({"name": preset["name"],
                       "values": {**defaults, **bank.get("base", {}), **preset.get("params", {})}})
    return sounds


def _close(got, expected):
    got, expected = float(got), float(expected)
    return abs(got - expected) <= 1e-3 * max(1.0, abs(got), abs(expected))


def check_preset_values(path, expected, desc):
    """Every plain value stored in an .xpl equals the values the converter asked the plugin to save."""
    values, _ = sdk.parse_chunk(sdk.fxb_unwrap(sdk.read_xpl(path)["state"])[3])
    ids = [p["id"] for p in desc["params"]]
    if list(values) != ids:
        raise ValueError(f"{path.name} does not store Twenty's parameter list")
    for pid, exp in zip(ids, expected):
        if not _close(values[pid], exp):
            raise ValueError(f"{path.name} {pid}: file has {values[pid]}, loader has {exp}")


def factory_count(project=ROOT / "plugins/at20_mpc"):
    return len(json.loads((project / "presets/presets.json").read_text())["presets"])


def write_pack(path, output, pack, first_number=None):
    """Write one JSON bank as flat Presets files: NNN-<pack>-<preset>.xpl."""
    folder = " ".join(str(pack).split())
    if not re.fullmatch(r"[\w ]+", folder) or folder.lower() == "factory":
        raise ValueError("Use a pack name of letters, digits, spaces or underscores other than Factory")
    project = ROOT / "plugins/at20_mpc"
    factory_presets = json.loads((project / "presets/presets.json").read_text())["presets"]
    init = factory_presets[0]["values"]
    sounds = bank_sounds(Path(path), init)
    if not sounds:
        raise ValueError("The bank has no presets")
    min_start = len(factory_presets) + 1
    start = min_start if first_number is None else int(first_number)
    last = start + len(sounds) - 1
    if start < min_start or last > 99999:
        raise ValueError(f"start must be at least {min_start} and leave room for the whole bank")
    output = Path(output)
    if output.exists() or output.is_symlink():
        raise ValueError(f"choose a new export directory: {output}")
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
        stage = Path(tmp)
        (stage / "plugin.json").symlink_to(project / "plugin.json")
        (stage / "build").symlink_to(project / "build")
        source(stage, sounds, folder, first_number=start)
        manifest = sdk.load_manifest(str(project))
        desc = sdk.describe(str(project), manifest)
        resolved = sdk.resolve(json.loads((stage / "presets/presets.json").read_text()), desc, sdk.Report())
        sdk.build(str(stage), str(stage))
        files = {preset.name: preset for preset in (stage / "Presets").glob("*.xpl")}
        by_stem = {entry["stem"]: entry for entry in resolved}
        if set(files) != {stem + ".xpl" for stem in by_stem}:
            raise ValueError("the SDK wrote a different set of preset files than the bank")
        for name, preset in files.items():
            entry = by_stem[preset.stem]
            parts = sdk.parse_preset_filename(preset.stem)
            if parts["group"] or parts["folder"] != folder or parts["name"] != entry["name"]:
                raise ValueError(f"unexpected preset filename {name}")
            check_preset_values(preset, entry["values"], desc)
        output.mkdir()
        for name, preset in files.items():
            preset.replace(output / name)
    return len(sounds)


def pack_name(path):
    folder = " ".join((path.name if path.is_dir() else path.stem).split())
    if not re.fullmatch(r"[\w ]+", folder) or folder.lower() == "factory":
        raise ValueError("Use a pack name of letters, digits, spaces or underscores other than Factory")
    return folder


def convert(path, output_root=ROOT / "dist", *, banks_root=False, first_number=None):
    packs = [path]
    if path.is_dir() and (banks_root or path.name.casefold() in {"twenty banks", "banks"}):
        packs = [child for child in sorted(path.iterdir()) if not child.name.startswith(".")
                 and not child.is_symlink() and (child.is_dir() or child.suffix.lower() == ".json")]
        if not packs:
            raise ValueError(f"No packs in {path}")
    names = [pack_name(pack) for pack in packs]
    if len(set(name.casefold() for name in names)) != len(names):
        raise ValueError(f"Duplicate pack names after filename cleanup in {path}")
    next_number = factory_count() + 1 if first_number is None else int(first_number)
    for pack, name in zip(packs, names):
        count = convert_pack(pack, output_root, name, first_number=next_number)
        next_number += count


def convert_pack(path, output_root, folder, first_number=None):
    project = ROOT / "plugins/at20_mpc"
    factory_presets = json.loads((project / "presets/presets.json").read_text())["presets"]
    init = factory_presets[0]["values"]
    files = (sorted(file for file in path.rglob("*") if file.suffix.lower() == ".json"
                    and not file.is_symlink() and file.is_file()
                    and not any(part.startswith(".") for part in file.relative_to(path).parts))
             if path.is_dir() else [path])
    sounds = [sound for file in files for sound in bank_sounds(file, init)]
    if not sounds:
        raise ValueError("The bank has no presets")
    # MPC's scrollable preset list stops at a gap in the numbers. Number on
    # straight after Factory (001-056 -> 057+) with no gap.
    min_start = len(factory_presets) + 1
    start = min_start if first_number is None else int(first_number)
    if start < min_start or start + len(sounds) - 1 > 99999:
        raise ValueError(f"start must be at least {min_start} and leave room for the whole bank")
    output = output_root / folder
    if output.is_symlink():
        raise ValueError(f"The bank output must be a directory, not a symlink: {output}")
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
        stage = Path(tmp)
        (stage / "plugin.json").symlink_to(project / "plugin.json")
        (stage / "build").symlink_to(project / "build")
        source(stage, sounds, folder, first_number=start)
        sdk.build(str(stage), str(stage))
        files = {preset.name: preset for preset in (stage / "Presets").glob("*.xpl")}
        old = previous_exports(output, folder, sdk.load_manifest(str(project)))
        for name in files.keys() - old:
            dest = output / name
            if dest.exists() or dest.is_symlink():
                raise FileExistsError(f"The export would overwrite an existing file: {dest}")
        output.mkdir(exist_ok=True)
        for name, preset in files.items():
            preset.replace(output / name)
        for name in old - files.keys():
            (output / name).unlink(missing_ok=True)
    print(f"{len(sounds)} presets in {output}")
    return len(sounds)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="legacy banks root, pack folder, or JSON file")
    parser.add_argument("--out", type=Path, default=ROOT / "dist")
    parser.add_argument("--banks-root", action="store_true", help="treat a custom directory as a banks root")
    parser.add_argument("--start", type=int, default=None,
                        help="first preset number (default: right after Factory, 57; pass when stacking packs)")
    args = parser.parse_args()
    convert(args.source, args.out, banks_root=args.banks_root, first_number=args.start)
