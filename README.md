# Twenty & Twenty FX

Patch a 35-jack MS-20-style synth on the MPC, or run a track through the same filters, ESP and vocoder with Twenty FX.

[![MPC Plugins](https://mpcplugins.github.io/badge/twenty.svg)](https://thediskking.com/plugins/twenty/)
[![MPC Plugins](https://mpcplugins.github.io/badge/twenty-fx.svg)](https://thediskking.com/plugins/twenty-fx/)
[![CI](https://github.com/stampman3000-jpg/twenty/actions/workflows/ci.yml/badge.svg)](https://github.com/stampman3000-jpg/twenty/actions/workflows/ci.yml)

![Twenty](screenshots/twenty.png)
![Twenty FX](screenshots/twenty-fx.png)

Twenty is the instrument. Twenty FX puts the patchbay on an audio, drum or submix track so you can patch the track audio itself.

---

## Highlights

- **Authentic AT20V DSP Engine (`>100 dB` SNR reference parity across all circuits):**
  - Dual PolyBLEP/PolyBLAMP oscillators (`VCO 1` Triangle/Saw/PWM/Noise, `VCO 2` Saw/Square/Narrow Pulse/XOR Ring Mod)
  - Both early **Korg35 (Rev 1)** and later **LM13600 OTA (Rev 2)** 6 dB/oct HPF and 12 dB/oct LPF nonlinear TPT Sallen-Key filters with implicit Newton solver, asymmetric signal-dependent cutoff shift, mixer-driven saturation, and accurate self-oscillation
  - RC-curve **EG1** (Delay/Attack/Release) and **EG2** (Hold/Attack/Decay/Sustain/Release), morphing **MG** with host tempo sync (11 divisions), **Sample & Hold**, **Modulation VCA**, White & Pink noise, Hz/V linear portamento
  - Full **External Signal Processor (ESP)** with preamp, 12 dB/oct bandpass filter, YIN pitch-to-CV (Hz/V) tracker, envelope follower, and Schmitt S-trig extractor
  - **Polyphony** (Mono, 2, 4, 6, 8, 12 voices), **Unison** (1–4) with detune & stereo spread, **Analog Drift**, **2× / 4× / 8×** Kaiser half-band oversampling (default `4×`, zero-allocation live switching)
  - **Vocoder** (8/12/16/20 4-pole TPT bands with formant shift, Q, sibilance, attack/release), tempo-synced ping-pong **Stereo Delay**, and Dattorro **Plate Reverb**
- **Two Standalone MPC Plugins (ARM32 + ARM64):**
  - **`Stampman3000 - VST - Twenty`** (Instrument, UID `TWNT`): full MIDI synth with all 56 factory presets (`Init (Normal)` + all 55 AT20V presets) and selectable `Ext Audio` source (`Audio In`, `Synth Self`, `Noise`) for self-modulating ESP/Vocoder patches.
  - **`Stampman3000 - VST - Twenty FX`** (Effect, UID `TWFX`): live stereo insert effect routing track audio directly into the ESP, `EXT SIGNAL IN`, Korg35/OTA filters, and Vocoder, with 22 FX/Vocoder/Audio-In/Self-Playing presets (`Filter FX` by default).
- **Three Faithful Vintage MS-20 Touchscreen Pages (`1280 × 628`):**
  1. **`SYNTH`** — Complete left-panel MS-20 synth faceplate, fluted dark rotary knobs, red `MG`/`EG1` LEDs, subtle VCA status display, and Main Volume.
  2. **`PATCH`** — Full 35-jack MS-20 patchbay preserving original socket positions & signal-flow block diagram, tap-to-patch with 6 AT20V cable colours & numbered route badges (`1`–`9`, `A`–`C`), compatible-target highlighting, integrated Direct Route Editor, Control Wheel, Momentary Switch, and complete bottom ESP section.
  3. **`EXT`** — Voice & Performance, Analogue/System, Stereo Delay, Plate Reverb, and Vocoder modules in matching matte-black MS-20 styling.

---

## 1.1.0 · Local test build

SDK 1.2 brings larger touch targets, a Track Edit icon for Twenty and macOS windows for both plugins in MPC 3.10.2+. Twenty also has a Program Edit panel. The FX controls on MPC Sample map to LP cutoff, LP peak and HP cutoff. Shift selects HP peak, delay mix and reverb mix.

### Factory and expansion sounds

MPC reads 56 instrument sounds and 22 effects from each plugin's `Presets/` folder. `Factory` is the folder label in the XPL filenames. In Sounds mode, MPC 3.11 shows a separate Factory bank tile when a desktop expansion bank is present. The first presets are Init (Normal) and Filter FX. To bring a Twenty JSON pack forward, back up the original and convert it after building. Point the converter at the banks root, one pack folder, or one JSON pack file.

```bash
python3 tools/xpl.py "/path/to/MPC Documents/Twenty Banks" --out dist
python3 tools/xpl.py "/path/to/MPC Documents/Twenty Banks/My Bank" --out dist
python3 tools/xpl.py "/path/to/My Bank.json" --out dist
```

The converter uses the folder or filename of each pack. A root named `Twenty Banks` or `banks` is detected automatically. Pass `--banks-root` for a custom root. Copy the resulting `.xpl` files from each pack directory under `dist/` into Twenty's `Presets/` alongside the factory files. The converter numbers the pack after Factory so MPC still starts with Init. Replace the earlier pack files if you already copied an export starting at `001`. Keep a backup outside the plugin folder and restore the pack after replacing it. The converter handles Twenty parameter packs. Individual upstream AT20V knob/settings files use the factory generator. See [the migration guide](docs/SDK-1.2-MIGRATION.md#4-choose-the-preset-model) for desktop expansion bank locations.

## Install

On **MPC OS 3.10.1 or later**, turn on **Enable Enhancements** and **External Plugin Support** under **Preferences → Enhancements**. You can install either plugin through the [OpenMPC Plugin Manager](https://open-mpc.github.io/install.html). [Twenty catalogue page](https://open-mpc.github.io/p/twenty.html) · [Twenty FX catalogue page](https://open-mpc.github.io/p/twenty-fx.html)

For **1.1.0** use the local catalogue builds below. Public downloads remain at [GitHub Releases](https://github.com/stampman3000-jpg/twenty/releases).

- **Gen1 (armv7)**, including MPC Live II and X SE, uses `Twenty-1.1.0-mpc-armv7.zip` or `Twenty-FX-1.1.0-mpc-armv7.zip`.
- **Gen2 (aarch64)**, including MPC Live III and XL, uses `Twenty-1.1.0-mpc-aarch64.zip` or `Twenty-FX-1.1.0-mpc-aarch64.zip`.

Unzip and copy the whole `Stampman3000 - VST - Twenty` or `Stampman3000 - VST - Twenty FX` folder from `portable/` into `VST2 Plugins` at the root of your drive. Open Twenty as an external instrument or add Twenty FX as an insert.

## Mac desktop (advanced)

Use MPC Desktop 3.10.2 or later. The 1.1.0 catalogue ZIPs carry both Mac bundles under `portable/`. You can also use either combined SDK ZIP. Copy the plugin folder into `MPC 3/VST2 Plugins` inside your Documents folder. The Apple silicon binaries have linker-generated ad-hoc signatures. The Intel binaries are unsigned. These builds have no Developer ID or notarization.

If macOS blocks the downloaded plugin, remove quarantine in Terminal for plugins you trust:

```sh
xattr -dr com.apple.quarantine "<your Documents folder>/MPC 3/VST2 Plugins/Stampman3000 - VST - Twenty"
xattr -dr com.apple.quarantine "<your Documents folder>/MPC 3/VST2 Plugins/Stampman3000 - VST - Twenty FX"
```

Then choose **Tools > Rescan 'External' Plugins** or restart MPC Desktop.

## Compatibility

Twenty **1.0.3** was tested on a Gen1 **MPC One running MPC OS 3.10.1**. Both plugins have Gen1 and Gen2 builds. The test log covers the Twenty instrument on Gen1. [Hardware test log](tested.json)

---

## Q-Links

On the MPC One, the Q-Link button cycles four columns. The four knobs, left to right, follow the controls listed for each bank below. On the MPC X, the same banks are the four columns of knobs, read top to bottom.

### Program Mode — Twenty

1. **Filter** — LPF Cutoff, LPF Peak, HPF Cutoff, HPF Peak
2. **Envelope** — EG2 Attack, EG2 Decay, EG2 Sustain, EG2 Release
3. **Oscillators** — VCO1 Level, VCO2 Level, VCO2 Pitch, VCO1 Pulse Width
4. **Mod / FX** — MG Frequency, Delay Mix, Reverb Mix, Main Volume

### Program Mode — Twenty FX

1. **Filter** — LPF Cutoff, LPF Peak, HPF Cutoff, HPF Peak
2. **External Signal Processor** — ESP Level, Low Cut, High Cut, Threshold
3. **Delay** — On, Time, Feedback, Mix
4. **Reverb** — On, Size, Damping, Mix

**Screen Mode** follows the current SYNTH, PATCH, or EXT sub-tab. Tap Connect, Unpatch, and Clear All on PATCH and adjust Delay Tone on the EXT touch panel.

Version **1.1.0** preserves TWNT, TWFX and all 182 parameter IDs and indices. Old full-state chunks restore edited sounds and cables in native tests. A host saving only a program number cannot restore that selection. Back up projects before testing on MPC.

## Building & Testing

Clone with the Audio Tools submodule (pinned at `b30b959`). Comparison tests and preset generation read it from `third_party/audio_tools`.

```bash
git clone --recurse-submodules https://github.com/stampman3000-jpg/twenty.git
```

Set `MPC_SDK` to the Akai MPC Plugin Builder SDK v1.2 checkout. Install Python 3.10+, Pillow and clang++. See the [migration guide](docs/SDK-1.2-MIGRATION.md) for build flags, catalogue packaging and local macOS installation.

```bash
# Build artwork, skins, native + ARM32 + ARM64 binaries, validate & package ZIPs
chmod +x tools/build_all.sh tools/run_tests.sh
./tools/build_all.sh

# Run DSP validation, upstream reference comparison, CPU benchmark & host_sim
./tools/run_tests.sh
```

See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for the complete module map and MPC host notes, and [docs/VALIDATION.md](docs/VALIDATION.md) for reference comparison results, CPU benchmarks, and MPC One polyphony recommendations.

---

## Performance Notes (Original MPC One — ARMv7 Cortex-A17)

- **Default quality (`4×` oversampling):** Mono uses ~7–14% of one core, **Poly 2 uses ~19%**, and **Poly 4 + Delay + Reverb uses ~37–40%** (53% with all 4 voices self-oscillating) — comfortably playable in real time on Gen1 MPC One!
- **Explicit `2×` oversampling (Page 3 `EXT` → `OVERSAMP`):** Cuts DSP load in half again (**Poly 2 ~11%**, **Poly 4 + Delay + Reverb ~20–23%**, **Poly 4 × Unison 2 = 8 voices ~40%**) when you want maximum headroom inside a busy multi-track MPC project.
- **`8×` oversampling** and **Poly 6–12** remain explicitly selectable on Page 3 (`EXT`) and are never silently downgraded.

## Credits

Audio Tools wrote the AT20V synthesis engine and its factory sounds. Stampman3000 did the MPC port, touch patchbay and skins. Twenty and Twenty FX are distributed under **AGPL-3.0-or-later**. [Audio Tools AT20V](https://github.com/palmereta/audio_tools) · [Licence](LICENSE) · [Attribution](NOTICE.md)

If this saves you time, you can [buy me a coffee](https://paypal.me/johnnybarter1).

## More from Stampman3000

- **Instruments** — [Phase](https://github.com/stampman3000-jpg/phase) ([catalogue](https://open-mpc.github.io/p/phase.html)), [OP3000](https://github.com/stampman3000-jpg/op3000) ([catalogue](https://open-mpc.github.io/p/op3000.html)), [Sidboy](https://github.com/stampman3000-jpg/sidboy) ([catalogue](https://open-mpc.github.io/p/sidboy.html)), [Resonator](https://github.com/stampman3000-jpg/mpc-resonator) ([catalogue](https://open-mpc.github.io/p/resonator.html))
- **Effects and recording** — [Voxman](https://github.com/stampman3000-jpg/voxman) ([catalogue](https://open-mpc.github.io/p/voxman.html)), [Voxboy](https://github.com/stampman3000-jpg/voxman) ([catalogue](https://open-mpc.github.io/p/voxboy.html)), [Tributary](https://github.com/stampman3000-jpg/mpc-tributary) ([catalogue](https://open-mpc.github.io/p/tributary.html)), [Stream](https://github.com/stampman3000-jpg/mpc-stream) ([catalogue](https://open-mpc.github.io/p/stream.html)), [Recorder](https://github.com/stampman3000-jpg/mpc-recorder) ([catalogue](https://open-mpc.github.io/p/recorder.html))
- **Sequencing and clips** — [TrackBoy](https://github.com/stampman3000-jpg/trackboy) ([catalogue](https://open-mpc.github.io/p/trackboy.html)), [Groover](https://github.com/stampman3000-jpg/groover) ([catalogue](https://open-mpc.github.io/p/groover.html)), [MPC Clip Bridge](https://github.com/stampman3000-jpg/mpc-clip-bridge) ([catalogue](https://open-mpc.github.io/p/clip-bridge.html))
