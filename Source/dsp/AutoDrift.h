#pragma once
#include <atomic>
#include "Biquad.h"

namespace p86
{
// Escucha 5 s de la entrada y propone ajustes. Son reglas heurísticas, no un modelo de IA.
class AutoDrift
{
public:
    enum State { idle, requested, listening, ready, noSignal };
    struct Result { float hpf = 80, mud = 30, turbo = 35, grip = 40, threshold = -18, space = 20; };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        if (state.load() == listening) state = requested;   // reinicia la escucha
    }

    void request()
    {
        const int s = state.load();
        if (s != listening && s != ready) state = requested;
    }

    State getState() const      { return (State) state.load(); }
    float getProgress() const   { return progress.load(); }
    Result getResult() const    { return result; }      // válido cuando state == ready
    void acknowledge()          { state = idle; }

    // midi: tono detectado (-1 si no hay)
    void push (float x, float midi)
    {
        int s = state.load();
        if (s == requested) { start(); s = listening; state = s; }
        if (s != listening) return;

        const float bands[4] = { low.process (x), mudBand.process (x), presence.process (x), air.process (x) };
        blockPower += x * x;
        blockPeak = std::max (blockPeak, std::abs (x));
        for (int i = 0; i < 4; ++i) blockBand[i] += bands[i] * bands[i];

        if (++blockCount >= blockSize) closeBlock (midi);
        if (++total >= (long) (5.0 * fs)) finish();
        progress = (float) total / (float) (5.0 * fs);
    }

private:
    void start()
    {
        low.lowPass (fs, 120.0f);          mudBand.bandPass (fs, 300.0f, 1.0f);
        presence.bandPass (fs, 3500.0f, 0.8f); air.highPass (fs, 8000.0f);
        low.reset(); mudBand.reset(); presence.reset(); air.reset();
        blockSize = (int) (fs * 0.05);
        total = 0; blockCount = blocks = active = 0;
        blockPower = blockPeak = power = peak = 0;
        lowestMidi = 200;
        for (int i = 0; i < 4; ++i) blockBand[i] = band[i] = 0;
    }

    void closeBlock (float midi)
    {
        ++blocks;
        if (blockPower / (double) blockSize > 1.0e-5)      // ignora silencios
        {
            ++active;
            power += blockPower;
            peak = std::max (peak, blockPeak);
            for (int i = 0; i < 4; ++i) band[i] += blockBand[i];
            if (midi > 0) lowestMidi = std::min (lowestMidi, midi);
        }
        blockCount = 0; blockPower = blockPeak = 0;
        for (auto& b : blockBand) b = 0;
    }

    void finish()
    {
        if (active < 20) { state = noSignal; return; }     // menos de 1 s con señal

        const double samples = (double) active * blockSize;
        const float rmsDb = 10.0f * (float) std::log10 (power / samples);
        const float crest = gainToDb (peak) - rmsDb;
        const float mudRatio = (float) std::sqrt (band[1] / power);
        const float airRatio = (float) std::sqrt ((band[2] + band[3]) / power);
        const float silence = 1.0f - (float) active / (float) std::max (1, blocks);

        Result r;
        r.hpf = lowestMidi < 200 ? std::clamp (0.7f * 440.0f * std::pow (2.0f, (lowestMidi - 69) / 12), 50.0f, 150.0f)
                                 : 40.0f;                   // sin tono claro: corte conservador
        r.mud = std::clamp ((mudRatio - 0.4f) * 150.0f, 0.0f, 70.0f);
        r.turbo = std::clamp (65.0f - airRatio * 150.0f, 10.0f, 65.0f);
        r.grip = std::clamp ((crest - 6.0f) * 5.0f, 20.0f, 70.0f);
        r.threshold = std::clamp (rmsDb + 2.0f, -40.0f, -6.0f);
        r.space = std::clamp (12.0f + silence * 40.0f, 10.0f, 35.0f);
        result = r;
        state = ready;                                      // publica el resultado
    }

    std::atomic<int> state { idle };
    std::atomic<float> progress { 0 };
    Result result;
    Biquad low, mudBand, presence, air;
    double fs = 48000, blockPower = 0, power = 0, blockBand[4] {}, band[4] {};
    float blockPeak = 0, peak = 0, lowestMidi = 200;
    long total = 0;
    int blockSize = 2400, blockCount = 0, blocks = 0, active = 0;
};
} // namespace p86
