#pragma once
#include "../PluginProcessor.h"
#include "RetroLookAndFeel.h"

// Tacómetro principal: nivel de salida (con redline) y tira LED de reducción de ganancia
class Tachometer : public juce::Component
{
public:
    void setLevels (float peakDb, float reductionDb);
    void paint (juce::Graphics&) override;

private:
    float needleDb = -48, grDb = 0;
    int redHold = 0;
};

class Panda86Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Panda86Editor (Panda86Processor&);
    ~Panda86Editor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();      // lee los medidores (lo llama el timer)

private:
    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    struct Toggle
    {
        juce::ToggleButton button;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
    };

    void setup (Knob&, const char* id, const char* text);
    void setup (Toggle&, const char* id, const char* text);
    void timerCallback() override { refresh(); }

    Panda86Processor& processor;
    RetroLookAndFeel look;
    Tachometer tach;
    Knob retune, turbo, drift, space, grip, output, hpf, mud, width, duck, threshold;
    Toggle pitchOn, eqOn, chorusOn, reverbOn, compOn;
    juce::ComboBox key, scale;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> keyAttachment, scaleAttachment;
    juce::TextButton autoButton { "AUTO-DRIFT" };
};
