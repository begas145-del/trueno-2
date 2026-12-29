#pragma once
#include <vector>
#include "Biquad.h"

namespace p86
{
// Chorus estéreo de dos voces por canal con control de anchura M/S
class Chorus
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        size = (int) (fs * 0.05) + 4;
        for (auto& b : buf) b.assign ((size_t) size, 0.0f);
        write = 0; ph1 = ph2 = 0;
        smooth = onePole (0.02f, fs);
        mix = mixGoal;
    }

    void setParameters (float drift, float widthAmount) { mixGoal = drift; width = widthAmount; }

    void process (float& l, float& r)
    {
        buf[0][(size_t) write] = l;
        buf[1][(size_t) write] = r;
        mix = mixGoal + smooth * (mix - mixGoal);
        float wet[2];
        for (int c = 0; c < 2; ++c)
        {
            const float off = c == 0 ? 0.0f : 0.25f;
            wet[c] = 0.5f * (tap (c, 0.011f + 0.0035f * std::sin (2 * kPi * (ph1 + off)))
                           + tap (c, 0.017f + 0.0030f * std::sin (2 * kPi * (ph2 - off))));
        }
        const float mid = 0.5f * (wet[0] + wet[1]);
        const float side = 0.5f * (wet[0] - wet[1]) * 2.0f * width;
        l = l * (1.0f - 0.3f * mix) + 0.7f * mix * (mid + side);
        r = r * (1.0f - 0.3f * mix) + 0.7f * mix * (mid - side);

        ph1 += 0.37f / (float) fs; if (ph1 >= 1) ph1 -= 1;
        ph2 += 0.61f / (float) fs; if (ph2 >= 1) ph2 -= 1;
        write = (write + 1) % size;
    }

private:
    float tap (int c, float seconds) const
    {
        float p = (float) write - seconds * (float) fs;
        if (p < 0) p += (float) size;
        const int i = (int) p;
        const float t = p - (float) i;
        return buf[c][(size_t) (i % size)] * (1 - t) + buf[c][(size_t) ((i + 1) % size)] * t;
    }

    std::vector<float> buf[2];
    double fs = 48000;
    int size = 0, write = 0;
    float ph1 = 0, ph2 = 0, mix = 0, mixGoal = 0, width = 0.5f, smooth = 0;
};
} // namespace p86
