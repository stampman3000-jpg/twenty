#pragma once
// Motor del AT20V: una voz es un MS-20 entero (todos los módulos + la patchera). El modo mono
// es el del instrumento original; el modo poli replica el MS-20 completo por voz.
//
// Convenciones eléctricas (docs/hardware-spec.md §2.1):
//   - Niveles: 1.0 = 5 V. Audio de los VCO ±1 (10 Vpp).
//   - Teclado y VCO CV IN en Hz/V (lineal): 1 V = 32,7 Hz en 8' (C1 = 1 V, C4 = 8 V). El
//     portamento actúa sobre esa tensión, así que el glissando se curva como en el original.
//   - FREQ y TOTAL a 1 V/oct; los CUTOFF FREQ a 2 oct/V.
//   - Disparos S-trig: salidas en +5 V en reposo que van a masa al activarse; entradas que se
//     activan al llevarlas a masa.
// Los cables se evalúan con una muestra de retardo (a 4x de sobremuestreo son 5 µs), lo que
// permite cualquier lazo de realimentación sin ordenar módulos.

#include "Common.h"
#include "Fx.h"
#include "Korg35.h"
#include "Modules.h"
#include "Oscillators.h"
#include "Oversampling.h"
#include "Layout.h"

#include <array>
#include <cstring>
#include <vector>

namespace dh {

using KnobId = layout::KnobId;
using JackId = layout::JackId;
constexpr int kNumKnobs = (int) KnobId::Count;
constexpr int kNumJacks = (int) JackId::Count;
constexpr int kMaxVoices = 12;
constexpr float kHzPerVolt = 32.7032f;       // C1

// Posiciones de perilla: continuas en 0..1 (dial 0..10 / 10); selectores 0..steps-1.
using KnobValues = std::array<float, kNumKnobs>;

// Para cada jack de entrada, el índice del jack de salida conectado o -1 (queda la normalización).
struct PatchState
{
    std::array<int8_t, kNumJacks> src;
    PatchState() { src.fill (-1); }
};

struct Settings
{
    int voices = 1;            // 1 = mono (MS-20)
    int priority = 1;          // 0 última, 1 aguda (MS-20), 2 grave
    bool retrigger = false;    // el MS-20 dispara una sola vez mientras haya teclas apretadas
    int filterRev = 1;         // 1 = Korg35 (original temprano y mini), 2 = LM13600
    float analog = 0.35f;      // deriva de afinación, dispersión entre voces y soplido
    float bendRange = 2.0f;    // semitonos (el MS-20 no tiene pitch bend: es una comodidad)
    float wheel = 0.0f;        // rueda de control −1..+1 (sólo sale por su jack)
    bool momentary = false;    // pulsador momentáneo (sólo sale por su jack)
    float outputGain = 1.0f;
    int unison = 1;            // voces apiladas por nota
    float detuneCents = 12.0f; // desafinación total del unísono
    float spread = 0.6f;       // apertura estéreo (unísono y poli)
    bool mgSync = false;       // MG sincronizado al tempo del host (FREQUENCY elige la división)
    double bpm = 120.0, ppq = 0.0;
    bool playing = false;
};

// Etapas posteriores (vocoder, delay, reverb): no son del MS-20.
struct FxSettings
{
    bool vocOn = false; int vocBands = 16; float vocShift = 0, vocQ = 0.5f, vocAttack = 0.005f, vocRelease = 0.06f;
    float vocHiss = 0.4f, vocMix = 1.0f, vocInGain = 1.0f;
    bool dlyOn = false; float dlyBeats = 0.75f, dlyFeedback = 0.35f, dlyTone = 0.6f, dlyMix = 0.25f;
    bool revOn = false; float revSize = 0.6f, revDamp = 0.4f, revMix = 0.25f;
};

// Disparo del bus de teclado registrado por la voz (para MIDI OUT "Patch").
struct TrigEvent { int pos; bool on; float hz; };

// ───────────── Calibración: perilla (0..1) → magnitud física ─────────────
namespace cal {
inline float expRange (float t, float lo, float hi) { return lo * std::pow (hi / lo, clampf (t, 0.0f, 1.0f)); }
// Tiempos: manual de servicio, hasta 10 s (hold 20 s). Ley cúbica (pote de audio): con ella las
// cartas de fábrica dan tiempos creíbles (DECAY 2 ≈ 80 ms en el Synthe Bass, ATTACK 1,5 ≈ 35 ms
// en el Violin). La ley exacta del original no está medida (spec §3.4).
inline float cubic (float t, float lo, float hi) { t = clampf (t, 0.0f, 1.0f); return lo + (hi - lo) * t * t * t; }
inline float attack (float t)  { return cubic (t, 0.0008f, 10.0f); }
inline float decay (float t)   { return cubic (t, 0.002f, 10.0f); }
inline float delay (float t)   { return t < 0.005f ? 0.0f : cubic (t, 0.0f, 10.0f); }
inline float hold (float t)    { return t < 0.005f ? 0.0f : cubic (t, 0.0f, 20.0f); }
// MG: 0,1 Hz abajo; ley cuadrática para que 4–5 caiga en 4–6 Hz (vibrato de las cartas).
inline float mgHz (float t)    { t = clampf (t, 0.0f, 1.0f); return 0.1f + 25.0f * t * t; }
inline float portamento (float t) { return t < 0.01f ? 0.0f : expRange (t, 0.002f, 2.0f); }
// Corte: ajuste log por 50 Hz @0, 500 Hz @5 (calibración de fábrica), 15 kHz @10.
inline float cutoffOct (float t)
{
    const float k = clampf (t, 0.0f, 1.0f) * 10.0f - 5.0f;
    return std::log2 (500.0f) + 0.823f * k + 0.0318f * k * k;
}
inline float peakK (float t)   { return 2.3f * std::pow (clampf (t, 0.0f, 1.0f), 1.15f); }
inline float level (float t)   { return std::pow (t, 1.4f); }
inline float volume (float t)  { return 2.0f * t * t; }
inline float fmDepth (float t)  { return 5.0f * t * t; }     // 1 V/oct → 5 oct por unidad a fondo
inline float cutDepth (float t) { return 10.0f * t * t; }    // 2 oct/V → 10 oct por unidad a fondo
inline float vco2PitchOct (float t) { return (t - 0.5f) * 2.0f; }       // ±1 octava
inline float masterTuneOct (float t) { return (t - 0.5f) * (2.0f / 12.0f); } // ±100 cents
inline float espGain (float t) { return expRange (t, 0.1f, 20.0f); }   // nivel de línea → ±2 (10 V) con PEAK al límite
inline float espLowCut (float t)  { return expRange (t, 50.0f, 2500.0f); }
inline float espHighCut (float t) { return expRange (t, 100.0f, 5000.0f); }
// Divisiones de tempo (en negras) para el MG sincronizado y el delay.
constexpr int kNumDivs = 11;
constexpr float syncBeatsTable[kNumDivs] = { 16.0f, 8.0f, 4.0f, 2.0f, 1.0f, 2.0f / 3.0f, 0.5f, 1.0f / 3.0f, 0.25f, 1.0f / 6.0f, 0.125f };
inline const char* syncName (int i)
{
    static const char* n[kNumDivs] = { "4 bars", "2 bars", "1 bar", "1/2", "1/4", "1/4 T", "1/8", "1/8 T", "1/16", "1/16 T", "1/32" };
    return n[std::max (0, std::min (kNumDivs - 1, i))];
}
inline int syncIndex (float t) { return std::max (0, std::min (kNumDivs - 1, (int) std::lround (t * (kNumDivs - 1)))); }
constexpr float scale1Oct[4] = { -2.0f, -1.0f, 0.0f, 1.0f };   // 32' 16' 8' 4'
constexpr float scale2Oct[4] = { -1.0f, 0.0f, 1.0f, 2.0f };    // 16' 8' 4' 2'
} // namespace cal

// Shared per-subblock parameters derived once in Engine::render() instead of per active voice.
struct VoiceBlockParams
{
    int w1 = 0, w2 = 0;
    float pw = 0.0f;
    float lv1 = 0.0f, lv2 = 0.0f;
    float fmMg = 0.0f, fmEg = 0.0f;
    float hpBase = 0.0f, lpBase = 0.0f;
    float hpK = 0.0f, lpK = 0.0f;
    float hpMg = 0.0f, hpEg = 0.0f;
    float lpMg = 0.0f, lpEg = 0.0f;
    bool mgSyncPhaseValid = false;
    float mgSyncPhase = 0.0f;
    float mgSyncBeats = 1.0f;
    float e1d = 0.0f, e2h = 0.0f, e2s = 0.0f;
    float invFs = 0.0f;
    float e1AttC = 0.0f, e1RelC = 0.0f, e2AttC = 0.0f, e2DecC = 0.0f, e2RelC = 0.0f;
    float vol = 0.0f, portaCoef = 1.0f;
    float espG = 0.0f, espLo = 0.0f, espHi = 0.0f, espCv = 0.0f, espTh = 0.0f;
    float analog = 0.0f, hiss = 0.0f, nyq = 0.0f;
    bool pEspIn = false, pTotal = false, pFreq = false, pVco12 = false, pVco2 = false;
    bool pExtSig = false, pGainIn = false, pHpfCut = false, pLpfCut = false;
    bool pKTrig = false, pE1Trig = false;
    bool trackPitch = false, pinkPatched = false, shPatched = false, vcaPatched = false;
    bool anyPatched = false;
    float hpConstHz = 0.0f, lpConstHz = 0.0f;
    bool hpModActive = false, lpModActive = false, fmActive = false, ringNeeded = false;
    float mgPhaseInc = 0.0f, mgW = 0.5f, mgInvW = 2.0f, mgInv1mW = 2.0f;
    float cvScale1 = 0.0f, cvScale2 = 0.0f;

    static VoiceBlockParams compute (const KnobValues& kv, const PatchState& patch,
                                     const Settings& st, float bendSemis, float fs)
    {
        VoiceBlockParams bp;
        auto K = [&] (KnobId id) { return kv[(size_t) id]; };
        auto patched = [&] (JackId j) { return patch.src[(size_t) j] >= 0; };

        bp.w1 = (int) K (KnobId::vco1_wave);
        bp.w2 = (int) K (KnobId::vco2_wave);
        bp.pw = K (KnobId::vco1_pw);
        const float sc1 = cal::scale1Oct[std::min (3, (int) K (KnobId::vco1_scale))];
        const float sc2 = cal::scale2Oct[std::min (3, (int) K (KnobId::vco2_scale))];
        const float tune = cal::masterTuneOct (K (KnobId::master_tune)) + bendSemis / 12.0f;
        const float p2 = cal::vco2PitchOct (K (KnobId::vco2_pitch));
        bp.lv1 = cal::level (K (KnobId::vco1_level));
        bp.lv2 = cal::level (K (KnobId::vco2_level));
        bp.fmMg = cal::fmDepth (K (KnobId::fm_mg));
        bp.fmEg = cal::fmDepth (K (KnobId::fm_eg1));
        bp.hpBase = cal::cutoffOct (K (KnobId::hpf_cutoff));
        bp.lpBase = cal::cutoffOct (K (KnobId::lpf_cutoff));
        bp.hpK = cal::peakK (K (KnobId::hpf_peak));
        bp.lpK = cal::peakK (K (KnobId::lpf_peak));
        bp.hpMg = cal::cutDepth (K (KnobId::hpf_mod_mg));
        bp.hpEg = cal::cutDepth (K (KnobId::hpf_mod_eg2));
        bp.lpMg = cal::cutDepth (K (KnobId::lpf_mod_mg));
        bp.lpEg = cal::cutDepth (K (KnobId::lpf_mod_eg2));

        float mgHz = cal::mgHz (K (KnobId::mg_freq));
        if (st.mgSync)
        {
            const float beats = cal::syncBeatsTable[cal::syncIndex (K (KnobId::mg_freq))];
            bp.mgSyncBeats = beats;
            mgHz = (float) (st.bpm / 60.0) / beats;
            if (st.playing)
            {
                const double ph = st.ppq / beats;
                bp.mgSyncPhase = (float) (ph - std::floor (ph));
                bp.mgSyncPhaseValid = true;
            }
        }
        const float mgSym = K (KnobId::mg_wave);
        bp.e1d = cal::delay (K (KnobId::eg1_delay));
        const float e1a = cal::attack (K (KnobId::eg1_attack));
        const float e1r = cal::decay (K (KnobId::eg1_release));
        bp.e2h = cal::hold (K (KnobId::eg2_hold));
        const float e2a = cal::attack (K (KnobId::eg2_attack));
        const float e2d = cal::decay (K (KnobId::eg2_decay));
        bp.e2s = K (KnobId::eg2_sustain);
        const float e2r = cal::decay (K (KnobId::eg2_release));

        bp.invFs = 1.0f / fs;
        bp.e1AttC = RcStage::coef (e1a * 0.72f, fs);
        bp.e1RelC = RcStage::coef (e1r * 0.25f, fs);
        bp.e2AttC = RcStage::coef (e2a * 0.72f, fs);
        bp.e2DecC = RcStage::coef (e2d * 0.25f, fs);
        bp.e2RelC = RcStage::coef (e2r * 0.25f, fs);

        bp.vol = cal::volume (K (KnobId::volume));
        const float porta = cal::portamento (K (KnobId::portamento));
        bp.portaCoef = porta > 0.0f ? 1.0f - std::exp (-1.0f / (porta * fs)) : 1.0f;
        bp.espG = cal::espGain (K (KnobId::esp_level));
        bp.espLo = cal::espLowCut (K (KnobId::esp_lowcut));
        bp.espHi = cal::espHighCut (K (KnobId::esp_highcut));
        bp.espCv = K (KnobId::esp_cvadj);
        bp.espTh = K (KnobId::esp_thresh);
        bp.pEspIn = patched (JackId::esp_in);

        bp.analog = st.analog;
        bp.hiss = 0.0012f * bp.analog;
        const float scale1 = std::exp2 (sc1 + tune);
        const float scale2 = std::exp2 (sc2 + p2 + tune);
        bp.nyq = 0.45f * fs;

        bp.pTotal = patched (JackId::total_in);
        bp.pFreq = patched (JackId::freq_in);
        bp.pVco12 = patched (JackId::vco12_cv_in);
        bp.pVco2 = patched (JackId::vco2_cv_in);
        bp.pExtSig = patched (JackId::ext_sig_in);
        bp.pGainIn = patched (JackId::gain_in);
        bp.pHpfCut = patched (JackId::hpf_cut_in);
        bp.pLpfCut = patched (JackId::lpf_cut_in);
        for (int j = 0; j < kNumJacks; ++j)
        {
            const int s = patch.src[(size_t) j];
            if (s >= 0) bp.anyPatched = true;
            if (s == (int) JackId::esp_fv_out) bp.trackPitch = true;
            else if (s == (int) JackId::pink_out) bp.pinkPatched = true;
            else if (s == (int) JackId::sh_out) bp.shPatched = true;
            else if (s == (int) JackId::vca_out) bp.vcaPatched = true;
        }
        bp.pKTrig = patched (JackId::kbd_trig_in);
        bp.pE1Trig = patched (JackId::eg1_trig_in);
        bp.hpConstHz = fastExp2 (clampf (bp.hpBase, 3.0f, 16.0f));
        bp.lpConstHz = fastExp2 (clampf (bp.lpBase, 3.0f, 16.0f));
        bp.hpModActive = (bp.hpMg != 0.0f) || (bp.hpEg != 0.0f);
        bp.lpModActive = (bp.lpMg != 0.0f) || (bp.lpEg != 0.0f);
        bp.fmActive = (bp.fmMg != 0.0f) || (bp.fmEg != 0.0f);
        bp.ringNeeded = (bp.w2 == Vco2::Ring);
        bp.mgPhaseInc = mgHz * bp.invFs;
        bp.mgW = 1.0f / 81.0f + clampf (mgSym, 0.0f, 1.0f) * (79.0f / 81.0f);
        bp.mgInvW = 1.0f / bp.mgW;
        bp.mgInv1mW = 1.0f / (1.0f - bp.mgW);
        bp.cvScale1 = 5.0f * kHzPerVolt * scale1;
        bp.cvScale2 = 5.0f * kHzPerVolt * scale2;
        return bp;
    }
};

class Voice
{
public:
    void prepare (float osRate, uint32_t seed, int osFactor = 4)
    {
        fs = osRate;
        osDiv = std::max (1, osFactor);
        rng = Rng (seed);
        noise.rng = Rng (seed * 7919u + 13u);
        vco1.rng = Rng (seed * 104729u + 7u);
        esp.prepare (fs);
        dcOut.setCutoff (4.0f, fs);
        const float baseFs = fs / (float) osDiv;
        driftLp.setCutoff (0.3f, baseFs);
        driftLp2.setCutoff (0.23f, baseFs);
        driftCounter = 0;
        drift1Cur = drift2Cur = 0.0f;
        staticDetune1 = rng.bipolar(); staticDetune2 = rng.bipolar();
        mg.phase = rng.unipolar();
        vco1.core.phase = rng.unipolar(); vco2.core.phase = rng.unipolar();
        hpf.mode = Ms20Filter::Highpass; lpf.mode = Ms20Filter::Lowpass;
        hpf.reset(); lpf.reset();
        outs.fill (0.0f);
        outs[(size_t) JackId::kbd_trig_out] = 1.0f;
        outs[(size_t) JackId::esp_trig_out] = 1.0f;
        outs[(size_t) JackId::msw_out] = 1.0f;
        targetV = currentV = noteVolts (60);
    }

    void setOversamplingRate (float osRate, int osFactor, float dcR,
                              float espFvG, int espDec, float espAtt, float espRel)
    {
        fs = osRate;
        osDiv = std::max (1, osFactor);
        dcOut.r = dcR;
        dcOut.reset();
        esp.fvSmooth.G = espFvG;
        esp.decFactor = espDec;
        esp.attackCoef = espAtt;
        esp.releaseCoef = espRel;
        driftCounter = 0;
        drift1Cur = drift2Cur = 0.0f;
        hpf.reset();
        lpf.reset();
        hardStop();
    }

    static float noteVolts (int note)
    {
        return 440.0f * std::exp2 ((float) (note - 69) / 12.0f) / kHzPerVolt;
    }

    void noteOn (int note, bool retrig)
    {
        targetV = noteVolts (note);
        if (! active) currentV = targetV;
        gate = true;
        if (retrig) gateRetrig = true;
        active = true;
        lastNote = note;
    }
    void glideTo (int note) { targetV = noteVolts (note); lastNote = note; }
    void noteOff() { gate = false; }
    void hardStop() { gate = gateRetrig = pendingNoteOn = active = false; }     // corta en seco (prepare, NaN)
    bool isActive() const { return active; }
    bool gateOn() const { return gate; }
    int note() const { return lastNote; }

    // Procesa n muestras sobremuestreadas y las suma en out. espIn puede ser nullptr.
    void process (float* outL, float* outR, const float* espIn, int n, const KnobValues& kv, const PatchState& patch,
                  const Settings& st, float bendSemis)
    {
        const VoiceBlockParams bp = VoiceBlockParams::compute (kv, patch, st, bendSemis, fs);
        process (outL, outR, espIn, n, patch, st, bp);
    }

    void process (float* outL, float* outR, const float* espIn, int n, const PatchState& patch,
                  const Settings& st, const VoiceBlockParams& bp)
    {
        numEvents = 0;
        if (n <= 0) return;

        const int rev = st.filterRev;
        hpf.revision = lpf.revision = rev;
        if (bp.mgSyncPhaseValid) mg.phase = bp.mgSyncPhase;
        eg2.setHold (bp.e2h);

        const bool espIdle = (espIn == nullptr) && ! bp.pEspIn && esp.isQuiet();
        if (! espIdle) esp.setFilterCutoffs (bp.espLo, bp.espHi, fs);
        esp.trackPitch = bp.trackPitch;

        // Sub-block-constant jack outputs written once instead of per oversampled sample.
        outs[(size_t) JackId::kbd_trig_out] = gate ? 0.0f : 1.0f;
        outs[(size_t) JackId::wheel_out] = st.wheel;
        outs[(size_t) JackId::msw_out] = st.momentary ? 0.0f : 1.0f;

        const bool hpZeroK = (bp.hpK <= 1e-6f);
        const bool lpZeroK = (bp.lpK <= 1e-6f);
        const float hpKfb = (rev == 1) ? (bp.hpK * Ms20Filter::kInvK1) : (bp.hpK * 0.25f);
        const float lpKfb = (rev == 1) ? (bp.lpK * Ms20Filter::kInvK1) : (bp.lpK * 0.25f);

        using FilterFn = float (*) (Ms20Filter&, float, float, float, float, float);
        const FilterFn hpfFn = (rev == 1)
            ? (hpZeroK ? &Ms20Filter::callT<Ms20Filter::Highpass, 1, true>
                       : &Ms20Filter::callT<Ms20Filter::Highpass, 1, false>)
            : (hpZeroK ? &Ms20Filter::callT<Ms20Filter::Highpass, 2, true>
                       : &Ms20Filter::callT<Ms20Filter::Highpass, 2, false>);
        const FilterFn lpfFn = (rev == 1)
            ? (lpZeroK ? &Ms20Filter::callT<Ms20Filter::Lowpass, 1, true>
                       : &Ms20Filter::callT<Ms20Filter::Lowpass, 1, false>)
            : (lpZeroK ? &Ms20Filter::callT<Ms20Filter::Lowpass, 2, true>
                       : &Ms20Filter::callT<Ms20Filter::Lowpass, 2, false>);

        float expo1Cur = fastExp2 (drift1Cur + detuneOct);
        float expo2Cur = fastExp2 (drift2Cur + detuneOct);

        if (! bp.anyPatched && espIdle)
        {
            // Fast unpatched path: no patchbay lookups, no ESP, no per-sample outs[] writes.
            float lastKbdCv = 0.0f, lastE1 = 0.0f, lastE2 = 0.0f, lastY = 0.0f;
            for (int i = 0; i < n; ++i)
            {
                currentV += (targetV - currentV) * bp.portaCoef;
                const float kbdCv = currentV * 0.2f;

                bool kbdGate = gate;
                if (gateRetrig) { kbdGate = false; gateRetrig = false; }
                if (kbdGate != prevKbdGate)
                {
                    if (kbdGate) { eg2.trigger (bp.e2h); pendingNoteOn = true; }
                    else { eg2.release(); if (numEvents < (int) events.size()) events[(size_t) numEvents++] = { i, false, 0.0f }; }
                    prevKbdGate = kbdGate;
                }
                if (kbdGate != prevE1Gate)
                {
                    if (kbdGate) eg1.trigger (bp.e1d);
                    else eg1.release();
                    prevE1Gate = kbdGate;
                }

                mg.processFast (bp.mgPhaseInc, bp.mgW, bp.mgInvW, bp.mgInv1mW);
                const float e1 = eg1.processCoefs (bp.e1AttC, bp.e1RelC, bp.invFs);
                const float e2 = eg2.processCoefs (bp.e2AttC, bp.e2DecC, bp.e2s, bp.e2RelC, bp.invFs);
                noise.processWhiteOnly();

                const float total = mg.tri * 0.5f;

                if (driftCounter == 0)
                {
                    if (bp.analog > 0.0f)
                    {
                        drift1Cur = bp.analog * (0.010f * driftLp.process (rng.bipolar() * 3.0f) + 0.003f * staticDetune1);
                        drift2Cur = bp.analog * (0.010f * driftLp2.process (rng.bipolar() * 3.0f) + 0.004f * staticDetune2);
                    }
                    else
                    {
                        drift1Cur = drift2Cur = 0.0f;
                    }
                    if (! bp.fmActive)
                    {
                        expo1Cur = fastExp2 (drift1Cur + detuneOct);
                        expo2Cur = fastExp2 (drift2Cur + detuneOct);
                    }
                }
                if (++driftCounter >= osDiv) driftCounter = 0;

                float expo1 = expo1Cur, expo2 = expo2Cur;
                if (bp.fmActive)
                {
                    const float fmOct = total * bp.fmMg + e1 * bp.fmEg;
                    expo1 = fastExp2 (fmOct + drift1Cur + detuneOct);
                    expo2 = fastExp2 (fmOct + drift2Cur + detuneOct);
                }
                const float cvPos = std::max (0.0f, kbdCv);
                const float f1 = cvPos * bp.cvScale1 * expo1;
                const float f2 = cvPos * bp.cvScale2 * expo2;
                vco1.core.setFreqFast (std::min (f1, bp.nyq), bp.invFs);
                vco2.core.setFreqFast (std::min (f2, bp.nyq), bp.invFs);
                if (pendingNoteOn)
                {
                    pendingNoteOn = false;
                    if (numEvents < (int) events.size()) events[(size_t) numEvents++] = { i, true, f1 };
                }
                const float a1 = vco1.process (bp.w1, bp.pw, bp.ringNeeded);
                const float a2 = vco2.process (bp.w2, vco1.pulseOut);

                float x = a1 * bp.lv1 + a2 * bp.lv2 + noise.white * bp.hiss;
                const float hpHz = bp.hpModActive ? fastExp2 (clampf (bp.hpBase + total * bp.hpMg + e2 * bp.hpEg, 3.0f, 16.0f)) : bp.hpConstHz;
                const float lpHz = bp.lpModActive ? fastExp2 (clampf (bp.lpBase + total * bp.lpMg + e2 * bp.lpEg, 3.0f, 16.0f)) : bp.lpConstHz;
                x = hpfFn (hpf, x, hpHz, hpKfb, fs, bp.invFs);
                x = lpfFn (lpf, x, lpHz, lpKfb, fs, bp.invFs);
                const float gain = clampf (e2, 0.0f, 1.0f);
                const float y = dcOut.process (x * gain) * bp.vol;

                outL[i] += y * panL;
                outR[i] += y * panR;
                lastKbdCv = kbdCv; lastE1 = e1; lastE2 = e2; lastY = y;
            }
            outs[(size_t) JackId::kbd_cv_out]  = lastKbdCv;
            outs[(size_t) JackId::mg_tri_out]  = mg.tri * 0.5f;
            outs[(size_t) JackId::mg_sq_out]   = mg.pulse > 0.0f ? 1.0f : 0.0f;
            outs[(size_t) JackId::eg1_out]     = lastE1;
            outs[(size_t) JackId::eg1_rev_out] = 1.0f - lastE1;
            outs[(size_t) JackId::eg2_rev_out] = -lastE2;
            outs[(size_t) JackId::white_out]   = noise.white * 0.5f;
            outs[(size_t) JackId::signal_out]  = lastY;
            outs[(size_t) JackId::phones_out]  = lastY;
        }
        else
        {
            auto in = [&] (JackId j, float normal) {
                const int s = patch.src[(size_t) j];
                if (s < 0) return normal;
                return railV (outs[(size_t) s]);
            };

            for (int i = 0; i < n; ++i)
            {
                // ── Teclado (Hz/V) con portamento sobre la tensión ──
                currentV += (targetV - currentV) * bp.portaCoef;
                const float kbdCv = currentV * 0.2f;
                outs[(size_t) JackId::kbd_cv_out] = kbdCv;

                // ── Disparos S-trig: TRIG IN reemplaza al teclado (EG1 + EG2); EG 1 TRIG IN sólo EG1 ──
                bool kbdGate = bp.pKTrig ? trigIn.update (in (JackId::kbd_trig_in, 1.0f)) : gate;
                if (gateRetrig) { kbdGate = false; gateRetrig = false; }
                const bool e1Gate = bp.pE1Trig ? e1TrigIn.update (in (JackId::eg1_trig_in, 1.0f)) : kbdGate;
                if (kbdGate && ! prevKbdGate) { eg2.trigger (bp.e2h); pendingNoteOn = true; }
                if (! kbdGate && prevKbdGate) { eg2.release(); if (numEvents < (int) events.size()) events[(size_t) numEvents++] = { i, false, 0.0f }; }
                if (e1Gate && ! prevE1Gate) eg1.trigger (bp.e1d);
                if (! e1Gate && prevE1Gate) eg1.release();
                prevKbdGate = kbdGate; prevE1Gate = e1Gate;

                // ── Moduladores ──
                mg.processFast (bp.mgPhaseInc, bp.mgW, bp.mgInvW, bp.mgInv1mW);
                const float e1 = eg1.processCoefs (bp.e1AttC, bp.e1RelC, bp.invFs);
                const float e2 = eg2.processCoefs (bp.e2AttC, bp.e2DecC, bp.e2s, bp.e2RelC, bp.invFs);
                outs[(size_t) JackId::mg_tri_out] = mg.tri * 0.5f;
                outs[(size_t) JackId::mg_sq_out] = mg.pulse > 0.0f ? 1.0f : 0.0f;
                outs[(size_t) JackId::eg1_out] = e1;
                outs[(size_t) JackId::eg1_rev_out] = 1.0f - e1;
                outs[(size_t) JackId::eg2_rev_out] = -e2;
                if (bp.pinkPatched)
                {
                    noise.process();
                    outs[(size_t) JackId::pink_out] = noise.pink * 0.8f;
                }
                else
                {
                    noise.processWhiteOnly();
                }
                outs[(size_t) JackId::white_out] = noise.white * 0.5f;

                // S/H y MVCA: only step when their output is patched.
                if (bp.shPatched)
                    outs[(size_t) JackId::sh_out] = sh.process (in (JackId::sh_in, 0.0f), in (JackId::sh_clock_in, 1.0f));
                if (bp.vcaPatched)
                    outs[(size_t) JackId::vca_out] = in (JackId::vca_in, 0.0f) * clampf (in (JackId::vca_ctrl_in, e1), 0.0f, 1.2f);

                // ── ESP ── (el detector de altura sólo corre si F∝V CV OUT tiene un cable)
                if (! espIdle)
                {
                    esp.processSample (in (JackId::esp_in, espIn != nullptr ? espIn[i] : 0.0f), bp.espG, bp.espCv, bp.espTh, fs);
                    outs[(size_t) JackId::esp_amp_out] = esp.ampOut;
                    outs[(size_t) JackId::esp_bpf_out] = esp.bpfOut;
                    outs[(size_t) JackId::esp_fv_out] = esp.fvOut;
                    outs[(size_t) JackId::esp_env_out] = esp.envOut;
                    outs[(size_t) JackId::esp_trig_out] = esp.trigOut;
                }

                // ── VCO: CV lineal (Hz/V) × modulación exponencial (FREQ/TOTAL, 1 V/oct) ──
                const float cv12 = bp.pVco12 ? in (JackId::vco12_cv_in, kbdCv) : kbdCv;
                const float cv2  = bp.pVco2  ? in (JackId::vco2_cv_in, cv12)   : cv12;
                const float total = bp.pTotal ? in (JackId::total_in, 0.0f) : outs[(size_t) JackId::mg_tri_out];

                // 0.3 Hz analog drift updated at base sample rate (every osDiv oversampled samples).
                if (driftCounter == 0)
                {
                    if (bp.analog > 0.0f)
                    {
                        drift1Cur = bp.analog * (0.010f * driftLp.process (rng.bipolar() * 3.0f) + 0.003f * staticDetune1);
                        drift2Cur = bp.analog * (0.010f * driftLp2.process (rng.bipolar() * 3.0f) + 0.004f * staticDetune2);
                    }
                    else
                    {
                        drift1Cur = drift2Cur = 0.0f;
                    }
                    if (! bp.fmActive)
                    {
                        expo1Cur = fastExp2 (drift1Cur + detuneOct);
                        expo2Cur = fastExp2 (drift2Cur + detuneOct);
                    }
                }
                if (++driftCounter >= osDiv) driftCounter = 0;

                float expo1 = expo1Cur, expo2 = expo2Cur;
                if (bp.fmActive)
                {
                    const float freq = bp.pFreq ? in (JackId::freq_in, 0.0f) : e1;
                    const float fmOct = total * bp.fmMg + freq * bp.fmEg;
                    expo1 = fastExp2 (fmOct + drift1Cur + detuneOct);
                    expo2 = fastExp2 (fmOct + drift2Cur + detuneOct);
                }
                const float f1 = std::max (0.0f, cv12) * bp.cvScale1 * expo1;
                const float f2 = std::max (0.0f, cv2)  * bp.cvScale2 * expo2;
                vco1.core.setFreqFast (std::min (f1, bp.nyq), bp.invFs);
                vco2.core.setFreqFast (std::min (f2, bp.nyq), bp.invFs);
                if (pendingNoteOn)
                {
                    pendingNoteOn = false;
                    if (numEvents < (int) events.size()) events[(size_t) numEvents++] = { i, true, f1 };
                }
                const float a1 = vco1.process (bp.w1, bp.pw, bp.ringNeeded);
                const float a2 = vco2.process (bp.w2, vco1.pulseOut);

                // ── Mezclador + EXT SIGNAL IN → HPF → LPF → VCA ──
                float x = a1 * bp.lv1 + a2 * bp.lv2 + (bp.pExtSig ? in (JackId::ext_sig_in, 0.0f) : 0.0f) + noise.white * bp.hiss;
                const float hpHz = bp.hpModActive ? fastExp2 (clampf (bp.hpBase + total * bp.hpMg + (bp.pHpfCut ? in (JackId::hpf_cut_in, e2) : e2) * bp.hpEg, 3.0f, 16.0f)) : bp.hpConstHz;
                const float lpHz = bp.lpModActive ? fastExp2 (clampf (bp.lpBase + total * bp.lpMg + (bp.pLpfCut ? in (JackId::lpf_cut_in, e2) : e2) * bp.lpEg, 3.0f, 16.0f)) : bp.lpConstHz;
                x = hpfFn (hpf, x, hpHz, hpKfb, fs, bp.invFs);
                x = lpfFn (lpf, x, lpHz, lpKfb, fs, bp.invFs);
                // VCA: EG2 + INITIAL GAIN, satura al sumar 5 V.
                const float gain = clampf (e2 + (bp.pGainIn ? in (JackId::gain_in, 0.0f) : 0.0f), 0.0f, 1.0f);
                const float y = dcOut.process (x * gain) * bp.vol;

                outs[(size_t) JackId::signal_out] = y;
                outs[(size_t) JackId::phones_out] = y;
                outL[i] += y * panL;
                outR[i] += y * panR;
            }
        }

        if (! gate && eg2.stage == Eg2::Idle && eg1.stage == Eg1::Idle && ! bp.pKTrig) active = false;
        ledMg = mg.pulse > 0.0f; ledEg = eg1.y;
        ledEspPeak = esp.peak > 1.6f; ledEspTrig = esp.trigOut < 0.5f;
    }

    std::array<float, kNumJacks> outs {};
    bool ledMg = false, ledEspPeak = false, ledEspTrig = false;
    float ledEg = 0.0f;
    float detuneOct = 0.0f, panL = 1.0f, panR = 1.0f;     // los fija el motor (unísono / apertura)
    std::array<TrigEvent, 64> events {};
    int numEvents = 0;
    void setPan (float pan) { panL = std::sqrt (clampf (1.0f - pan, 0.0f, 2.0f)); panR = std::sqrt (clampf (1.0f + pan, 0.0f, 2.0f)); }

private:
    float fs = 192000.0f;
    int osDiv = 4, driftCounter = 0;
    float drift1Cur = 0.0f, drift2Cur = 0.0f;
    Rng rng;
    Vco1 vco1; Vco2 vco2; NoiseGen noise;
    Ms20Filter hpf, lpf;
    Eg1 eg1; Eg2 eg2; Mg mg; SampleHold sh; Esp esp;
    STrigInput trigIn, e1TrigIn;
    DcBlocker dcOut;
    OnePoleLP driftLp, driftLp2;
    float staticDetune1 = 0, staticDetune2 = 0;
    float targetV = 8.0f, currentV = 8.0f;
    bool gate = false, gateRetrig = false, active = false;
    bool prevKbdGate = false, prevE1Gate = false, pendingNoteOn = false;
    int lastNote = 60;
};

class Engine
{
public:
    static int clampOsFactor (int oversample)
    {
        return (oversample >= 8) ? 8 : (oversample >= 4 ? 4 : 2);
    }

    // keepNotes: cambio de calidad en marcha; las teclas apretadas siguen sonando con el nuevo sobremuestreo.
    void prepare (double sampleRate, int maxBlock, int oversample = 4, bool keepNotes = false)
    {
        sr = (float) sampleRate;
        os = clampOsFactor (oversample);
        maxBlk = std::max (64, maxBlock);
        osL.assign ((size_t) (maxBlk * 8 + 8), 0.0f);
        osR.assign ((size_t) (maxBlk * 8 + 8), 0.0f);
        espOs.assign ((size_t) (maxBlk * 8 + 8), 0.0f);
        carrier.assign ((size_t) maxBlk + 8, 0.0f);
        modBuf.assign ((size_t) maxBlk + 8, 0.0f);
        vocOut.assign ((size_t) maxBlk + 8, 0.0f);
        for (int v = 0; v < kMaxVoices; ++v) voices[(size_t) v].prepare (sr * (float) os, 0x51F15EEDu + 7919u * (uint32_t) v, os);
        downL2.prepare (2, maxBlk); downR2.prepare (2, maxBlk); up2.prepare (2, maxBlk);
        downL4.prepare (4, maxBlk); downR4.prepare (4, maxBlk); up4.prepare (4, maxBlk);
        downL8.prepare (8, maxBlk); downR8.prepare (8, maxBlk); up8.prepare (8, maxBlk);
        vocoder.prepare (sr); delay.prepare (sr); reverb.prepare (sr);
        for (auto& v : voices) v.hardStop();
        for (auto& g : groupNote) g = -1;
        rr = 0;
        bpValid = false;
        voiceLayoutValid = false;
        cachedNv = -1;
        if (! keepNotes) heldCount = 0;
        else retriggerHeld();
    }

    // Zero-allocation realtime oversampling switch (2x / 4x / 8x) safe on audio thread.
    void setOversamplingRealtime (int wantOs)
    {
        const int nextOs = clampOsFactor (wantOs);
        if (nextOs == os) return;
        os = nextOs;
        const float osRate = sr * (float) os;
        const float dcR = std::exp (-kTwoPi * 4.0f / osRate);
        const float fvG_raw = prewarp (25.0f, osRate);
        const float espFvG = fvG_raw / (1.0f + fvG_raw);
        const int espDec = std::max (1, (int) std::lround (osRate / 12000.0f));
        const float espAtt = 1.0f - std::exp (-1.0f / (0.001f * osRate));
        const float espRel = 1.0f - std::exp (-1.0f / (0.050f * osRate));
        for (int v = 0; v < kMaxVoices; ++v)
            voices[(size_t) v].setOversamplingRate (osRate, os, dcR, espFvG, espDec, espAtt, espRel);
        if (os >= 8)      { downL8.reset(); downR8.reset(); up8.reset(); }
        else if (os >= 4) { downL4.reset(); downR4.reset(); up4.reset(); }
        else              { downL2.reset(); downR2.reset(); up2.reset(); }
        for (auto& g : groupNote) g = -1;
        rr = 0;
        bpValid = false;
        voiceLayoutValid = false;
        retriggerHeld();
    }

    int oversampling() const { return os; }
    int playingVoiceCount() const
    {
        int c = 0;
        for (const auto& v : voices) if (v.isActive()) ++c;
        return c;
    }

    // ── Asignación: grupos de `unison` voces; mono = un solo grupo ──
    int unisonCount() const { return std::max (1, std::min (4, settings.unison)); }
    int groupCount() const
    {
        const int u = unisonCount();
        return settings.voices <= 1 ? 1 : std::max (1, std::min (settings.voices, kMaxVoices / u));
    }
    int activeVoiceCount() const { return groupCount() * unisonCount(); }

    void noteOn (int note, float /*vel*/)
    {
        checkLayout();
        removeHeld (note);
        if (heldCount < 128) held[heldCount++] = note;
        applyVoiceLayout();
        const int u = unisonCount();
        if (settings.voices <= 1)
        {
            const int target = monoTarget();
            for (int k = 0; k < u; ++k)
            {
                Voice& v = voices[(size_t) k];
                if (! v.gateOn()) v.noteOn (target, false);
                else { v.glideTo (target); if (settings.retrigger) v.noteOn (target, true); }
            }
        }
        else
        {
            const int g = pickGroup (note);
            groupNote[(size_t) g] = note;
            for (int k = 0; k < u; ++k) { Voice& v = voices[(size_t) (g * u + k)]; v.noteOn (note, v.gateOn()); }
        }
    }

    void noteOff (int note)
    {
        checkLayout();
        removeHeld (note);
        const int u = unisonCount();
        if (settings.voices <= 1)
        {
            for (int k = 0; k < u; ++k)
            {
                if (heldCount == 0) voices[(size_t) k].noteOff();
                else voices[(size_t) k].glideTo (monoTarget());
            }
        }
        else
            for (int g = 0; g < groupCount(); ++g)
                if (groupNote[(size_t) g] == note)
                {
                    groupNote[(size_t) g] = -1;
                    for (int k = 0; k < u; ++k) voices[(size_t) (g * u + k)].noteOff();
                }
    }

    void allNotesOff() { heldCount = 0; for (auto& v : voices) v.noteOff(); for (auto& g : groupNote) g = -1; }
    void pitchBend (float minus1to1) { bend = minus1to1; }

    // Renderiza n muestras a la frecuencia del host y las suma en outL/outR. espIn (opcional) es la
    // entrada de audio: alimenta la ESP y es el modulador del vocoder.
    void render (float* outL, float* outR, const float* espIn, int n)
    {
        const int nOs = n * os;
        std::fill (osL.begin(), osL.begin() + nOs, 0.0f);
        std::fill (osR.begin(), osR.begin() + nOs, 0.0f);
        const float* espPtr = nullptr;
        auto& upRef    = (os >= 8) ? up8    : (os >= 4 ? up4    : up2);
        auto& downLRef = (os >= 8) ? downL8 : (os >= 4 ? downL4 : downL2);
        auto& downRRef = (os >= 8) ? downR8 : (os >= 4 ? downR4 : downR2);
        if (espIn != nullptr) { upRef.process (espIn, espOs.data(), n); espPtr = espOs.data(); }
        checkLayout();
        applyVoiceLayout();
        const int nv = activeVoiceCount();
        const float bendSemis = bend * settings.bendRange;
        const bool selfTrig = patch.src[(size_t) JackId::kbd_trig_in] >= 0;
        const float osRate = sr * (float) os;
        if (! bpValid
            || cachedFs != osRate
            || cachedBendSemis != bendSemis
            || cachedAnalog != settings.analog
            || cachedMgSync != settings.mgSync
            || (settings.mgSync && cachedBpm != settings.bpm)
            || std::memcmp (cachedKnobs.data(), knobs.data(), sizeof (knobs)) != 0
            || std::memcmp (cachedPatch.src.data(), patch.src.data(), sizeof (patch.src)) != 0)
        {
            cachedBp = VoiceBlockParams::compute (knobs, patch, settings, bendSemis, osRate);
            cachedKnobs = knobs;
            cachedPatch = patch;
            cachedFs = osRate;
            cachedBendSemis = bendSemis;
            cachedAnalog = settings.analog;
            cachedMgSync = settings.mgSync;
            cachedBpm = settings.bpm;
            bpValid = true;
        }
        else if (settings.mgSync)
        {
            if (settings.playing)
            {
                const double ph = settings.ppq / cachedBp.mgSyncBeats;
                cachedBp.mgSyncPhase = (float) (ph - std::floor (ph));
                cachedBp.mgSyncPhaseValid = true;
            }
            else
            {
                cachedBp.mgSyncPhaseValid = false;
            }
        }
        const VoiceBlockParams& bp = cachedBp;
        numMidiEvents = 0;
        for (int v = 0; v < kMaxVoices; ++v)
        {
            Voice& voice = voices[(size_t) v];
            // Las voces que quedaron fuera al bajar Voices terminan su release (antes se congelaban activas y volvían
            // a sonar como notas fantasma al subirlo otra vez).
            if (v >= nv && ! voice.isActive()) continue;
            // En poli/unísono las voces calladas no se procesan (salvo que la patchera las dispare sola).
            if (v > 0 && ! voice.isActive() && ! (selfTrig && v < unisonCount())) continue;
            voice.process (osL.data(), osR.data(), espPtr, nOs, patch, settings, bp);
        }
        // Disparos de la voz 0 → eventos MIDI (posición en muestras del host).
        for (int e = 0; e < voices[0].numEvents && numMidiEvents < (int) midiEvents.size(); ++e)
        {
            auto ev = voices[0].events[(size_t) e];
            ev.pos /= os;
            midiEvents[(size_t) numMidiEvents++] = ev;
        }

        // Poli/unísono: 1/√N para que un acorde lleno no sature; mono queda con ~3 dB de margen.
        if (nv != cachedNv) { cachedNv = nv; cachedSqrtNv = std::sqrt ((float) nv); }
        const float g = settings.outputGain * 0.88f / cachedSqrtNv;
        float* L = outL; float* R = outR;
        Decimator::processStereo (downLRef, downRRef, osL.data(), osR.data(), L, R, n, g);

        if (fx.vocOn)
        {
            vocoder.configure (fx.vocBands, fx.vocShift, fx.vocQ);
            for (int i = 0; i < n; ++i)
            {
                carrier[(size_t) i] = 0.5f * (L[i] + R[i]);
                modBuf[(size_t) i] = espIn != nullptr ? espIn[i] * fx.vocInGain : 0.0f;
            }
            vocoder.process (carrier.data(), modBuf.data(), vocOut.data(), n, fx.vocAttack, fx.vocRelease, fx.vocHiss);
            const float dry = 1.0f - fx.vocMix;
            for (int i = 0; i < n; ++i)
            {
                L[i] = L[i] * dry + vocOut[(size_t) i] * fx.vocMix;
                R[i] = R[i] * dry + vocOut[(size_t) i] * fx.vocMix;
            }
        }
        if (fx.dlyOn) delay.process (L, R, n, fx.dlyBeats * 60.0f / (float) settings.bpm, fx.dlyFeedback, fx.dlyTone, fx.dlyMix);
        if (fx.revOn) reverb.process (L, R, n, fx.revSize, fx.revDamp, fx.revMix);

        // Guardia: si algo se fue a NaN/Inf (una realimentación extrema), se corta en seco y se reinician los
        // estados, en vez de dejar el plugin mudo o trabado hasta recargarlo.
        float sum = 0.0f;
        for (int i = 0; i < n; ++i) sum += L[i] + R[i];
        if (! isFiniteF (sum))
        {
            std::fill (L, L + n, 0.0f); std::fill (R, R + n, 0.0f);
            resetFx();
            for (int v = 0; v < kMaxVoices; ++v) { voices[(size_t) v].prepare (sr * (float) os, 0x51F15EEDu + 7919u * (uint32_t) v, os); voices[(size_t) v].hardStop(); }
            for (auto& g : groupNote) g = -1;
            heldCount = 0;
            return;
        }

        // Limitador suave sólo por encima de 0,9 (no colorea el rango normal).
        for (float* ch : { L, R })
            for (int i = 0; i < n; ++i)
            {
                const float x = ch[i], ax = std::fabs (x);
                if (ax > 0.9f) ch[i] = std::copysign (0.9f + 0.1f * fastTanh ((ax - 0.9f) * 10.0f), x);
            }
    }

    // Variante mono (herramientas de prueba): promedia L y R.
    void render (float* out, const float* espIn, int n)
    {
        if ((int) tmpR.size() < n) tmpR.resize ((size_t) n);
        if ((int) tmpL.size() < n) tmpL.resize ((size_t) n);
        render (tmpL.data(), tmpR.data(), espIn, n);
        for (int i = 0; i < n; ++i) out[i] += 0.5f * (tmpL[(size_t) i] + tmpR[(size_t) i]);
    }

    void resetFx() { vocoder.reset(); delay.reset(); reverb.reset(); }

    KnobValues knobs {};
    PatchState patch;
    Settings settings;
    FxSettings fx;
    std::array<Voice, kMaxVoices> voices;
    std::array<TrigEvent, 64> midiEvents {};
    int numMidiEvents = 0;

    // Panel "Normal Setting" del manual (OM p.4), con volumen en 7.
    static KnobValues normalSetting()
    {
        KnobValues k {};
        auto set = [&] (KnobId id, float v) { k[(size_t) id] = v; };
        set (KnobId::vco1_wave, 1); set (KnobId::vco1_pw, 0); set (KnobId::vco1_scale, 2);
        set (KnobId::vco2_wave, 0); set (KnobId::vco2_pitch, 0.5f); set (KnobId::vco2_scale, 1);
        set (KnobId::portamento, 0); set (KnobId::master_tune, 0.5f);
        set (KnobId::vco1_level, 1); set (KnobId::vco2_level, 1);
        set (KnobId::hpf_cutoff, 0); set (KnobId::hpf_peak, 0);
        set (KnobId::lpf_cutoff, 1); set (KnobId::lpf_peak, 0);
        set (KnobId::mg_wave, 0.5f); set (KnobId::mg_freq, 0.5f);
        set (KnobId::eg2_sustain, 1);
        set (KnobId::volume, 0.7f);
        set (KnobId::esp_level, 0.5f); set (KnobId::esp_lowcut, 1.0f); set (KnobId::esp_highcut, 0.0f);
        set (KnobId::esp_cvadj, 1.0f); set (KnobId::esp_thresh, 0.5f);
        return k;
    }

private:
    // Si cambió la cantidad de voces o el unísono, las voces que sonaban con la distribución anterior se sueltan
    // y las teclas que siguen apretadas vuelven a sonar con la nueva (si no, quedaban voces colgadas).
    void checkLayout()
    {
        const int lv = settings.voices <= 1 ? 1 : settings.voices, lu = unisonCount();
        if (lv == layoutVoices && lu == layoutUnison) return;
        const bool first = layoutVoices < 0;
        layoutVoices = lv; layoutUnison = lu;
        if (first) return;
        for (auto& v : voices) v.noteOff();
        for (auto& g : groupNote) g = -1;
        rr = 0;
        retriggerHeld();
    }

    void retriggerHeld()
    {
        if (heldCount == 0) return;
        applyVoiceLayout();
        const int u = unisonCount();
        if (settings.voices <= 1)
        {
            const int target = monoTarget();
            for (int k = 0; k < u; ++k) voices[(size_t) k].noteOn (target, false);
            return;
        }
        const int gN = groupCount();
        for (int i = std::max (0, heldCount - gN); i < heldCount; ++i)
        {
            const int note = held[i], g = pickGroup (note);
            groupNote[(size_t) g] = note;
            for (int k = 0; k < u; ++k) { Voice& v = voices[(size_t) (g * u + k)]; v.noteOn (note, v.gateOn()); }
        }
    }

    // Desafinación y paneo de cada voz según unísono y apertura.
    void applyVoiceLayout()
    {
        const int u = unisonCount(), gN = groupCount();
        if (voiceLayoutValid && lastLayoutU == u && lastLayoutG == gN
            && lastDetuneCents == settings.detuneCents && lastSpread == settings.spread)
            return;
        voiceLayoutValid = true;
        lastLayoutU = u;
        lastLayoutG = gN;
        lastDetuneCents = settings.detuneCents;
        lastSpread = settings.spread;
        for (int g = 0; g < gN; ++g)
            for (int k = 0; k < u; ++k)
            {
                Voice& v = voices[(size_t) (g * u + k)];
                const float pos = u > 1 ? (float) k / (float) (u - 1) * 2.0f - 1.0f : 0.0f;
                v.detuneOct = pos * settings.detuneCents * 0.5f / 1200.0f;
                float pan = u > 1 ? pos * settings.spread : 0.0f;
                if (u == 1 && gN > 1) pan = ((g % 2) ? 1.0f : -1.0f) * settings.spread * (0.25f + 0.5f * (float) ((g / 2) % 2));
                v.setPan (pan);
            }
    }

    int monoTarget() const
    {
        if (heldCount == 0) return 60;
        if (settings.priority == 0) return held[heldCount - 1];
        int best = held[0];
        for (int i = 1; i < heldCount; ++i)
            best = settings.priority == 1 ? std::max (best, held[i]) : std::min (best, held[i]);
        return best;
    }

    void removeHeld (int note)
    {
        int w = 0;
        for (int i = 0; i < heldCount; ++i) if (held[i] != note) held[w++] = held[i];
        heldCount = w;
    }

    int pickGroup (int note)
    {
        const int gN = groupCount(), u = unisonCount();
        rr %= gN;      // el turno puede venir de una distribución con más grupos
        auto leader = [&] (int g) -> Voice& { return voices[(size_t) (g * u)]; };
        for (int g = 0; g < gN; ++g) if (groupNote[(size_t) g] == note) return g;
        for (int k = 0; k < gN; ++k) { const int g = (rr + k) % gN; if (! leader (g).isActive()) { rr = (g + 1) % gN; return g; } }
        for (int k = 0; k < gN; ++k) { const int g = (rr + k) % gN; if (! leader (g).gateOn()) { rr = (g + 1) % gN; return g; } }
        const int g = rr; rr = (rr + 1) % gN; return g;
    }

    float sr = 48000.0f;
    int os = 4, maxBlk = 64;
    std::vector<float> osL, osR, espOs, carrier, modBuf, vocOut, tmpL, tmpR;
    Decimator downL2, downR2, downL4, downR4, downL8, downR8; Interpolator up2, up4, up8;
    Vocoder vocoder; StereoDelay delay; PlateReverb reverb;
    int held[128] {}; int heldCount = 0;
    std::array<int, kMaxVoices> groupNote {};
    int rr = 0, layoutVoices = -1, layoutUnison = -1;
    float bend = 0.0f;

    // Cached sub-block derived parameters & voice layout (recomputed only on change).
    VoiceBlockParams cachedBp {};
    KnobValues cachedKnobs {};
    PatchState cachedPatch {};
    float cachedFs = -1.0f, cachedBendSemis = 0.0f, cachedAnalog = -1.0f;
    bool cachedMgSync = false, bpValid = false;
    double cachedBpm = -1.0;
    bool voiceLayoutValid = false;
    int lastLayoutU = -1, lastLayoutG = -1;
    float lastDetuneCents = -1.0f, lastSpread = -1.0f;
    int cachedNv = -1;
    float cachedSqrtNv = 1.0f;
};

} // namespace dh
