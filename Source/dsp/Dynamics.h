#pragma once
#include "Biquad.h"

namespace p86
{
// Compresor estéreo enlazado, rodilla suave y release doble (carácter óptico)
class GlueCompressor
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        power = 0; fast = slow = 0;
        rms = onePole (0.008f, fs);
        att = onePole (0.012f, fs);
        relFast = onePole (0.08f, fs);
        attSlow = onePole (0.2f, fs);
        relSlow = onePole (0.8f, fs);
    }

    void setParameters (float gripAmount, float thresholdDb)
    {
        ratio = 1.0f + 4.0f * gripAmount;
        threshold = thresholdDb;
        makeupDb = -thresholdDb * (1.0f - 1.0f / ratio) * 0.35f;
    }

    void process (float& l, float& r)
    {
        const float p = 0.5f * (l * l + r * r);
        power = p + rms * (power - p);
        const float level = 10.0f * std::log10 (power + 1.0e-12f);

        const float knee = 6.0f, over = level - threshold, slope = 1.0f - 1.0f / ratio;
        float want = 0;
        if (over > knee / 2)        want = slope * over;
        else if (over > -knee / 2)  want = slope * (over + knee / 2) * (over + knee / 2) / (2 * knee);

        fast = want + (want > fast ? att : relFast) * (fast - want);
        slow = want + (want > slow ? attSlow : relSlow) * (slow - want);
        reduction = std::max (fast, slow);

        const float g = dbToGain (makeupDb - reduction);
        l *= g;
        r *= g;
    }

    float getReductionDb() const { return reduction; }

private:
    double fs = 48000;
    float power = 0, fast = 0, slow = 0, rms = 0, att = 0, relFast = 0, attSlow = 0, relSlow = 0;
    float ratio = 2, threshold = -18, makeupDb = 0, reduction = 0;
};

// Limitador de seguridad: ataque instantáneo, sin latencia, techo -0.3 dBFS
class SafetyLimiter
{
public:
    void prepare (double fs) { gain = 1; release = onePole (0.08f, fs); }

    void process (float& l, float& r)
    {
        constexpr float ceiling = 0.96605f;
        const float peak = std::max (std::abs (l), std::abs (r));
        gain = 1.0f + release * (gain - 1.0f);
        if (peak * gain > ceiling) gain = ceiling / peak;
        l *= gain;
        r *= gain;
    }

private:
    float gain = 1, release = 0;
};
} // namespace p86
