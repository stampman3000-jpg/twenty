"""Generate SDK sources for factory sounds, or convert an external bank in isolation."""
import json
import os
from pathlib import Path
import re
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(Path(os.environ["MPC_SDK"]) / "tools"))
import presets as sdk


def source(project, sounds, folder):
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
    data = {"presets": entries}
    # Ask the real router for fan-out badges after restoring the cable chunk.
    resolved = sdk.resolve(data, desc, sdk.Report())
    commands = "".join("BUILD " + " ".join(map(str, r["values"])) + "\n" for r in resolved)
    host = [desc["_library"], "state"]
    chunks = sdk.run_host_sim(host, commands)
    rows = sdk.run_host_sim(host, chunks.replace("CHUNK ", "READ ")).splitlines()
    if len(rows) != len(entries):
        raise ValueError("incomplete host state response")
    for entry, row in zip(entries, rows):
        values = list(map(float, row.split()[1:]))
        if len(values) != len(ids):
            raise ValueError(row)
        entry["values"].update(zip(ids[99:134], map(int, values[99:134])))
    path = project / "presets" / "presets.json"
    path.parent.mkdir(exist_ok=True)
    path.write_text(json.dumps(data, indent=2))


def factory(sounds):
    fx = sorted((p for p in sounds if p["fxOrder"] >= 0), key=lambda p: p["fxOrder"])
    for kind, bank in (("mpc", sounds), ("fx", fx)):
        source(ROOT / "plugins" / ("at20_" + kind), bank, "Factory")


def convert(path):
    bank = json.loads(path.read_text())
    folder = path.stem
    if not re.fullmatch(r"[\w ]+", folder) or folder.lower() == "factory":
        raise ValueError("Use a bank filename of letters, digits, spaces or underscores")
    project = ROOT / "plugins/at20_mpc"
    init = json.loads((project / "presets/presets.json").read_text())["presets"][0]["values"]
    sounds = [{"name": p["name"], "values": {**init, **bank.get("base", {}), **p["params"]}}
              for p in bank.get("candidates", bank.get("presets", []))]
    output = ROOT / "dist" / folder
    output.parent.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
        stage = Path(tmp)
        (stage / "plugin.json").symlink_to(project / "plugin.json")
        (stage / "build").symlink_to(project / "build")
        source(stage, sounds, folder)
        sdk.build(str(stage), str(stage))
        output.mkdir(exist_ok=True)
        for preset in (stage / "Presets").glob("*.xpl"):
            preset.replace(output / preset.name)
    print(f"{len(sounds)} presets in {output}")


if __name__ == "__main__":
    convert(Path(sys.argv[1]))
