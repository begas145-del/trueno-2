#pragma once
#include <vector>
#include "Biquad.h"

namespace p86
{
// Detector YIN sobre una señal mono decimada a ~12 kHz (fuentes monofónicas).
class PitchDetector
{
public:
    void prepare (double sampleRate)
    {
        step = std::max (1, (int) std::lround (sampleRate / 12000.0));
        fsDec = sampleRate / step;
        tauMin = (int) (fsDec / 1000.0);
        tauMax = (int) (fsDec / 70.0) + 1;
        for (auto& f : aa) { f.lowPass (sampleRate, (float) (fsDec * 0.4)); f.reset(); }
        ring.assign ((size_t) (kWindow + tauMax + 1), 0.0f);
        frame = ring;
        diff.assign ((size_t) (tauMax + 1), 0.0f);
        pos = count = phase = 0;
        f0 = 0;
    }

    // Devuelve true cuando hay una estimación nueva
    bool push (float x)
    {
        x = aa[1].process (aa[0].process (x));
        if (++phase < step) return false;
        phase = 0;
        ring[(size_t) pos] = x;
        pos = (pos + 1) % (int) ring.size();
        if (++count < kHop) return false;
        count = 0;
        analyse();
        return true;
    }

    float frequency() const { return f0; }   // 0 = sin tono

private:
    void analyse()
    {
        const int n = (int) ring.size();
        float energy = 0;
        for (int i = 0; i < n; ++i) { frame[(size_t) i] = ring[(size_t) ((pos + i) % n)]; energy += frame[(size_t) i] * frame[(size_t) i]; }
        f0 = 0;
        if (energy / (float) n < 1.0e-5f) return;            // puerta: -50 dBFS

        float running = 0;
        diff[0] = 1;
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            float d = 0;
            for (int i = 0; i < kWindow; ++i) { const float e = frame[(size_t) i] - frame[(size_t) (i + tau)]; d += e * e; }
            running += d;
            diff[(size_t) tau] = running > 0 ? d * (float) tau / running : 1.0f;
        }
        for (int tau = std::max (2, tauMin); tau < tauMax; ++tau)
        {
            if (diff[(size_t) tau] >= 0.15f) continue;
            while (tau + 1 < tauMax && diff[(size_t) tau + 1] < diff[(size_t) tau]) ++tau;
            const float a = diff[(size_t) tau - 1], b = diff[(size_t) tau], c = diff[(size_t) tau + 1];
            const float den = a - 2 * b + c;
            const float shift = std::abs (den) > 1.0e-9f ? 0.5f * (a - c) / den : 0.0f;
            f0 = (float) (fsDec / (tau + shift));
            return;
        }
    }

    static constexpr int kWindow = 512, kHop = 64;
    Biquad aa[2];
    std::vector<float> ring, frame, diff;
    double fsDec = 12000;
    int step = 4, tauMin = 12, tauMax = 172, pos = 0, count = 0, phase = 0;
    float f0 = 0;
};

// Desplazador de tono síncrono con el periodo: salta periodos enteros con crossfade.
class PitchShifter
{
public:
    void prepare (double sampleRate)
    {
        maxPeriod = (float) (sampleRate / 70.0);
        minDelay = 0.4f * maxPeriod + 4.0f;
        latency = (int) (minDelay + 0.6f * (float) (sampleRate / 200.0));
        for (auto& b : buf) b.assign (kSize, 0.0f);
        write = 0; delay = oldDelay = (float) latency; fade = fadeLen = 0;
    }

    int getLatency() const { return latency; }

    void process (float& l, float& r, float ratio, float period, bool bypass)
    {
        buf[0][(size_t) write] = l;
        buf[1][(size_t) write] = r;
        period = std::clamp (period, 16.0f, maxPeriod);

        if (bypass)
        {
            ratio = 1.0f;
            if (fade == 0 && std::abs (delay - (float) latency) > 0.5f) jump ((float) latency, 256);
        }
        else if (fade == 0)
        {
            const int len = (int) std::min (period * 0.75f, 512.0f);
            if (delay < minDelay)
                jump (delay + period, len);
            else if (delay > minDelay + 1.25f * period)
                jump (delay - period * std::max (1.0f, std::floor ((delay - minDelay) / period)), len);
        }

        float out[2];
        for (int ch = 0; ch < 2; ++ch)
        {
            out[ch] = read (ch, delay);
            if (fade > 0)
            {
                const float g = (float) fade / (float) fadeLen;        // 1 -> 0
                out[ch] += g * (read (ch, oldDelay) - out[ch]);
            }
        }
        delay += 1.0f - ratio;
        if (fade > 0) { oldDelay += 1.0f - ratio; --fade; }
        write = (write + 1) & (kSize - 1);
        l = out[0];
        r = out[1];
    }

private:
    void jump (float target, int len) { oldDelay = delay; delay = target; fade = fadeLen = std::max (8, len); }

    float read (int ch, float d) const
    {
        const float p = (float) write - std::max (d, 2.0f) + (float) kSize;
        const int i = (int) p;
        const float t = p - (float) i;
        auto at = [&] (int k) { return buf[ch][(size_t) (k & (kSize - 1))]; };
        const float a = at (i - 1), b = at (i), c = at (i + 1), e = at (i + 2);
        return b + 0.5f * t * (c - a + t * (2 * a - 5 * b + 4 * c - e + t * (3 * (b - c) + e - a)));
    }

    static constexpr int kSize = 1 << 14;
    std::vector<float> buf[2];
    int write = 0, latency = 0, fade = 0, fadeLen = 0;
    float delay = 0, oldDelay = 0, minDelay = 0, maxPeriod = 0;
};

class PitchCorrector
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        detector.prepare (fs);
        shifter.prepare (fs);
        correction = goal = 0; period = (float) (fs / 200.0);
        heldNote = -1; detectedMidi = -1;
    }

    // key: 0 = Do ... 11 = Si.  scale: ver lista en los parámetros.  retune: 0 natural, 1 robótico
    void setParameters (bool isOn, int key, int scale, float retune)
    {
        on = isOn; root = key; scaleIndex = std::clamp (scale, 0, 5);
        const float t = 1.0f - std::clamp (retune, 0.0f, 1.0f);
        coeff = onePole (0.4f * t * t + 0.001f, fs);
    }

    void process (float& l, float& r)
    {
        if (detector.push (0.5f * (l + r))) update (detector.frequency());
        correction = goal + coeff * (correction - goal);
        const float ratio = std::clamp (std::pow (2.0f, correction / 12.0f), 0.7f, 1.42f);
        shifter.process (l, r, ratio, period, ! on);
    }

    int   getLatency() const     { return shifter.getLatency(); }
    float getDetected() const    { return detectedMidi; }          // -1 = sin tono
    int   getTarget() const      { return heldNote; }

private:
    bool allowed (int note) const
    {
        static constexpr int masks[6] = { 0xFFF,            // cromática
                                          0xAB5,            // mayor
                                          0x5AD,            // menor natural
                                          0x9AD,            // menor armónica
                                          0x295,            // pentatónica mayor
                                          0x4A9 };          // pentatónica menor
        return (masks[scaleIndex] >> (((note - root) % 12 + 12) % 12)) & 1;
    }

    void update (float f)
    {
        if (f <= 0) { goal = 0; detectedMidi = -1; heldNote = -1; return; }
        period = (float) fs / f;
        detectedMidi = 69.0f + 12.0f * std::log2 (f / 440.0f);

        int best = -1;
        const int centre = (int) std::lround (detectedMidi);
        for (int n = centre - 3; n <= centre + 3; ++n)
            if (allowed (n) && (best < 0 || std::abs (n - detectedMidi) < std::abs (best - detectedMidi)))
                best = n;

        // histéresis para que no parpadee entre dos notas
        if (heldNote < 0 || ! allowed (heldNote)
            || std::abs (best - detectedMidi) + 0.15f < std::abs (heldNote - detectedMidi))
            heldNote = best;

        goal = (float) heldNote - detectedMidi;
    }

    PitchDetector detector;
    PitchShifter shifter;
    double fs = 48000;
    bool on = true;
    int root = 0, scaleIndex = 0, heldNote = -1;
    float coeff = 0, correction = 0, goal = 0, period = 240, detectedMidi = -1;
};
} // namespace p86
