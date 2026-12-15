"""Package the SDK builds as catalogue zips and check both architectures."""

import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import shutil
import tempfile
import zipfile

OPEN_MPC_TOOLS = Path(os.environ["OPEN_MPC"]) / "tools"
sys.path.insert(0, str(OPEN_MPC_TOOLS))
from catalog_check import check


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
    plugin = json.loads((project / "plugin.json").read_text(encoding="utf-8"))
    name, version = plugin["name"], plugin["version"]
    slug = re.sub(r"[^A-Za-z0-9]+", "-", name).strip("-")
    folder = project / "build" / f"{plugin['manufacturer']} - VST - {name}"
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
        files = list((stage / "Presets").iterdir())
        expected = 56 if plugin["uid"] == "TWNT" else 22
        if len(files) != expected or any(not f.match("???-Factory-*.xpl") for f in files):
            raise SystemExit("Unexpected preset payload")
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
            with zipfile.ZipFile(f"dist/{slug}-{version}-{gen}.zip", "w", zipfile.ZIP_DEFLATED) as z:
                for f in sorted(stage.rglob("*")):
                    if not f.is_file() or f == stage / plugin[drop]:
                        continue
                    dest = str(f.relative_to(stage.parent))
                    if f == stage / "plugin.json":
                        z.writestr(dest, json.dumps(manifest, indent=2))
                    else:
                        z.write(f, dest)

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
