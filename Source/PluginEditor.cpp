#include "PluginEditor.h"

namespace
{
    constexpr int topBarHeight = 40;
    constexpr int bottomPanelHeight = 118;
}

AuroraEQEditor::AuroraEQEditor (AuroraEQProcessor& p)
    : AudioProcessorEditor (&p), proc (p), graph (p)
{
    setLookAndFeel (&lnf);

    addAndMakeVisible (graph);
    graph.onSelectionChanged = [this] (int band) { bindBand (band); };

    // Barra superior
    for (auto r : { 6, 12, 24, 30 })
        rangeBox.addItem (juce::String (juce::CharPointer_UTF8 ("\xc2\xb1 ")) + juce::String (r) + " dB", rangeBox.getNumItems() + 1);
    rangeBox.setSelectedId (2, juce::dontSendNotification);
    rangeBox.onChange = [this]
    {
        static const float ranges[] = { 6.0f, 12.0f, 24.0f, 30.0f };
        graph.setDisplayRange (ranges[juce::jlimit (0, 3, rangeBox.getSelectedId() - 1)]);
    };
    addAndMakeVisible (rangeBox);

    analyzerButton.setToggleState (true, juce::dontSendNotification);
    analyzerButton.onClick = [this] { graph.setAnalyzerVisible (analyzerButton.getToggleState()); };
    addAndMakeVisible (analyzerButton);

    // Panel de banda
    bandLabel.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    bandLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (bandLabel);

    bandOnButton.setClickingTogglesState (true);
    addAndMakeVisible (bandOnButton);

    typeBox.addItemList ({ "Campana", "Low Shelf", "High Shelf", "Low Cut", "High Cut", "Notch", "Band Pass" }, 1);
    addAndMakeVisible (typeBox);

    for (int s = 0; s < eq::numSlopes; ++s)
        slopeBox.addItem (juce::String (eq::slopeDbPerOct[s]) + " dB/oct", s + 1);
    addAndMakeVisible (slopeBox);

    setupKnob (freqKnob, freqLabel, "FRECUENCIA");
    setupKnob (gainKnob, gainLabel, "GANANCIA");
    setupKnob (qKnob, qLabel, "Q");
    setupKnob (outKnob, outLabel, "SALIDA");

    outKnob.setColour (juce::Slider::rotarySliderFillColourId, theme::curve);
    outAtt = std::make_unique<SliderAttachment> (proc.apvts, "out_gain", outKnob);

    bindBand (-1);

    setResizable (true, true);
    setResizeLimits (760, 460, 1800, 1100);
    setSize (980, 600);

    startTimerHz (15);
}

AuroraEQEditor::~AuroraEQEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void AuroraEQEditor::setupKnob (juce::Slider& s, juce::Label& l, const juce::String& name)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 90, 18);
    s.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    addAndMakeVisible (s);

    l.setText (name, juce::dontSendNotification);
    l.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    l.setColour (juce::Label::textColourId, theme::textDim);
    l.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (l);
}

void AuroraEQEditor::bindBand (int band)
{
    if (band == boundBand)
        return;
    boundBand = band;

    // Primero liberamos las conexiones anteriores.
    freqAtt.reset(); gainAtt.reset(); qAtt.reset();
    typeAtt.reset(); slopeAtt.reset(); onAtt.reset();

    const bool valid = band >= 0;
    for (juce::Component* c : { (juce::Component*) &freqKnob, (juce::Component*) &gainKnob, (juce::Component*) &qKnob,
                                (juce::Component*) &typeBox, (juce::Component*) &slopeBox, (juce::Component*) &bandOnButton })
        c->setEnabled (valid);

    if (! valid)
    {
        bandLabel.setText ("Sin banda seleccionada", juce::dontSendNotification);
        bandLabel.setColour (juce::Label::textColourId, theme::textDim);
        typeBox.setText ("", juce::dontSendNotification);
        slopeBox.setText ("", juce::dontSendNotification);
        for (auto* k : { &freqKnob, &gainKnob, &qKnob })
            k->setColour (juce::Slider::rotarySliderFillColourId, theme::textDim);
        repaint();
        return;
    }

    const auto col = theme::bandColour (band);
    bandLabel.setText ("BANDA " + juce::String (band + 1), juce::dontSendNotification);
    bandLabel.setColour (juce::Label::textColourId, col);
    for (auto* k : { &freqKnob, &gainKnob, &qKnob })
        k->setColour (juce::Slider::rotarySliderFillColourId, col);
    bandOnButton.setColour (juce::TextButton::buttonOnColourId, col);

    auto id = [band] (const char* n) { return AuroraEQProcessor::paramID (band, n); };
    freqAtt  = std::make_unique<SliderAttachment> (proc.apvts, id ("freq"), freqKnob);
    gainAtt  = std::make_unique<SliderAttachment> (proc.apvts, id ("gain"), gainKnob);
    qAtt     = std::make_unique<SliderAttachment> (proc.apvts, id ("q"), qKnob);
    typeAtt  = std::make_unique<ComboAttachment> (proc.apvts, id ("type"), typeBox);
    slopeAtt = std::make_unique<ComboAttachment> (proc.apvts, id ("slope"), slopeBox);
    onAtt    = std::make_unique<ButtonAttachment> (proc.apvts, id ("on"), bandOnButton);

    timerCallback();
    repaint();
}

void AuroraEQEditor::timerCallback()
{
    if (boundBand < 0)
        return;

    // Habilitar sólo los controles que tienen sentido para el tipo de filtro.
    const auto bp = proc.getBandParams (boundBand);
    gainKnob.setEnabled (eq::typeUsesGain (bp.type));
    slopeBox.setEnabled (eq::typeUsesSlope (bp.type));
}

void AuroraEQEditor::paint (juce::Graphics& g)
{
    g.fillAll (theme::background);

    // Barra superior
    auto top = getLocalBounds().removeFromTop (topBarHeight).toFloat();
    g.setColour (theme::panel);
    g.fillRect (top);
    g.setColour (theme::text);
    g.setFont (juce::FontOptions (18.0f, juce::Font::bold));
    g.drawText ("AURORA", top.withTrimmedLeft (16.0f), juce::Justification::centredLeft);
    g.setColour (theme::accent);
    g.drawText ("EQ", top.withTrimmedLeft (98.0f), juce::Justification::centredLeft);

    // Panel inferior
    auto bottom = getLocalBounds().removeFromBottom (bottomPanelHeight).toFloat();
    g.setColour (theme::panel);
    g.fillRect (bottom);
    g.setColour (theme::gridStrong);
    g.drawHorizontalLine ((int) bottom.getY(), 0.0f, (float) getWidth());

    // Separador antes de la salida
    g.drawVerticalLine (getWidth() - 120, bottom.getY() + 12.0f, bottom.getBottom() - 12.0f);
}

void AuroraEQEditor::resized()
{
    auto area = getLocalBounds();

    auto top = area.removeFromTop (topBarHeight).reduced (10, 7);
    rangeBox.setBounds (top.removeFromRight (100));
    top.removeFromRight (12);
    analyzerButton.setBounds (top.removeFromRight (110));

    auto bottom = area.removeFromBottom (bottomPanelHeight).reduced (16, 10);
    graph.setBounds (area.reduced (8, 6));

    auto outArea = bottom.removeFromRight (90);
    outLabel.setBounds (outArea.removeFromTop (14));
    outKnob.setBounds (outArea);
    bottom.removeFromRight (30);

    auto left = bottom.removeFromLeft (190);
    bandLabel.setBounds (left.removeFromTop (24));
    left.removeFromTop (4);
    auto row = left.removeFromTop (24);
    bandOnButton.setBounds (row.removeFromLeft (44));
    row.removeFromLeft (6);
    typeBox.setBounds (row);
    left.removeFromTop (6);
    slopeBox.setBounds (left.removeFromTop (24).withTrimmedLeft (50));

    bottom.removeFromLeft (20);
    const int knobW = juce::jmin (110, bottom.getWidth() / 3);
    for (auto [k, l] : { std::pair { &freqKnob, &freqLabel }, { &gainKnob, &gainLabel }, { &qKnob, &qLabel } })
    {
        auto col = bottom.removeFromLeft (knobW);
        l->setBounds (col.removeFromTop (14));
        k->setBounds (col);
    }
}
