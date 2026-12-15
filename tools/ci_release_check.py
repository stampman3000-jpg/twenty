"""Package the SDK builds as catalogue zips and check both architectures."""

import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile

OPEN_MPC_TOOLS = Path(os.environ["OPEN_MPC"]) / "tools"
sys.path.insert(0, str(OPEN_MPC_TOOLS))
from catalog_check import check

ARM_KEYS = {"file32", "file64"}
LIBRARY_KEYS = ARM_KEYS | {"file", "macOS-arm64", "macOS-intel64", "windows-intel64", "windows-arm64"}


def check_hardware_payload(path, prefix, key, binary, presets, direct=False):
    with zipfile.ZipFile(path) as archive:
        names = [member.filename for member in archive.infolist() if not member.is_dir()]
        payload = {name.removeprefix(prefix) for name in names if name.startswith(prefix)}
        if direct and len(payload) != len(names):
            raise SystemExit(f"{path.name}: expected just the plugin folder at the archive root")
        manifest = json.loads(archive.read(prefix + "plugin.json"))
        libraries = {field: manifest[field] for field in LIBRARY_KEYS & manifest.keys()}
        if libraries != {key: binary} or {name for name in payload if name.startswith("VST/")} != {binary}:
            raise SystemExit(f"{path.name}: expected only {key} and its library in the plugin folder")
        if {name for name in payload if name.startswith("Presets/")} != presets:
            raise SystemExit(f"{path.name}: unexpected preset payload")
        if any(name.endswith(".sh") or Path(name).name == ".DS_Store" for name in payload):
            raise SystemExit(f"{path.name}: shell scripts or Finder metadata inside the plugin folder")


def warn_about_doc_versions(repo, slug, version):
    pattern = re.compile(
        rf"(?<![\w-])(?:{re.escape(slug)}-|{re.escape(repo)}/releases/(?:tag|download)/v)"
        r"(\d+\.\d+\.\d+)(?=-mpc\b|[\s/)\]\x60]|$)", re.IGNORECASE,
    )
    for doc in (Path("README.md"), Path("INSTALL.md"), *sorted(Path("docs").rglob("*.md"))):
        if not doc.is_file():
            continue
        for line, text in enumerate(doc.read_text(encoding="utf-8").splitlines(), 1):
            for old_version in sorted(set(pattern.findall(text)) - {version}):
                print(f"::warning file={doc},line={line}::{slug} documentation names {old_version}, current release is {version}")


def package_and_check(project, repo, license_id):
    source = json.loads((project / "plugin.json").read_text(encoding="utf-8"))
    name, version = source["name"], source["version"]
    slug = re.sub(r"[^A-Za-z0-9]+", "-", name).strip("-")
    folder = project / "build" / f"{source['manufacturer']} - VST - {name}"
    built = json.loads((folder / "plugin.json").read_text(encoding="utf-8"))
    if any(built[field] != source[field] for field in ("name", "manufacturer", "uid", "version")):
        raise SystemExit(f"{name}: built plugin.json differs from source, rebuild first")
    plugin = {key: value for key, value in built.items() if key not in LIBRARY_KEYS - ARM_KEYS}
    # Open MPC copies every extra file. Stage only the hardware SDK payload.
    with tempfile.TemporaryDirectory() as tmp:
        stage = Path(tmp) / folder.name
        for sub in ("Plugin Skins", "Presets"):
            shutil.copytree(folder / sub, stage / sub, ignore=shutil.ignore_patterns(".DS_Store", "*.sh"))
        shutil.copy2(folder / "version.xml", stage)
        if plugin["kind"] == "instrument":
            for image in ("soundsmode.png", "trackedit.png"):
                if not (stage / "Plugin Skins/browser_images" / image).is_file():
                    raise SystemExit(f"Missing {image}")
        files = sorted((stage / "Presets").iterdir())
        expected = 56 if plugin["uid"] == "TWNT" else 22
        if len(files) != expected or any(
            not file.is_file() or not re.fullmatch(rf"{number:03d}-Factory-[^-]+\.xpl", file.name)
            for number, file in enumerate(files, 1)
        ):
            raise SystemExit("Unexpected preset payload")
        presets = {f"Presets/{file.name}" for file in files}
        (stage / "VST").mkdir()
        for key in ("file32", "file64"):
            shutil.copy2(folder / plugin[key], stage / plugin[key])
        (stage / "plugin.json").write_text(json.dumps(plugin, indent=2))
        subprocess.run(
            [sys.executable, str(OPEN_MPC_TOOLS / "sdk_release.py"), str(stage),
             "--version", version, "--id", slug.lower(), "--repo", repo, "--license", license_id, "-o", "dist"],
            check=True,
        )
        for gen, keep, drop in (("Gen1", "file32", "file64"), ("Gen2", "file64", "file32")):
            manifest = dict(plugin)
            del manifest[drop]
            path = Path("dist") / f"{slug}-{version}-{gen}.zip"
            with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as z:
                for f in sorted(stage.rglob("*")):
                    if not f.is_file() or f == stage / plugin[drop]:
                        continue
                    dest = str(f.relative_to(stage.parent))
                    if f == stage / "plugin.json":
                        z.writestr(dest, json.dumps(manifest, indent=2))
                    else:
                        z.write(f, dest)
            check_hardware_payload(path, f"{folder.name}/", keep, plugin[keep], presets, direct=True)
            print(f"OK: {path.name}")

    for arch, key in (("armv7", "file32"), ("aarch64", "file64")):
        path = Path("dist") / f"{slug}-{version}-mpc-{arch}.zip"
        if not path.is_file():
            raise SystemExit(f"Missing package {path}")
        errors, warnings, release = check(
            path, catalog=True, expect_id=slug.lower(), expect_repo=repo, require_portable=True,
        )
        for warning in warnings:
            print(f"{path.name}: warning: {warning}")
        if errors:
            raise SystemExit(f"{path.name}: " + "\n".join(errors))
        manifest = release["manifest"]
        expected = ("portable", version, arch, plugin[key])
        if (manifest["layout"], manifest["version"], manifest["arch"], manifest["so"]) != expected:
            raise SystemExit(f"{path.name}: expected a portable {arch} package at version {version} with {plugin[key]}")
        check_hardware_payload(path, f"{slug}-{version}/portable/{folder.name}/", key, plugin[key], presets)
        print(f"OK: {path.name}")

    warn_about_doc_versions(repo, slug, version)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--repo", required=True)
    parser.add_argument("--license", required=True)
    parser.add_argument("projects", nargs="+", type=Path)
    args = parser.parse_args()
    for project in args.projects:
        package_and_check(project, args.repo, args.license)
