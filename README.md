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
  - **`Stampman3000 - VST - Twenty FX`** (Effect, UID `TWFX`): live stereo insert effect routing track audio directly into the ESP, `EXT SIGNAL IN`, Korg35/OTA filters, and Vocoder, with 22 FX/Vocoder/Audio-In/Self-Playing presets (`Filter FX` at Program 0).
- **Three Faithful Vintage MS-20 Touchscreen Pages (`1280 × 628`):**
  1. **`SYNTH`** — Complete left-panel MS-20 synth faceplate, fluted dark rotary knobs, red `MG`/`EG1` LEDs, subtle VCA status display, and Main Volume.
  2. **`PATCH`** — Full 35-jack MS-20 patchbay preserving original socket positions & signal-flow block diagram, tap-to-patch with 6 AT20V cable colours & numbered route badges (`1`–`9`, `A`–`C`), compatible-target highlighting, integrated Direct Route Editor, Control Wheel, Momentary Switch, and complete bottom ESP section.
  3. **`EXT`** — Voice & Performance, Analogue/System, Stereo Delay, Plate Reverb, and Vocoder modules in matching matte-black MS-20 styling.

---

## What's New in 1.0.3

- **CPU regression fix:** Fixes the CPU regression from 1.0.2 on the MPC One. Voice parameters and layout are now cached per block and the ARM32 voice code spills fewer registers. Sound is bit-exact, and all parameters and presets are unchanged.

---

## What's New in 1.0.2

- **Expansion preset packs:** Drop `.json` expansion packs into `<drive>/MPC Documents/Twenty Banks/` (persistent — survives plugin updates) or `<plugin folder>/Content/banks/`. Packs are appended automatically after the 56 factory presets in Twenty's preset picker, sorted by category.
- **Safer poly/unison factory presets:** Multi-voice factory presets now default to `2×` oversampling and cap active voices (`voices × unison`) at 4 for smooth real-time playback on Gen1 MPC hardware. Mono 1-voice presets remain at `4×`, and `4×`/`8×` and 6–12 voices stay freely selectable on Page 3 (`EXT`).
- **Accurate `±12` dial scales:** VCO 2 `PITCH` (Page 1) and Vocoder `FORMANT` (Page 3) dial artwork now reads `-12 / -6 / 0 / +6 / +12` to match their actual ±12 semitone range.
- **Bit-exact CPU optimizations:** Silent-input ESP & upsampler skip on instrument tracks, shared per-subblock voice parameter hoisting, division-free `PlateReverb` delay taps & cached `StereoDelay` filter coefficients, lighter `setOversamplingRealtime` reset, and block-level parameter snapshots.
- **Sounds-tab tile & state guard:** Ships with the `270 × 110` MPC Sounds-tab tile (`Plugin Skins/browser_images/soundsmode.png`) and ignores an immediate host `effSetProgram` right after `effSetChunk` so loaded chunks are not overwritten.

---

## Installing Expansion Packs

Twenty supports third-party and user `.json` preset packs (either single-file pack JSONs or folders of AT20V preset JSONs) with zero path-fitting across Gen1, Gen2, SD, NVMe, and Force:

1. Copy the pack `.json` file (or folder) into the persistent user expansion folder on the same drive where Twenty is installed:
   - **`<drive>/MPC Documents/Twenty Banks/`** *(recommended — survives Twenty plugin updates)*
   - Alternatively, `<plugin folder>/Content/banks/` is also scanned (note: replacing the plugin folder during an update overwrites `Content/banks/`).
2. **Reload the plugin** (or restart the MPC / remove and re-insert Twenty on a track) after adding or removing packs. VST2 hosts read the program list when the plugin instance is created, so new expansion presets appear immediately after the 56 factory presets on the next load.

---

## Install

On **MPC OS 3.10.1 or later**, turn on **Enable Enhancements** and **External Plugin Support** under **Preferences → Enhancements**. You can install either plugin through the [OpenMPC Plugin Manager](https://open-mpc.github.io/install.html). [Twenty catalogue page](https://open-mpc.github.io/p/twenty.html) · [Twenty FX catalogue page](https://open-mpc.github.io/p/twenty-fx.html)

For the **1.0.3** release, pick the archive for your MPC from [GitHub Releases](https://github.com/stampman3000-jpg/twenty/releases/tag/v1.0.3).

- **Gen1** uses `Twenty-1.0.3-mpc-armv7.zip` or `Twenty-FX-1.0.3-mpc-armv7.zip`.
- **Gen2** uses `Twenty-1.0.3-mpc-aarch64.zip` or `Twenty-FX-1.0.3-mpc-aarch64.zip`.

Unzip and copy the whole `Stampman3000 - VST - Twenty` or `Stampman3000 - VST - Twenty FX` folder from `portable/` into `VST2 Plugins` at the root of your drive. Open Twenty as an external instrument or add Twenty FX as an insert.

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

Version **1.0.3** keeps the exact same 182 parameters, parameter IDs, parameter order, and plugin UIDs (`TWNT` / `TWFX`) as **1.0.0**, **1.0.1** and **1.0.2**, so existing presets, saved projects, and automation remain 100% compatible:

- **4-voice / `2×` poly preset change:** Applies **only** when loading a factory poly/unison preset fresh. Saved MPC projects store the full parameter state chunk (`effGetChunk`/`effSetChunk`), so a saved project using 6–12 voices or `4×`/`8×` oversampling restores its exact saved settings unchanged.
- **`±12` dial labels:** Artwork-only update — VCO 2 `PITCH` and Vocoder `FORMANT` already operated over ±12 semitones in 1.0.0/1.0.1, so saved projects and automation sound bit-for-bit identical.

---

## Building & Testing

Clone with the Audio Tools submodule (pinned at `b30b959`). Comparison tests and preset generation read it from `third_party/audio_tools`.

```bash
git clone --recurse-submodules https://github.com/stampman3000-jpg/twenty.git
```

Set `MPC_SDK` to a checkout of the Akai MPC Plugin Builder SDK, then:

```bash
# Build artwork, skins, native + ARM32 + ARM64 binaries, validate & package ZIPs
chmod +x tools/build_all.sh tools/run_tests.sh
./tools/build_all.sh

# Run DSP validation, upstream bit-exact comparison, CPU benchmark & host_sim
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
