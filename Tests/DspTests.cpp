// Pruebas de la cadena sin DAW:  cmake -B build -DPANDA86_TESTS=ON && cmake --build build --target Panda86Tests
#include <cstdio>
#include <vector>
#include "../Source/Engine.h"

static int failures = 0;
static void check (bool ok, const char* what, double value)
{
    std::printf ("%s  %-46s %.3f\n", ok ? "OK   " : "FALLO", what, value);
    failures += ! ok;
}

// "voz" sintética: diente de sierra suavizado
static float voice (double& phase, double f, double fs, float amp)
{
    phase += f / fs; phase -= std::floor (phase);
    float s = 0;
    for (int h = 1; h <= 6; ++h) s += (float) std::sin (2 * p86::kPi * h * phase) / (float) h;
    return amp * s;
}

int main()
{
    for (double fs : { 44100.0, 48000.0, 96000.0 })
        for (double in : { 113.0, 226.0, 452.0 })           // ~La desafinado +46 cents
        {
            p86::PitchCorrector p; p.prepare (fs); p.setParameters (true, 0, 0, 1.0f);
            p86::PitchDetector meter; meter.prepare (fs);
            double ph = 0, sum = 0; int n = 0;
            for (int i = 0; i < (int) (2 * fs); ++i)
            {
                float l = voice (ph, in, fs, 0.3f), r = l;
                p.process (l, r);
                if (meter.push (l) && i > fs / 2 && meter.frequency() > 0) { sum += meter.frequency(); ++n; }
            }
            const double expected = 440.0 * std::pow (2.0, std::round (12 * std::log2 (in / 440.0)) / 12.0);
            const double cents = n ? 1200 * std::log2 (sum / n / expected) : 9999;
            char label[64];
            std::snprintf (label, sizeof label, "autotune %.0f Hz @ %.0f (error en cents)", in, fs);
            check (std::abs (cents) < 8, label, cents);
        }

    // Cadena completa al máximo: nada de NaN ni picos por encima del techo
    {
        p86::Engine e; p86::Settings s;
        s.turbo = s.drift = s.width = s.space = s.grip = 100; s.output = 12;
        e.setSettings (s); e.prepare (48000);
        double ph = 0; float peak = 0; bool finite = true;
        for (int i = 0; i < 48000 * 3; ++i)
        {
            float l = voice (ph, 220, 48000, (i / 12000) % 2 ? 0.9f : 0.05f), r = l;
            e.process (l, r);
            finite = finite && std::isfinite (l) && std::isfinite (r);
            peak = std::max ({ peak, std::abs (l), std::abs (r) });
        }
        check (finite, "salida finita", 0);
        check (peak <= 0.9662f, "pico máximo (techo 0.966)", peak);
    }

    // AUTO-DRIFT con señal y con silencio
    for (float amp : { 0.25f, 0.0f })
    {
        p86::Engine e; e.prepare (48000); e.autoDrift.request();
        double ph = 0;
        for (int i = 0; i < 48000 * 5 + 100; ++i) { float l = voice (ph, 180, 48000, amp), r = l; e.process (l, r); }
        const auto st = e.autoDrift.getState();
        check (st == (amp > 0 ? p86::AutoDrift::ready : p86::AutoDrift::noSignal),
               amp > 0 ? "AUTO-DRIFT con señal" : "AUTO-DRIFT en silencio", (double) st);
        if (amp > 0)
        {
            const auto r = e.autoDrift.getResult();
            std::printf ("      hpf %.0f  mud %.0f  turbo %.0f  grip %.0f  umbral %.1f  space %.0f\n",
                         r.hpf, r.mud, r.turbo, r.grip, r.threshold, r.space);
        }
    }
    return failures == 0 ? 0 : 1;
}
