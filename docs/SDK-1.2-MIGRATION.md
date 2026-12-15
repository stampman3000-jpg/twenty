# Migrating an MPC plugin to SDK 1.2

Twenty and Twenty FX are the pilot. For OP3000, Phase, SidBoy, TrackBoy, Resonator and other ports, read the target repo's rules and adapt its own build paths. Keep each plugin's identity and DSP intact.

## 1. Capture the released behaviour

Record the tag, UIDs, manufacturer, file names, channel counts, parameter IDs, indices, ranges, defaults and program order. Save both old native libraries outside the build tree. Benchmark the released DSP on the same computer with the same flags. Keep local binaries and commercial content out of Git.

Use the Akai SDK tag v1.2 at commit 0e1866d2bb7d7527b4a1bde532aa754516bd0544. Export MPC_SDK to its checkout. Pin that revision in CI too. Check docs/changelog.md, ui-design.md, desktop-gui.md, plugin-images.md, presets.md and building.md in that checkout. Modal and DrumSynth show SDK desktop layouts. Inspect the actual examples before assuming they all have a file bank.

## 2. Build native first

Set sdk-version to the string 1.2 and increment the numeric release version in plugin.json. Keep the existing UID and architecture paths. Let build.py add desktop keys to the built manifest. For effects, knobs and shiftKnobs each take **three** zero-based mappings on MPC Sample.

Run the project's art generator, then build.py PROJECT --target native --no-presets. The native library and build/params.json feed preset and desktop generation. On a clean machine allow time for the SDK's private Zig environment and host_sim. Twenty also needs Python 3.10+, Pillow and clang++.

## 3. Update the screen generator

The SDK copies hand-authored skins/ verbatim. Rebuilding alone cannot enlarge its widgets. Keep the panel coordinates appropriate to the host. Twenty uses 1280 × 628 of artwork. Make labels at least 22 px and controls at least 48 × 48, including invisible targets. Match strip frame dimensions to bounds. Preserve duplicate overlay keys and nonzero jack alpha (4/255). Check raster legends by eye because the validator only sees JSON text.

For instruments generate skins/browser_images/soundsmode.png at 270 × 110 and trackedit.png at 64 × 64. Use skin_art.track_edit_icon with a coloured rim and white arrow. The SDK copies both to Plugin Skins/browser_images. Effects have no browser tile and trigger a warning if supplied one.

Use gui_builder.Layout for GUI-Popout.json. Group controls with Local tabs in a single root. At scale 0.5 use at least 32 design pixels for text. Add GUI-ProgramEdit.json for instruments only (718 design pixels high here). Ship all sized art beside the JSON. See tools/desktop.py.

## 4. Choose the preset model

Keep built-ins or convert the entire bank. Before removing addProgram, capture its plain values with host_sim describe or presets.py init --from-programs. Retain the startup sound. An empty SDK program list still presents one Default slot. Do not infer a loaded XPL's name from that slot.

For file banks generate presets/presets.json by stable parameter ID. Put Factory in the folder field. The SDK writes flat Presets/001-Factory-Name.xpl files and MPC interprets the separators. Clean hyphens and illegal characters and check duplicate names. Keep the free source separate from paid conversion. Twenty uses gen_presets.py and xpl.py, with jack_frames.cpp to derive badge frames before saving. Recomputing badges on restore broke the SDK's random-state round trip. Preserve the host values instead.

Verify the old effGetChunk state in the new plugin, including custom routing data, then send the old program number and compare. An index alone cannot recall a removed bank. Back up projects and verify copies on hardware before general release.

## 5. Build and inspect

From Twenty's root with MPC_SDK and OPEN_MPC exported, run

```bash
./tools/build_all.sh
./tools/run_tests.sh
python3 tools/ci_release_check.py --repo stampman3000-jpg/twenty --license AGPL-3.0-or-later plugins/at20_mpc plugins/at20_fx
```

The full build uses SDK release defaults (Zig, no extra defines), both ARM targets and --desktop --desktop-platforms macOS-arm64,macOS-intel64 --mac-sign none. Regenerate every skin and bank before packaging. Run preview_ui.py PROJECT --out docs/previews/NAME and inspect every state, including image-only labels. Run host_sim test and render. The render command accepts screen names and choice labels. Extract the XPL's plain values first. Check finite output, peak, RMS and duration. Repeat CPU tests after the build has finished.

For legacy checks set TWENTY_LEGACY to a directory holding the old native libraries under their original filenames when running run_tests.sh. Check the upstream comparison and both host summaries actually ran.

## 6. Desktop testing and packaging

Quit MPC 3.10.2 or newer. With the owner's installation approval, run from the project root

```bash
python3 "$MPC_SDK/tools/mpc_local.py" install plugins/at20_mpc
python3 "$MPC_SDK/tools/mpc_local.py" install plugins/at20_fx
```

The installer repairs unsigned local bundles using ad-hoc signing with Xcode Command Line Tools. Reopen MPC, load the instrument and insert, open each window, change tabs, check Program Edit for the instrument, load Factory sounds and reopen a copy of an old project. Distribution would need a Developer ID Application certificate and a notarytool credentials profile for --mac-sign and --notarize. Akai marks notarisation untested in 1.2.

The SDK packager omits these unsigned Mac targets. Keep the build folders for testing. Open MPC currently vendors SDK 1.1. Use the external pinned SDK for generation and compilation. Its catalogue tools can validate prebuilt portable payloads but a rebuild using only the vendored SDK cannot reproduce this workflow. Check the catalogue's SDK pin before submitting.

Stage only hardware files before sdk_release.py because it copies extra directories. Catalogue archives retain the installer wrapper and portable/ tree. Use separate folder-only Gen1 and Gen2 zips for direct installs. Verify one matching binary and manifest key, images, version.xml and the exact factory set. Reject paid files, metadata litter and shell scripts inside the plugin payload. Hash finished archives. Obtain approval before device access, installation, remote changes, push, tags, releases or PRs.
