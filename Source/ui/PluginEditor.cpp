#include "PluginEditor.h"

static const char* const kNotes[12] = { "DO", "DO#", "RE", "RE#", "MI", "FA", "FA#", "SOL", "SOL#", "LA", "LA#", "SI" };

void Tachometer::setLevels (float peakDb, float reductionDb)
{
    needleDb = juce::jmax (peakDb, needleDb - 1.5f);          // sube al instante, cae suave
    needleDb = juce::jlimit (-48.0f, 6.0f, needleDb);
    grDb += (reductionDb - grDb) * 0.5f;
    redHold = peakDb > -0.3f ? 30 : juce::jmax (0, redHold - 1);
    repaint();
}

void Tachometer::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    auto leds = area.removeFromBottom (34);
    auto dial = area.withSizeKeepingCentre (area.getHeight(), area.getHeight());

    // Escala no lineal: más resolución cerca de 0 dBFS
    static constexpr float marks[] = { -48, -36, -24, -18, -12, -9, -6, -3, 0, 6 };
    float t = 0;
    for (int i = 0; i < 9; ++i)
        if (needleDb > marks[i])
            t = ((float) i + juce::jmin (1.0f, (needleDb - marks[i]) / (marks[i + 1] - marks[i]))) / 9.0f;

    drawDial (g, dial, t, { "48", "36", "24", "18", "12", "9", "6", "3", "0", "+6" }, 7.0f / 9.0f);

    g.setColour (pal::grey);
    g.setFont (retroFont (10));
    g.drawText ("dBFS  OUTPUT", dial.withSizeKeepingCentre (120, 14).translated (0, dial.getHeight() * 0.17f),
                juce::Justification::centred);
    g.setColour (redHold > 0 ? pal::red.brighter() : pal::red.darker (2.0f));
    g.drawText ("REDLINE", dial.withSizeKeepingCentre (120, 14).translated (0, dial.getHeight() * 0.33f),
                juce::Justification::centred);

    g.setColour (pal::white);
    g.drawText ("GRIP  GR", leds.removeFromLeft (80), juce::Justification::centredLeft);
    const float w = leds.getWidth() / 18.0f;
    for (int i = 0; i < 18; ++i)
    {
        const auto on = i < 12 ? pal::amber : pal::red;
        g.setColour (grDb > (float) i + 0.5f ? on : pal::amber.darker (3.0f));
        g.fillRect (leds.getX() + (float) i * w, leds.getCentreY() - 7, w - 3, 14.0f);
    }
}

Panda86Editor::Panda86Editor (Panda86Processor& p) : AudioProcessorEditor (&p), processor (p)
{
    setLookAndFeel (&look);

    setup (retune, "retune", "RETUNE");     setup (turbo, "turbo", "AIRE");
    setup (drift, "drift", "DRIFT");        setup (space, "space", "SPACE");
    setup (grip, "grip", "GRIP");           setup (output, "output", "SALIDA dB");
    setup (hpf, "hpf", "PASO ALTO");        setup (mud, "mud", "ANTI-BARRO");
    setup (width, "width", "WIDTH");        setup (duck, "duck", "DUCKING");
    setup (threshold, "threshold", "UMBRAL dB");

    setup (pitchOn, "pitchOn", "RPM");      setup (eqOn, "eqOn", "TURBO");
    setup (chorusOn, "chorusOn", "DRIFT");  setup (reverbOn, "reverbOn", "TOFU");
    setup (compOn, "compOn", "GRIP");

    for (auto [box, id] : { std::pair<juce::ComboBox*, const char*> { &key, "key" }, { &scale, "scale" } })
    {
        auto* choice = dynamic_cast<juce::AudioParameterChoice*> (processor.apvts.getParameter (id));
        box->addItemList (choice->choices, 1);
        addAndMakeVisible (*box);
    }
    keyAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "key", key);
    scaleAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "scale", scale);

    autoButton.setColour (juce::TextButton::buttonColourId, pal::red);
    autoButton.setColour (juce::TextButton::textColourOffId, pal::white);
    autoButton.onClick = [this] { processor.autoDrift().request(); };
    addAndMakeVisible (autoButton);
    addAndMakeVisible (tach);

    setSize (1000, 660);
    startTimerHz (30);
}

Panda86Editor::~Panda86Editor() { setLookAndFeel (nullptr); }

void Panda86Editor::setup (Knob& k, const char* id, const char* text)
{
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
    k.slider.setName (id);
    k.label.setText (text, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setColour (juce::Label::textColourId, pal::white);
    addAndMakeVisible (k.slider);
    addAndMakeVisible (k.label);
    k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processor.apvts, id, k.slider);
    k.slider.setDoubleClickReturnValue (true, processor.apvts.getParameter (id)->convertFrom0to1 (
                                                  processor.apvts.getParameter (id)->getDefaultValue()));
}

void Panda86Editor::setup (Toggle& t, const char* id, const char* text)
{
    t.button.setButtonText (text);
    addAndMakeVisible (t.button);
    t.attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (processor.apvts, id, t.button);
}

void Panda86Editor::resized()
{
    autoButton.setBounds (790, 16, 190, 44);
    tach.setBounds (320, 88, 360, 304);

    auto place = [] (Knob& k, juce::Rectangle<int> r)
    {
        k.label.setBounds (r.removeFromTop (15));
        k.slider.setBounds (r);
    };
    place (output, { 760, 100, 210, 210 });

    Toggle* toggles[] = { &pitchOn, &eqOn, &chorusOn, &reverbOn, &compOn };
    Knob* mains[] = { &retune, &turbo, &drift, &space, &grip };
    for (int i = 0; i < 5; ++i)
    {
        const int x = i * 200;
        toggles[i]->button.setBounds (x + 45, 408, 110, 24);
        place (*mains[i], { x + 30, 436, 140, 132 });
    }
    key.setBounds (30, 586, 62, 26);
    scale.setBounds (96, 586, 78, 26);
    place (hpf, { 208, 568, 92, 86 });
    place (mud, { 300, 568, 92, 86 });
    place (width, { 454, 568, 92, 86 });
    place (duck, { 654, 568, 92, 86 });
    place (threshold, { 854, 568, 92, 86 });
}

void Panda86Editor::paint (juce::Graphics& g)
{
    // Carrocería "panda": blanco arriba, franja roja, negro abajo
    g.fillAll (pal::black);
    g.setColour (pal::white);
    g.fillRect (0, 0, getWidth(), 76);
    g.setColour (pal::red);
    g.fillRect (0, 76, getWidth(), 5);

    g.setColour (pal::black);
    g.setFont (retroFont (34).boldened());
    g.drawText ("PANDA 86", 24, 10, 300, 40, juce::Justification::centredLeft);
    g.setFont (retroFont (11));
    g.drawText ("TOUGE VOCAL STRIP  //  TWIN CAM DSP", 26, 50, 400, 16, juce::Justification::centredLeft);

    g.setColour (pal::panel);
    g.fillRoundedRectangle (16, 100, 290, 280, 8);
    g.fillRoundedRectangle (694, 100, 290, 280, 8);
    for (int i = 0; i < 5; ++i)
        g.fillRoundedRectangle ((float) (i * 200 + 6), 400.0f, 188.0f, 254.0f, 8.0f);

    // Pantalla LCD
    g.setColour (pal::lcd);
    g.fillRoundedRectangle (28, 112, 266, 256, 5);

    auto line = [&g] (const juce::String& text, int y, float size, juce::Colour colour)
    {
        g.setColour (colour);
        g.setFont (retroFont (size));
        g.drawText (text, 40, y, 242, (int) size + 6, juce::Justification::centred);
    };
    auto name = [] (int midi) { return juce::String (kNotes[midi % 12]) + juce::String (midi / 12 - 1); };

    const float detected = processor.detectedNote.load();
    const int target = processor.targetNote.load();
    const bool tracking = detected >= 0 && target >= 0;
    line ("NOTA OBJETIVO", 128, 11, pal::green.darker());
    line (tracking ? name (target) : "--", 148, 52, pal::green);
    line (tracking ? juce::String (juce::roundToInt ((detected - (float) target) * 100)) + " cents" : "SIN TONO",
          216, 13, pal::amber);

    auto& a = processor.autoDrift();
    const auto state = a.getState();
    const bool busy = state == p86::AutoDrift::requested || state == p86::AutoDrift::listening;
    const float progress = busy ? a.getProgress() : 0.0f;
    line (busy ? "ESCUCHANDO..." : state == p86::AutoDrift::noSignal ? juce::String::fromUTF8 ("SIN SEÑAL")
                                                                     : "AUTO-DRIFT LISTO",
          284, 13, busy ? pal::amber : pal::green);
    for (int i = 0; i < 20; ++i)
    {
        g.setColour (progress * 20 > (float) i ? pal::amber : pal::amber.darker (3.0f));
        g.fillRect (52 + i * 11, 312, 8, 16);
    }
    line ("PLAY + AUTO-DRIFT (5 s)", 340, 9, pal::green.darker());
}

void Panda86Editor::refresh()
{
    tach.setLevels (juce::Decibels::gainToDecibels (processor.meterPeak.exchange (0.0f), -60.0f),
                    processor.meterReduction.load());
    repaint (16, 100, 290, 280);
}
