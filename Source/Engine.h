#pragma once
#include "dsp/PitchCorrector.h"
#include "dsp/ToneShaper.h"
#include "dsp/Chorus.h"
#include "dsp/DuckingReverb.h"
#include "dsp/Dynamics.h"
#include "dsp/AutoDrift.h"

namespace p86
{
struct Settings
{
    bool pitchOn = true, eqOn = true, chorusOn = true, reverbOn = true, compOn = true;
    int key = 0, scale = 0;
    float retune = 50, hpf = 80, mud = 30, turbo = 35, drift = 20, width = 50,
          space = 18, duck = 50, grip = 40, threshold = -18, output = 0;
};

// La cadena en serie: Pitch -> EQ -> Chorus -> Reverb -> Compresor -> Salida -> Limitador
class Engine
{
public:
    void prepare (double fs)
    {
        pitch.prepare (fs); tone.prepare (fs); chorus.prepare (fs); reverb.prepare (fs);
        comp.prepare (fs); limiter.prepare (fs); autoDrift.prepare (fs);
        smooth = onePole (0.02f, fs);
        outGain = dbToGain (settings.output);
    }

    void setSettings (const Settings& s)
    {
        settings = s;
        pitch.setParameters (s.pitchOn, s.key, s.scale, s.retune / 100);
        tone.setParameters (s.hpf, s.mud / 100, s.turbo / 100);
        chorus.setParameters (s.chorusOn ? s.drift / 100 : 0.0f, s.width / 100);
        reverb.setParameters (s.reverbOn ? 0.8f * s.space / 100 : 0.0f, s.duck / 100);
        comp.setParameters (s.grip / 100, s.threshold);
        outGoal = dbToGain (s.output);
    }

    // Devuelve el pico previo al limitador (para el tacómetro)
    float process (float& l, float& r)
    {
        autoDrift.push (0.5f * (l + r), pitch.getDetected());
        pitch.process (l, r);
        float a = l, b = r;
        tone.process (a, b);
        if (settings.eqOn) { l = a; r = b; }
        chorus.process (l, r);
        reverb.process (l, r);
        a = l; b = r;
        comp.process (a, b);
        if (settings.compOn) { l = a; r = b; }
        outGain = outGoal + smooth * (outGain - outGoal);
        l *= outGain;
        r *= outGain;
        const float peak = std::max (std::abs (l), std::abs (r));
        limiter.process (l, r);
        return peak;
    }

    PitchCorrector pitch;
    ToneShaper tone;
    Chorus chorus;
    DuckingReverb reverb;
    GlueCompressor comp;
    SafetyLimiter limiter;
    AutoDrift autoDrift;

private:
    Settings settings;
    float outGain = 1, outGoal = 1, smooth = 0;
};
} // namespace p86
