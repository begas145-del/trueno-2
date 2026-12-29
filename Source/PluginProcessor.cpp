#include "PluginProcessor.h"
#include "ui/PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

Panda86Processor::Panda86Processor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PANDA86", createLayout())
{
    startTimerHz (15);
}

APVTS::ParameterLayout Panda86Processor::createLayout()
{
    APVTS::ParameterLayout l;
    auto toggle = [&l] (const char* id, const char* name)
    { l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, true)); };
    auto knob = [&l] (const char* id, const char* name, float lo, float hi, float def)
    { l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name,
                                                          juce::NormalisableRange<float> (lo, hi, 0.1f), def)); };
    auto choice = [&l] (const char* id, const char* name, juce::StringArray items)
    { l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, items, 0)); };

    toggle ("pitchOn", "Pitch On");
    choice ("key", "Tonalidad", { "Do", "Do#", "Re", "Re#", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si" });
    choice ("scale", "Escala", { juce::String::fromUTF8 ("Cromática"), "Mayor", "Menor", juce::String::fromUTF8 ("Menor armónica"),
                                 "Penta mayor", "Penta menor" });
    knob ("retune", "RPM / Retune", 0, 100, 50);
    toggle ("eqOn", "EQ On");
    knob ("turbo", "Turbo / Aire", 0, 100, 35);
    knob ("hpf", "Paso alto (Hz)", 20, 200, 80);
    knob ("mud", "Anti-barro", 0, 100, 30);
    toggle ("chorusOn", "Chorus On");
    knob ("drift", "Drift", 0, 100, 20);
    knob ("width", "Width", 0, 100, 50);
    toggle ("reverbOn", "Reverb On");
    knob ("space", "Tofu / Space", 0, 100, 18);
    knob ("duck", "Ducking", 0, 100, 50);
    toggle ("compOn", "Comp On");
    knob ("grip", "Grip", 0, 100, 40);
    knob ("threshold", "Umbral (dB)", -48, 0, -18);
    knob ("output", "Salida (dB)", -18, 12, 0);
    return l;
}

p86::Settings Panda86Processor::readSettings() const
{
    auto v = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    p86::Settings s;
    s.pitchOn = v ("pitchOn") > 0.5f;   s.eqOn = v ("eqOn") > 0.5f;   s.chorusOn = v ("chorusOn") > 0.5f;
    s.reverbOn = v ("reverbOn") > 0.5f; s.compOn = v ("compOn") > 0.5f;
    s.key = (int) v ("key");            s.scale = (int) v ("scale");
    s.retune = v ("retune");  s.hpf = v ("hpf");     s.mud = v ("mud");       s.turbo = v ("turbo");
    s.drift = v ("drift");    s.width = v ("width"); s.space = v ("space");   s.duck = v ("duck");
    s.grip = v ("grip");      s.threshold = v ("threshold");                  s.output = v ("output");
    return s;
}

void Panda86Processor::prepareToPlay (double sampleRate, int)
{
    engine.setSettings (readSettings());
    engine.prepare (sampleRate);
    engine.setSettings (readSettings());
    setLatencySamples (engine.pitch.getLatency());
}

bool Panda86Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo()
        && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

void Panda86Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    if (buffer.getNumChannels() < 2) return;

    engine.setSettings (readSettings());
    const bool monoIn = getTotalNumInputChannels() == 1;
    auto* left = buffer.getWritePointer (0);
    auto* right = buffer.getWritePointer (1);
    float peak = 0, reduction = 0;

    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        float l = left[i], r = monoIn ? left[i] : right[i];
        if (! std::isfinite (l)) l = 0;
        if (! std::isfinite (r)) r = 0;
        peak = std::max (peak, engine.process (l, r));
        reduction = std::max (reduction, engine.comp.getReductionDb());
        left[i] = l;
        right[i] = r;
    }

    // se queda con el máximo hasta que la interfaz lo lea
    meterPeak = std::max (meterPeak.load(), peak);
    meterReduction = readSettings().compOn ? reduction : 0.0f;
    detectedNote = engine.pitch.getDetected();
    targetNote = engine.pitch.getTarget();
}

void Panda86Processor::timerCallback()
{
    auto& a = engine.autoDrift;
    if (a.getState() != p86::AutoDrift::ready) return;

    const auto r = a.getResult();
    auto set = [this] (const char* id, float value)
    {
        auto* p = apvts.getParameter (id);
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (value));
        p->endChangeGesture();
    };
    set ("hpf", r.hpf);     set ("mud", r.mud);             set ("turbo", r.turbo);
    set ("grip", r.grip);   set ("threshold", r.threshold); set ("space", r.space);
    set ("eqOn", 1);        set ("compOn", 1);              set ("reverbOn", 1);
    a.acknowledge();
}

void Panda86Processor::getStateInformation (juce::MemoryBlock& data)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, data);
}

void Panda86Processor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* Panda86Processor::createEditor() { return new Panda86Editor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Panda86Processor(); }
