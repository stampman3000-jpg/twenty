# AGENTS.md

Twenty and Twenty FX are a public MPC port of Audio Tools AT20V (an MS-20-style synth). Stampman3000 did the MPC port. The synthesis DSP stays Audio Tools' work. Licence is AGPL-3.0-or-later. `README.md` is the page for people. The long module map is `docs/ARCHITECTURE.md`. This file is the map and the rules.

Two plugins, one engine:

- Twenty, UID `TWNT`, instrument. `plugins/at20_mpc/`.
- Twenty FX, UID `TWFX`, effect. `plugins/at20_fx/`.

The MPC saves the identifiers from each `plugin.json`. Keep `TWNT` and `TWFX` and their parameter indices stable.

## Layout

- `dsp/` — the portable AT20V engine (`Engine.h`, `Korg35.h`, `Oscillators.h`, `PatchRouter.h`, `Fx.h`, and the rest).
- `bridge/` — parameters, the MPC adapter (`AT20Plugin.h`), startup state and generated test presets.
- `plugins/at20_mpc/`, `plugins/at20_fx/` — SDK projects and skins.
- `third_party/audio_tools` — the upstream checkout the comparison test reads. Clone with `--recurse-submodules`.
- `tests/` — DSP validation, the upstream comparison, the CPU bench, Q-Link map validation, and the VST patchbay test.
- `tools/build_all.sh`, `tools/run_tests.sh`, `tools/ci_release_check.py`, and the Python art/preset scripts.
- `docs/VALIDATION.md` — the measured CPU notes. `CHANGELOG.md`, `screenshots/`, `tested.json`, `LICENSE`, `NOTICE.md`.

## Build and test

Clone with `--recurse-submodules` and set `MPC_SDK` to an Akai MPC Plugin Builder SDK v1.2 checkout containing `tools/build.py`. [Akai SDK](https://github.com/inmusic-software/mpc-plugin-builder-sdk)

```bash
./tools/build_all.sh
./tools/run_tests.sh
```

`build_all.sh` draws skins, builds both plugins native plus ARM32, ARM64 and unsigned macOS arm64/Intel, and writes zips under `dist/`.

`run_tests.sh` always compiles `tests/validate_dsp.cpp` and `tests/bench_cpu.cpp` with `clang++` into `build_tests/`. The upstream comparison runs only when `third_party/audio_tools/plugins/at20v/Source` is present. host_sim and the VST link test run only when `$MPC_SDK/.sdk-tools/host_sim` exists, and they need the native libraries from a build. A green run with those pieces missing has not checked the packaged plugin.

Follow [the migration recipe](docs/SDK-1.2-MIGRATION.md). Build before tests. Native metadata feeds desktop.py and gen_presets.py. Keep addProgram absent, free XPL files in the Factory browser folder and private conversions under dist only. Never commit generated GUI files, previews, XPLs or WAVs. Check all SDK previews under docs/previews. Only instruments use the browser images. Check the round 64 × 64 Track Edit icon alongside the tile. Never install into desktop MPC without approval.

## Gotchas

- Do not retune `dsp/` unless the owner asked for a sound fix. Re-run `./tools/run_tests.sh`, including the upstream comparison, after any DSP edit.
- The audio thread must not allocate or take a lock. Host parameter notices stay on the background notifier, not inside `process`.
- MPC touch ignores a fully transparent hit target. Jack plates stay at a tiny non-zero alpha. That is in `docs/ARCHITECTURE.md`. Leave it.
- `.gitignore` ignores `*.png` except `screenshots/*.png`. Do not force-add skin PNGs or `dist/`.

## Release

- Build both plugins with `tools/build_all.sh`. For the armv7 and aarch64 catalogue zips, set `OPEN_MPC` to the Open MPC checkout and run `python3 tools/ci_release_check.py --repo stampman3000-jpg/twenty --license AGPL-3.0-or-later plugins/at20_mpc plugins/at20_fx`.
- Before packaging, check the staged `Plugin Skins/browser_images/soundsmode.png` is a current 270 × 110 PNG. Twenty's generator is `tools/gen_ui_assets.py`. Generate a matching tile if needed and commit the tile change before packing. Check it is in each applicable archive. A tile fix alone needs neither a release nor a catalogue PR.
- For folder-only MPC deploy zips, package the built SDK folders separately per plugin and generation. Gen1 carries only `file32` and Gen2 only `file64`. Keep numeric `X.Y.Z` and the four-character UID in `plugin.json`. Keep shell scripts and `.DS_Store` out of these zips.
- Never ship paid expansion packs inside the free release zips or commit them to the repo. Only free factory content ships.
- Do not commit `dist/`, `build/`, `build_tests/`, `*.zip`, `*.so`, or `*.dylib`.
- Never delete, replace, or re-upload a published release zip. A fix is a new version beside the old one, tagged on the commit that built it.
- Keep the AGPL-3.0-or-later licence and Audio Tools credit. Catalogue releases need public source, documented build flags, a tag at the build commit and both architectures. Use `pluginList-arm-64bit` for Gen2 legacy registration.
- Ask Johnny before any MPC access, push, remote change, tag, release, PR or other public action.
- This repo is public. No home address, no personal email, no private files. Commits are `Stampman3000 <stampman3000@gmail.com>`. Do not rewrite history.
