#pragma once
#include "Biquad.h"

namespace p86
{
// Paso alto 24 dB/oct + corte dinámico de "barro" + aire (presencia, high-shelf y excitador)
class ToneShaper
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (auto& c : ch) c = {};
        detBand.bandPass (fs, 300.0f, 1.0f); detBand.reset();
        envBand = envFull = 0; tick = 0; mudDb = 0;
        attack = onePole (0.01f, fs); release = onePole (0.15f, fs);
        smooth = onePole (0.02f, fs);
        hpf = hpfGoal; turbo = turboGoal;
        update();
    }

    void setParameters (float hpfHz, float mudAmount, float turboAmount)
    {
        hpfGoal = hpfHz; mud = mudAmount; turboGoal = turboAmount;
    }

    void process (float& l, float& r)
    {
        const float mono = 0.5f * (l + r);
        follow (envBand, std::abs (detBand.process (mono)));
        follow (envFull, std::abs (mono));
        hpf = hpfGoal + smooth * (hpf - hpfGoal);
        turbo = turboGoal + smooth * (turbo - turboGoal);
        if (++tick >= 32) { tick = 0; update(); }

        float* s[2] = { &l, &r };
        for (int i = 0; i < 2; ++i)
        {
            auto& c = ch[i];
            float x = c.hp2.process (c.hp1.process (*s[i]));
            x = c.shelf.process (c.presence.process (c.mudCut.process (x)));
            const float h = c.excIn.process (x);
            const float sat = std::tanh (3.0f * h + 0.3f) - 0.29131f;   // armónicos pares e impares
            *s[i] = x + turbo * 0.08f * c.excOut.process (sat);
        }
    }

private:
    struct Channel { Biquad hp1, hp2, mudCut, presence, shelf, excIn, excOut; };

    void follow (float& env, float x) const { env = x + (x > env ? attack : release) * (env - x); }

    void update()
    {
        const float ratio = envFull > 1.0e-4f ? envBand / envFull : 0.0f;
        const float target = -8.0f * mud * std::clamp ((ratio - 0.25f) / 0.45f, 0.0f, 1.0f);
        mudDb += 0.15f * (target - mudDb);
        for (auto& c : ch)
        {
            c.hp1.highPass (fs, hpf, 0.5412f);
            c.hp2.highPass (fs, hpf, 1.3066f);
            c.mudCut.peak (fs, 300.0f, 1.0f, mudDb);
            c.presence.peak (fs, 3800.0f, 0.8f, 2.5f * turbo);
            c.shelf.highShelf (fs, 9000.0f, 6.0f * turbo);
            c.excIn.highPass (fs, 3500.0f);
            c.excOut.highPass (fs, 5000.0f);
        }
    }

    Channel ch[2];
    Biquad detBand;
    double fs = 48000;
    int tick = 0;
    float envBand = 0, envFull = 0, attack = 0, release = 0, smooth = 0, mudDb = 0;
    float hpf = 80, hpfGoal = 80, mud = 0.3f, turbo = 0.35f, turboGoal = 0.35f;
};
} // namespace p86
