#pragma once
// Filtros del MS-20 como filtros de retardo cero (TPT) con la no linealidad resuelta implícita.
//
// Estructura (Stinchcombe, "A study of the Korg MS10 & MS20 filters"): Sallen-Key de dos polos
// en el que la "masa" del primer capacitor la maneja la realimentación b:
//     V2 = LP1(a − b) + b,    c = LP2(V2),    b = k · N(c)
// Transferencia lineal: ω² / (s² + (2 − K)·ω·s + ω²) → autooscila en K = 2.
//
// HPF: Korg puso a masa la entrada del LP e inyectó la señal en la base de C2:
//     V2 = LP1(−b) + b,       c = LP2(V2 − x) + x
// Transferencia: (s² + ω·s) / (s² + (2 − K)·ω·s + ω²) → 6 dB/oct por debajo del corte (como el
// hardware; no es un HP de 12 dB).
//
// Revisiones:
//   Rev1 (Korg35): par de diodos sobre la etapa de salida ×58 → la distorsión crece con el nivel
//     de entrada en todo el espectro. La corriente de señal modula los transistores que hacen de
//     resistencias: el semiciclo negativo resuena más agudo (~1.7 vs 2.0 kHz).
//   Rev2 (LM13600): diodos en el lazo de realimentación (×4) → sólo se limita el pico resonante.
//
// Unidades: 1.0 = 5 V. Por muestra se resuelve F(c) = c − G·β·k·N(c) − C0 = 0 con Newton.

#include "Common.h"

namespace dh {

class Ms20Filter
{
public:
    enum Mode { Lowpass, Highpass };

    Mode mode = Lowpass;
    int revision = 1;

    void reset() { s1 = s2 = 0.0f; cPrev = 0.0f; outPrev = 0.0f; cachedFc = -1.0f; cachedG = 0.0f; }

    inline float process (float x, float fc, float K, float fs)
    {
        return processFast (x, fc, K, fs, 1.0f / fs);
    }

    // Static trampoline for direct function-pointer dispatch without per-sample rev/mode/zeroK branches.
    template <Mode M, int Rev, bool ZeroK>
    static float callT (Ms20Filter& f, float x, float fc, float kFb, float fs, float invFs)
    {
        return f.processT<M, Rev, ZeroK> (x, fc, kFb, fs, invFs);
    }

    // fc en Hz, peak = K del lazo lineal (0..~2.3; autooscila arriba de 2), fs sobremuestreada.
    template <Mode M, int Rev, bool ZeroK>
    inline float processT (float x, float fc, float kFb, float fs, float invFs)
    {
        // Rev1: la señal corre el corte (semiciclo negativo más agudo).
        if constexpr (Rev == 1)
            fc *= 1.0f - kAsym * clampf (outPrev, -1.5f, 1.5f);

        float G;
        if (fc == cachedFc)
        {
            G = cachedG;
        }
        else
        {
            const float g = prewarpFast (fc, fs, invFs);
            G = g / (1.0f + g);
            cachedFc = fc;
            cachedG = G;
        }
        const float b_ = 1.0f - G;      // β

        const float a = (Rev == 1) ? (x * kInGain1) : (-x * kInGain2);

        // C0: todo lo que no depende de c.
        const float C0 = (M == Lowpass) ? (G * G * a + G * b_ * s1 + b_ * s2)
                                        : (G * b_ * s1 + b_ * (a + s2));

        // Fast exact closed-form path when resonance K == 0 (zero Newton iterations!).
        if constexpr (ZeroK)
        {
            const float c = C0;
            if constexpr (M == Lowpass)
            {
                const float v1 = (a - s1) * G; const float lp1 = v1 + s1; s1 = lp1 + v1;
                const float v2 = (lp1 - s2) * G; s2 = (v2 + s2) + v2;
            }
            else
            {
                const float v1 = (-s1) * G; const float lp1 = v1 + s1; s1 = lp1 + v1;
                const float v2 = (lp1 - a - s2) * G; s2 = (v2 + s2) + v2;
            }
            cPrev = c;
            if constexpr (Rev == 1)
            {
                const float n = c + kVd1 * fastTanh (c * kK1m1OverVd1);
                outPrev = n * kOutGain1;
            }
            else
            {
                outPrev = c * kOutGain2;
            }
            return outPrev;
        }
        else
        {
            const float k = kFb;
            const float gbk = G * b_ * k;

            // Newton-Raphson warm-started from cPrev.
            float c = cPrev;
            float n = 0.0f;
            bool converged = false;
            for (int it = 0; it < 5; ++it)
            {
                float d;
                n = nlT<Rev> (c, d);
                const float F = c - gbk * n - C0;
                const float dF = 1.0f - gbk * d;
                const float step = F / (dF > 0.02f ? dF : 0.02f);
                c -= step;
                if (std::fabs (step) < 1e-5f)
                {
                    // First-order update of n at final c saves an extra fastTanh call (err < 1e-10).
                    n -= d * step;
                    converged = true;
                    break;
                }
            }
            if (! isFiniteF (c)) { reset(); c = 0.0f; n = 0.0f; converged = true; }
            if (! converged) { float d; n = nlT<Rev> (c, d); }

            const float fb = k * n;

            // Estados.
            if constexpr (M == Lowpass)
            {
                const float v1 = (a - fb - s1) * G; const float lp1 = v1 + s1; s1 = lp1 + v1;
                const float V2 = lp1 + fb;
                const float v2 = (V2 - s2) * G; s2 = (v2 + s2) + v2;
            }
            else
            {
                const float v1 = (-fb - s1) * G; const float lp1 = v1 + s1; s1 = lp1 + v1;
                const float V2 = lp1 + fb;
                const float v2 = (V2 - a - s2) * G; s2 = (v2 + s2) + v2;
            }
            cPrev = c;

            // Salida normalizada a ganancia ~1 en la banda pasante (pequeña señal).
            const float out = (Rev == 1) ? (n * kOutGain1) : (c * kOutGain2);
            outPrev = out;
            return out;
        }
    }

    // fc en Hz, peak = K del lazo lineal (0..~2.3; autooscila arriba de 2), fs sobremuestreada.
    inline float processFast (float x, float fc, float K, float fs, float invFs)
    {
        const bool zeroK = (K <= 1e-6f);
        if (revision == 1)
        {
            const float kFb = K * kInvK1;
            if (mode == Lowpass)
                return zeroK ? processT<Lowpass,  1, true>  (x, fc, kFb, fs, invFs)
                             : processT<Lowpass,  1, false> (x, fc, kFb, fs, invFs);
            return zeroK ? processT<Highpass, 1, true>  (x, fc, kFb, fs, invFs)
                         : processT<Highpass, 1, false> (x, fc, kFb, fs, invFs);
        }
        const float kFb = K * 0.25f;
        if (mode == Lowpass)
            return zeroK ? processT<Lowpass,  2, true>  (x, fc, kFb, fs, invFs)
                         : processT<Lowpass,  2, false> (x, fc, kFb, fs, invFs);
        return zeroK ? processT<Highpass, 2, true>  (x, fc, kFb, fs, invFs)
                     : processT<Highpass, 2, false> (x, fc, kFb, fs, invFs);
    }

    // Etapa no lineal. Rev1: diodos sobre el ×58 → Dfwd(c) = c + Vd·tanh((k1−1)c/Vd); es la salida
    // y también lo que vuelve por la realimentación. Rev2: Dfb(c) = c + Vd·tanh(3c/Vd) sólo en el lazo.
    template <int Rev>
    inline float nlT (float c, float& deriv) const
    {
        if constexpr (Rev == 1)
        {
            const float t = fastTanh (c * kK1m1OverVd1);
            deriv = 1.0f + (kK1 - 1.0f) * tanhDeriv (t);
            return c + kVd1 * t;
        }
        else
        {
            const float t = fastTanh (c * k3OverVd2);
            deriv = 1.0f + 3.0f * tanhDeriv (t);
            return c + kVd2 * t;
        }
    }

    inline float nl (float c, float& deriv) const
    {
        return (revision == 1) ? nlT<1> (c, deriv) : nlT<2> (c, deriv);
    }

    // Constantes de calibración (ver docs/hardware-spec.md §3.5 y §4.2).
    static constexpr float kK1 = 58.0f;          // ganancia del operacional de salida (rev1)
    static constexpr float kInvK1 = 1.0f / kK1;
    static constexpr float kVd1 = 0.1f;          // caída de diodo 0,5 V en unidades de 5 V
    static constexpr float kVd2 = 0.42f;         // cadena de 3 diodos ≈ 2,1 V (rev2)
    static constexpr float kK1m1OverVd1 = (kK1 - 1.0f) / kVd1;
    static constexpr float k3OverVd2    = 3.0f / kVd2;
    static constexpr float kAsym = 0.075f;       // corrimiento de corte por la señal (rev1)
    // Rev1: la señal llega al núcleo a nivel de mV; con una VCO al máximo (x = 1) el ×58 entra
    // apenas en el codo de los diodos, con las dos se ensucia en serio.
    static constexpr float kInGain1 = 0.0016f;
    static constexpr float kOutGain1 = 1.0f / (kK1 * kInGain1);
    static constexpr float kInGain2 = 1.0f;
    static constexpr float kOutGain2 = -1.0f;    // rev2 invierte (entrada inversora)

private:
    float s1 = 0.0f, s2 = 0.0f, cPrev = 0.0f, outPrev = 0.0f;
    float cachedFc = -1.0f, cachedG = 0.0f;
};

} // namespace dh
