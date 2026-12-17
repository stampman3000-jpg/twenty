# Changelog

## 1.1.0 — unreleased

- Build with SDK 1.2 for both MPC generations and unsigned macOS testing. Enlarge patch controls and labels, add the instrument Track Edit icon, desktop layouts and FX knob mappings.
- Replace built-in programs and runtime JSON scanning with Factory XPL files and an offline instrument bank converter. Preserve parameter order, state and DSP. Back up JSON expansions before updating.
- Check the shared build folder and hardware-only archives against MPC 3.11's host rules. Number converted expansions after Factory so adding a pack preserves the startup sound.
- Include both Mac bundles in catalogue and combined SDK ZIPs. Convert legacy banks roots, single pack folders and JSON files with their own pack names.
- Expansion banks are `.xpl` files dropped into the plugin `Presets/` folder (`tools/bank_to_xpl`, numbered after Factory). `MPC Documents/Twenty Banks` is no longer read. A catalogue upgrade replaces Factory `.xpl` files and keeps other presets in that folder.

All notable changes to **Twenty** (`TWNT`) and **Twenty FX** (`TWFX`) are documented here.

## 1.0.3 — 2026-12-15

- **Fixes the CPU regression from 1.0.2 on the MPC One; bit-exact sound, all parameters and presets unchanged.**
  - Cache the per-voice block parameters (`VoiceBlockParams`) and voice layout (`applyVoiceLayout`) instead of recomputing them every sub-block.
  - Cut the ARM32 register spills in `Voice::process`, specialise the `Ms20Filter` path and couple the stereo `Decimator`.
  - Verified bit-exact against the 1.0.2 output on all 56 factory presets, and the DSP validation and upstream comparison tests pass.
- **Compatibility:** Same 182 parameters, parameter order and UIDs (`TWNT` / `TWFX`) as 1.0.0 to 1.0.2. Saved projects and automation are unaffected.

## 1.0.2 — 2026-12-09

- **Expansion preset pack support (`bridge/AT20BankLoader.h`):** Automatically loads `.json` expansion packs from `<drive>/MPC Documents/Twenty Banks/` (persistent across plugin updates) and `<plugin folder>/Content/banks/`, appending them after the 56 factory presets sorted by category (`Bass: ...`, `Lead: ...`, `Pad: ...`). Reload the plugin after adding or removing packs.
- **Poly/unison factory preset CPU safety:** Multi-voice factory presets now default to `2×` oversampling and cap active voices (`voices × unison`) at 4 for smooth real-time playback on Gen1 MPC hardware. Mono 1-voice presets stay at `4×`, and `4×`/`8×` and 6–12 voices remain freely selectable on Page 3 (`EXT`).
- **Accurate `±12` dial labels:** VCO 2 `PITCH` (Page 1) and Vocoder `FORMANT` (Page 3) dials now read `-12 / -6 / 0 / +6 / +12` to match their actual ±12 semitone range (artwork-only change).
- **Bit-exact CPU optimizations:**
  - Skip the 95-tap ESP `Interpolator` and per-voice `esp.processSample()` on silent instrument inputs (draining the FIR tail cleanly after audio stops).
  - Hoist shared per-subblock voice parameter derivations (`VoiceBlockParams`) out of `Voice::process()` into `Engine::render()`.
  - Remove per-sample integer modulo (`% N`) from `PlateReverb` delay taps, hoist `preDelay`, and cache `StereoDelay` filter coefficients.
  - Precompute oversampled-rate constants once in `setOversamplingRealtime()` and reset only the newly active oversampler.
  - Snapshot block parameters once per block and cache `dbToGain()` in `AT20Plugin.h`.
- **MPC Sounds-tab tile & state guard:** Ships `Plugin Skins/browser_images/soundsmode.png` (`270 × 110`) for MPC **Sounds → Instruments**, and guards against an immediate host `effSetProgram` right after `effSetChunk`.
- **Compatibility:** Keeps the exact 182 parameters, parameter order, and UIDs (`TWNT` / `TWFX`) from 1.0.0 and 1.0.1. Saved projects and automation are unaffected (saved projects restore their stored state chunk verbatim, including any 6–12 voice or `4×`/`8×` settings).

## 1.0.1 — 2026-12-01

- Grouped Twenty and Twenty FX Q-Link banks by column for four-knob MPC hardware (MPC One / Live / Key 37) and MPC X.
- Added automated Q-Link map validation (`tests/test_qlinks.py`) and GitHub Actions CI.

## 1.0.0 — 2026-11-20

- Initial public release of **Twenty** (`TWNT`) and **Twenty FX** (`TWFX`) for 32-bit (ARMv7) and 64-bit (AArch64) standalone MPCs, ported from Audio Tools AT20V (`b30b959`).
