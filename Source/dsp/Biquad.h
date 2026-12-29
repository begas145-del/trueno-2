#pragma once
#include <algorithm>
#include <cmath>

namespace p86
{
constexpr float kPi = 3.14159265358979f;

inline float dbToGain (float db)  { return std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g)   { return 20.0f * std::log10 (std::max (g, 1.0e-9f)); }
// Coeficiente de un suavizador de un polo para una constante de tiempo en segundos
inline float onePole (float seconds, double fs)
{
    return seconds <= 0.0f ? 0.0f : (float) std::exp (-1.0 / (seconds * fs));
}

// Biquad RBJ (forma directa II transpuesta). Sin reservas de memoria.
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    void reset() { z1 = z2 = 0; }

    float process (float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

    void set (float B0, float B1, float B2, float A0, float A1, float A2)
    {
        b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0;
    }

    void highPass (double fs, float f, float q = 0.7071f)
    {
        const float w = 2 * kPi * clampF (fs, f) / (float) fs, c = std::cos (w), al = std::sin (w) / (2 * q);
        set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void lowPass (double fs, float f, float q = 0.7071f)
    {
        const float w = 2 * kPi * clampF (fs, f) / (float) fs, c = std::cos (w), al = std::sin (w) / (2 * q);
        set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void bandPass (double fs, float f, float q)
    {
        const float w = 2 * kPi * clampF (fs, f) / (float) fs, c = std::cos (w), al = std::sin (w) / (2 * q);
        set (al, 0, -al, 1 + al, -2 * c, 1 - al);
    }
    void peak (double fs, float f, float q, float db)
    {
        const float A = std::pow (10.0f, db / 40.0f);
        const float w = 2 * kPi * clampF (fs, f) / (float) fs, c = std::cos (w), al = std::sin (w) / (2 * q);
        set (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    void highShelf (double fs, float f, float db)
    {
        const float A = std::pow (10.0f, db / 40.0f);
        const float w = 2 * kPi * clampF (fs, f) / (float) fs, c = std::cos (w);
        const float k = 2 * std::sqrt (A) * std::sin (w) / std::sqrt (2.0f);
        set (A * ((A + 1) + (A - 1) * c + k), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - k),
             (A + 1) - (A - 1) * c + k, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - k);
    }

    static float clampF (double fs, float f) { return std::clamp (f, 10.0f, (float) fs * 0.45f); }
};
} // namespace p86
