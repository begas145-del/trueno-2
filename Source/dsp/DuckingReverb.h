#pragma once
#include <vector>
#include <juce_audio_basics/juce_audio_basics.h>
#include "Biquad.h"

namespace p86
{
// Reverb con pre-delay, envío filtrado y ducking interno (la señal seca agacha la cola)
class DuckingReverb
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        reverb.setSampleRate (fs);
        reverb.reset();
        juce::Reverb::Parameters p;
        p.roomSize = 0.62f; p.damping = 0.45f; p.width = 1.0f;
        p.dryLevel = 0.0f;  p.wetLevel = 0.35f;
        reverb.setParameters (p);
        pre.assign ((size_t) (fs * 0.025), 0.0f);
        sendHp.highPass (fs, 220.0f); sendHp.reset();
        pos = 0; env = 0;
        attack = onePole (0.005f, fs); release = onePole (0.25f, fs);
        smooth = onePole (0.02f, fs);
        mix = mixGoal;
    }

    void setParameters (float space, float duckAmount) { mixGoal = space; duck = duckAmount; }

    void process (float& l, float& r)
    {
        const float level = std::max (std::abs (l), std::abs (r));
        env = level + (level > env ? attack : release) * (env - level);

        float wl = pre[pos], wr;
        pre[pos] = sendHp.process (0.5f * (l + r));
        pos = (pos + 1) % pre.size();
        wr = wl;
        reverb.processStereo (&wl, &wr, 1);

        mix = mixGoal + smooth * (mix - mixGoal);
        const float over = std::clamp ((gainToDb (env) + 40.0f) / 25.0f, 0.0f, 1.0f);
        const float g = mix * dbToGain (-12.0f * duck * over);
        l += g * wl;
        r += g * wr;
    }

private:
    juce::Reverb reverb;
    Biquad sendHp;
    std::vector<float> pre;
    size_t pos = 0;
    double fs = 48000;
    float env = 0, attack = 0, release = 0, smooth = 0, mix = 0, mixGoal = 0, duck = 0.5f;
};
} // namespace p86
