#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"

class Panda86Processor : public juce::AudioProcessor, private juce::Timer
{
public:
    Panda86Processor();
    ~Panda86Processor() override { stopTimer(); }

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                    { return true; }
    const juce::String getName() const override        { return "PANDA 86"; }
    bool acceptsMidi() const override                  { return false; }
    bool producesMidi() const override                 { return false; }
    double getTailLengthSeconds() const override       { return 4.0; }
    int getNumPrograms() override                      { return 1; }
    int getCurrentProgram() override                   { return 0; }
    void setCurrentProgram (int) override              {}
    const juce::String getProgramName (int) override   { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;

    // Lecturas para la interfaz
    std::atomic<float> meterPeak { 0 }, meterReduction { 0 }, detectedNote { -1 };
    std::atomic<int> targetNote { -1 };
    p86::AutoDrift& autoDrift() { return engine.autoDrift; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    p86::Settings readSettings() const;
    void timerCallback() override;      // aplica AUTO-DRIFT en el hilo de mensajes

    p86::Engine engine;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Panda86Processor)
};
