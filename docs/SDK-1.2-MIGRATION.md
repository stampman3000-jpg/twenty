# Migrating an MPC plugin to SDK 1.2

Twenty and Twenty FX are the pilot. For OP3000, Phase, SidBoy, TrackBoy, Resonator and other ports, read the target repo's rules and adapt its own build paths. Keep each plugin's identity and DSP intact.

## 1. Capture the released behaviour

Record the tag, UIDs, manufacturer, file names, channel counts, parameter IDs, indices, ranges, defaults and program order. Save both old native libraries outside the build tree. Benchmark the released DSP on the same computer with the same flags. Keep local binaries and commercial content out of Git.

Use the Akai SDK tag v1.2 at commit 0e1866d2bb7d7527b4a1bde532aa754516bd0544. Export MPC_SDK to its checkout. Pin that revision in CI too. Check docs/changelog.md, ui-design.md, desktop-gui.md, plugin-images.md, presets.md and building.md in that checkout. Modal and DrumSynth show SDK desktop layouts. Inspect the actual examples before assuming they all have a file bank.

Use the separate MIT-licensed [MPC host SDK v1.0](https://github.com/inmusic-software/mpc-sdk/tree/v1.0) at `0980ef41d3d19547b367a73c7c39dd8f3e40522c0` to check file discovery and host behaviour in MPC 3.11. Read its `AGENTS.md`, `features/code/plugins`, `features/code/plugin-ui` and `features/formats/ui-assets`. Use the Plugin Builder SDK for the C++ framework, build tools, `mpc-plugin-ui` skill and validators.

## 2. Build native first

Set sdk-version to the string 1.2 and increment the numeric release version in plugin.json. Keep the existing UID and architecture paths. Let build.py add desktop keys to the built manifest. For effects, knobs and shiftKnobs each take **three** zero-based mappings on MPC Sample.

Run the project's art generator, then build.py PROJECT --target native --no-presets. The native library and build/params.json feed preset and desktop generation. On a clean machine allow time for the SDK's private Zig environment and host_sim. Twenty also needs Python 3.10+, Pillow and clang++.

## 3. Update the screen generator

The SDK copies hand-authored skins/ verbatim. Rebuilding alone cannot enlarge its widgets. Keep the panel coordinates appropriate to the host. Twenty uses 1280 × 628 of artwork. Make labels at least 22 px and controls at least 48 × 48, including invisible targets. Match strip frame dimensions to bounds. Preserve duplicate overlay keys and nonzero jack alpha (4/255). Check raster legends by eye because the validator only sees JSON text.

For instruments, generate `soundsmode.png` (270 × 110, with the name in the artwork) and `trackedit.png` (64 × 64, round with transparent corners and a white right arrow). The builder stages them in `Plugin Skins/browser_images/`. MPC uses them on its touchscreen, including the screen of an attached hardware controller. Twenty FX uses the host's generic effect icon. MPC caches browser images until restart. [Browser images](https://github.com/inmusic-software/mpc-sdk/blob/v1.0/features/code/plugin-ui/docs/browser-images.md)

Use gui_builder.Layout for GUI-Popout.json. Group controls with Local tabs in a single root. At scale 0.5 use at least 32 design pixels for text. Add GUI-ProgramEdit.json for instruments only (718 design pixels high here). Ship all sized art beside the JSON. See tools/desktop.py.

### MPC 3.11 skin lookup

- Keep a single `Plugin Skins` folder per plugin. Its `<manufacturer> - VST - <name>` parent must match the binary's reported strings. MPC searches `Synths/` locations before `VST2 Plugins/`. Within a location it tries `Instruments/` or `Insert Effects/` first, then the full plugin folder name, then the bare name. An older skin can win and MPC uses the whole skin folder it finds first. [Skin locations](https://github.com/inmusic-software/mpc-sdk/blob/v1.0/features/code/plugin-ui/docs/skin-locations.md)
- Ship plain `TUI.json` and `Q-Links.json`. MPC resolves each independently. A missing map gets MPC's column-major default, while a map that fails to parse gives sequential assignments. If a plugin needs variants, check product name, family and Q-Link layout in that order, then the plain file. `MPC Live Mk II` is the Live II suffix. `8by1` matches both MPC XL and Force, so use `Force` for Force-only mappings. Keep the 0-based TUI function key/sub-tab indices aligned with the 1-based Q-Link tab numbers. Twenty and Twenty FX use the plain maps across hardware. [Host differences](https://github.com/inmusic-software/mpc-sdk/blob/v1.0/features/code/plugin-ui/docs/notes-on-the-plugin-sdk-reference.md) · [Hardware variants](https://github.com/inmusic-software/mpc-sdk/blob/v1.0/features/code/plugin-ui/docs/hardware-variants.md)
- Desktop uses plain files when no controller is attached. With a controller, the suffix takes priority over the base name, so a hardware-specific `GUI` can override a plain `GUI-Popout` or `GUI-ProgramEdit`. Twenty uses plain popouts for both plugins and a plain Program Edit panel for the instrument. Keep touch-only actions in `TUI.json`. The desktop fallback draws all touch tabs side by side at 0.57 scale. Keep the builder-generated `version.xml` beside `Plugin Skins/`. [Skin resolution](https://github.com/inmusic-software/mpc-sdk/blob/v1.0/features/code/plugin-ui/docs/skin-files.md)

## 4. Choose the preset model

Keep built-ins or convert the entire bank. Before removing addProgram, capture its plain values with host_sim describe or presets.py init --from-programs. Retain the startup sound. An empty SDK program list still presents one Default slot. Do not infer a loaded XPL's name from that slot.

For file banks generate `presets/presets.json` by stable parameter ID. Set `folder` to `Factory` to get `Presets/001-Factory-Name.xpl`. The filename sets the folder label. MPC can also read subdirectories, but a physical `Factory/` directory is unnecessary. Clean hyphens and illegal characters and check duplicate names. The Sounds browser's separate Factory bank tile appears when a desktop expansion bank is present. Standalone lists the presets without an expansion-bank tile. [Host preset lookup](https://github.com/inmusic-software/mpc-sdk/blob/v1.0/features/code/plugins/docs/host-behaviour.md#state-and-presets) · [Bank display](https://github.com/inmusic-software/mpc-sdk/blob/v1.0/features/formats/ui-assets/docs/images.md#plugin-preset-bank-image)

MPC sorts the complete filenames, loads the first XPL on instantiation, and its scrollable preset list stops at any gap in the numbers. Number expansion packs straight on from the last Factory preset with no gap, keeping the pack name as the folder (`NNN-<Pack>-<Preset>.xpl`). For Twenty, Factory uses `001`–`056`, so the first pack starts at `057`, and additional packs pass `--start` to carry on without a gap. Because numbers are contiguous, a future release that adds factory presets would collide with pack numbers; either append new factory presets after existing packs or renumber the packs. Keep the private sources and exports in `dist/`. For previous conversions starting at `001` or `100`/`101`, replace the old pack files when copying the new export. The builder generates portable `VST:<name>` identifiers for factory files. Presets saved by MPC can store an absolute library path and may require migration if a user relocates the plugin. The host SDK describes dedicated expansion bank directories for desktop. On standalone use the plugin's `Presets/` folder for converted banks, retaining a backup outside the plugin folder. [Host preset lookup](https://github.com/inmusic-software/mpc-sdk/blob/v1.0/features/code/plugins/docs/host-behaviour.md#state-and-presets) · [Desktop bank locations](https://github.com/inmusic-software/mpc-sdk/blob/v1.0/features/formats/ui-assets/docs/images.md#banks)

Twenty uses `gen_presets.py` and `xpl.py`, with `jack_frames.cpp` to derive badge frames before saving. Recomputing badges on restore broke the SDK's random-state round trip. Preserve saved host values.

MPC 3.11 stores a Plugin program's `state` and `programNumber` in projects and `.xpm` programs. An `.xpl` contains the state of one plugin. MPC selects the stored program number before restoring the project state. Test that sequence in a new instance and test the follow-up `effSetProgram` seen in older Sounds browsers. Compare full chunks, including custom routing data. Projects that saved only a program index cannot recall a removed bank. Back up projects and verify copies on hardware before a release. [Plugin program format](https://github.com/inmusic-software/mpc-sdk/blob/v1.0/features/formats/programs/docs/program-outline.md) · [Host restore order](https://github.com/inmusic-software/mpc-sdk/blob/v1.0/features/code/plugins/docs/host-behaviour.md#state-and-presets)

### Phase and Resonator

Both still scan JSON banks at instance creation. Back up user packs from `MPC Documents/Phase Banks/` or `MPC Documents/Resonator Banks/` and any plugin-local `Content/banks/` or `banks/` directories. Capture each plugin's factory programs in order before removing its `addProgram` calls. Use a separate offline converter per plugin to preserve the old defaults, ID-to-value mapping, shared `base` followed by `params`, category names and the loader's selection rules. For `candidates`, both loaders keep only explicitly picked entries when any are picked. For `presets`, they skip entries marked `pick: false`. Include single-preset files in the migration tests.

| Plugin | What to verify |
| --- | --- |
| Phase (`PHSE`) | 32 factory sounds. Read `bridge/PhaseBankLoader.h` and `tests/test_banks.cpp`. The loader also checks JSON in `MPC Documents/Plugin Presets/Instruments/Stampman3000 - VST - Phase`. It starts with registered parameter defaults, applies only automatable IDs and clamps to their plain ranges. |
| Resonator (`Rsn1`) | 20 sounds from `dsp/Presets.h`. Read `plugin/BankLoader.cpp` and `tests/fixtures/banks/`. The loader uses engine defaults, clamps values and rounds choices. |

Export a free factory bank and compare old and new chunks, using a synthetic legacy JSON pack to check the converter. When users merge several packs into `Presets/`, number them contiguously right after Factory with no gaps (passing `--start` for stacked packs), keeping the pack name as the folder (`NNN-<Pack>-<Preset>.xpl`). Match the old startup sound and test the 500 ms post-chunk behaviour before dropping either loader or its guard. With the file bank verified, remove the runtime scans and all `addProgram` calls. Keep paid sources and exports outside Git and the release archives.

## 5. Build and inspect

From Twenty's root with MPC_SDK and OPEN_MPC exported, run

```bash
./tools/build_all.sh
./tools/run_tests.sh
python3 tools/ci_release_check.py --repo stampman3000-jpg/twenty --license AGPL-3.0-or-later plugins/at20_mpc plugins/at20_fx
```

The full build uses SDK release defaults (Zig, no extra defines), both ARM targets and `--desktop --desktop-platforms macOS-arm64,macOS-intel64 --mac-sign none`. The builder can succeed after skipping a failed desktop target. Check the built manifest for all requested keys and run `validate.py PROJECT --strict` and `presets.py check PROJECT`. Regenerate every skin and bank before packaging. Run `preview_ui.py PROJECT --out docs/previews/NAME` and inspect every state, including image-only labels. Run `host_sim test` and `render`. The render command accepts screen names and choice labels. Extract the XPL's plain values first. Check finite output, peak, RMS and duration. Repeat CPU tests after the build has finished.

For legacy checks set TWENTY_LEGACY to a directory holding the old native libraries under their original filenames when running run_tests.sh. Check the upstream comparison and both host summaries actually ran.

## 6. Desktop testing and packaging

Keep **one complete SDK output folder per plugin** for the supported standalone and desktop targets. It has a shared `Plugin Skins/`, `Presets/` and descriptor. All binary paths are relative to the plugin folder, with no symlinks. MPC selects the library for the running application, so Rosetta uses `macOS-intel64` on Apple silicon. A `file` fallback does not fill in a missing desktop key if platform keys exist. [Platform selection](https://github.com/inmusic-software/mpc-sdk/blob/v1.0/features/code/plugins/docs/plugin-folder.md#choosing-the-library)

| Target | Manifest key |
| --- | --- |
| Standalone Gen1 ARMv7, including MPC Live II and MPC X SE | `file32` |
| Standalone Gen2 AArch64, including MPC Live III and MPC XL | `file64` |
| Native Apple silicon | `macOS-arm64` |
| Intel Mac or MPC running under Rosetta | `macOS-intel64` |

The host also defines `windows-intel64` and `windows-arm64`. MPC 3.11 on Windows on ARM uses the x64 application and selects `windows-intel64`. The Twenty pilot builds the two standalone and two Mac targets. [Platform selection](https://github.com/inmusic-software/mpc-sdk/blob/v1.0/features/code/plugins/docs/plugin-folder.md#choosing-the-library) · [Standalone architecture](https://github.com/inmusic-software/mpc-sdk/blob/v1.0/features/code/plugins/docs/installing-plugins.md#architecture)

Quit MPC 3.10.2 or newer. With the owner's installation approval, run from the project root

```bash
python3 "$MPC_SDK/tools/mpc_local.py" install plugins/at20_mpc
python3 "$MPC_SDK/tools/mpc_local.py" install plugins/at20_fx
```

The installer repairs unsigned local bundles using ad-hoc signing with Xcode Command Line Tools. Reopen MPC, load the instrument and insert, open each window, change tabs, check Program Edit for the instrument, load Factory sounds and reopen a copy of an old project. Distribution would need a Developer ID Application certificate and a notarytool credentials profile for --mac-sign and --notarize. Akai marks notarisation untested in 1.2.

The build runs the SDK packager with `--allow-unsigned-desktop` to include both Mac bundles in each combined `*-mpc.zip`. Catalogue archives include both Mac bundles alongside the matching standalone ARM library. Folder-only Gen1 and Gen2 archives carry their matching standalone library. Open MPC currently vendors Builder SDK 1.1. Its catalogue tools can validate the prebuilt portable payloads. Use the external pinned Builder SDK 1.2 to produce them and check the catalogue's pin before submitting.

Stage only the hardware binaries before `sdk_release.py` because it copies extra directories. Drop desktop library keys along with the bundles. For each architecture, use a folder-only direct zip and a separate catalogue zip with the Open MPC installer wrapper and `portable/` content. Both carry one binary and its matching key. Standalone ignores the desktop-only GUI skins in the shared artwork set. Check the browser images, `version.xml` and exact free factory set. Reject paid files, Finder metadata and shell scripts inside the plugin payload. Hash finished archives. Obtain approval before device access, installation, remote changes, push, tags, releases or PRs.
