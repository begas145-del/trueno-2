#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <BinaryData.h>

namespace pal
{
const juce::Colour white { 0xfff1efe8 }, black { 0xff0d0d0f }, panel { 0xff18181b }, grey { 0xff6d6d72 },
                   red { 0xffd7182a }, green { 0xff4dff88 }, amber { 0xffffb020 }, lcd { 0xff07140c };
}

// Orbitron (licencia SIL OFL, ver Assets/OFL.txt)
inline juce::Font retroFont (float height)
{
    static auto face = juce::Typeface::createSystemTypefaceFor (BinaryData::OrbitronVariable_ttf,
                                                                BinaryData::OrbitronVariable_ttfSize);
    return juce::Font (juce::FontOptions (face).withHeight (height));
}

// Ángulos en radianes, 0 = arriba, sentido horario (convención de JUCE)
constexpr float kDialStart = -2.35f, kDialEnd = 2.35f;

// Dibuja un reloj de tablero: bisel, esfera, marcas, zona roja y aguja
inline void drawDial (juce::Graphics& g, juce::Rectangle<float> area, float value,
                      const juce::StringArray& labels, float redFrom)
{
    const float radius = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f - 2.0f;
    const auto c = area.getCentre();
    auto circle = [&] (float r) { return juce::Rectangle<float> (2 * r, 2 * r).withCentre (c); };
    auto angleOf = [] (float t) { return kDialStart + t * (kDialEnd - kDialStart); };

    g.setGradientFill ({ pal::white, c.x, c.y - radius, pal::grey.darker(), c.x, c.y + radius, false });
    g.fillEllipse (circle (radius));
    g.setColour (pal::black);
    g.fillEllipse (circle (radius * 0.93f));

    juce::Path zone;
    zone.addCentredArc (c.x, c.y, radius * 0.86f, radius * 0.86f, 0, angleOf (redFrom), kDialEnd, true);
    g.setColour (pal::red);
    g.strokePath (zone, juce::PathStrokeType (radius * 0.08f));

    const int major = labels.size() - 1;
    for (int i = 0; i <= major * 5; ++i)
    {
        const float t = (float) i / (float) (major * 5);
        const bool big = i % 5 == 0;
        g.setColour (t >= redFrom ? pal::red.brighter() : pal::white);
        g.drawLine ({ c.getPointOnCircumference (radius * (big ? 0.74f : 0.82f), angleOf (t)),
                      c.getPointOnCircumference (radius * 0.89f, angleOf (t)) }, big ? 2.0f : 0.8f);
    }

    g.setFont (retroFont (juce::jmax (7.0f, radius * 0.13f)));
    g.setColour (pal::white);
    if (radius > 40)
        for (int i = 0; i <= major; ++i)
        {
            const auto p = c.getPointOnCircumference (radius * 0.57f, angleOf ((float) i / (float) major));
            g.drawText (labels[i], juce::Rectangle<float> (34, 14).withCentre (p), juce::Justification::centred, false);
        }

    const float a = angleOf (juce::jlimit (0.0f, 1.0f, value));
    g.setColour (pal::red);
    g.drawLine ({ c.getPointOnCircumference (-radius * 0.15f, a), c.getPointOnCircumference (radius * 0.82f, a) },
                juce::jmax (2.0f, radius * 0.035f));
    g.setColour (pal::panel);
    g.fillEllipse (circle (radius * 0.14f));
    g.setColour (pal::grey);
    g.drawEllipse (circle (radius * 0.14f), 1.5f);
}

class RetroLookAndFeel : public juce::LookAndFeel_V4
{
public:
    RetroLookAndFeel()
    {
        setColour (juce::ComboBox::backgroundColourId, pal::lcd);
        setColour (juce::ComboBox::textColourId, pal::green);
        setColour (juce::ComboBox::outlineColourId, pal::grey);
        setColour (juce::ComboBox::arrowColourId, pal::green);
        setColour (juce::PopupMenu::backgroundColourId, pal::lcd);
        setColour (juce::PopupMenu::textColourId, pal::green);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, pal::red);
        setColour (juce::Slider::textBoxTextColourId, pal::amber);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override  { return retroFont (11); }
    juce::Font getPopupMenuFont() override                 { return retroFont (12); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return retroFont (16).boldened(); }
    juce::Font getLabelFont (juce::Label&) override        { return retroFont (11); }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float, float, juce::Slider& s) override
    {
        const auto labels = s.getName() == "output" ? juce::StringArray { "-18", "-12", "-6", "0", "+6", "+12" }
                                                    : juce::StringArray { "0", "2", "4", "6", "8", "10" };
        drawDial (g, juce::Rectangle<int> (x, y, w, h).toFloat(), pos, labels, 0.8f);
    }

    // Interruptor con piloto LED
    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (1);
        g.setColour (over ? pal::panel.brighter (0.15f) : pal::panel);
        g.fillRoundedRectangle (r, 3);
        g.setColour (pal::grey);
        g.drawRoundedRectangle (r, 3, 1);
        auto led = r.removeFromLeft (22).withSizeKeepingCentre (9, 9);
        g.setColour (b.getToggleState() ? pal::red : pal::red.darker (2.5f));
        g.fillEllipse (led);
        g.setColour (b.getToggleState() ? pal::white : pal::grey);
        g.setFont (retroFont (11));
        g.drawFittedText (b.getButtonText(), r.toNearestInt(), juce::Justification::centredLeft, 1);
    }
};
