#pragma once

#include "PluginProcessor.h"
#include "EQGraph.h"
#include "Theme.h"

class AuroraEQEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AuroraEQEditor (AuroraEQProcessor&);
    ~AuroraEQEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    void timerCallback() override;
    void bindBand (int band);
    void setupKnob (juce::Slider&, juce::Label&, const juce::String& name);

    AuroraEQProcessor& proc;
    AuroraLookAndFeel lnf;

    EQGraph graph;

    juce::ComboBox rangeBox;
    juce::ToggleButton analyzerButton { "Analizador" };

    juce::Label bandLabel;
    juce::TextButton bandOnButton { "ON" };
    juce::ComboBox typeBox, slopeBox;
    juce::Slider freqKnob, gainKnob, qKnob, outKnob;
    juce::Label freqLabel, gainLabel, qLabel, outLabel;

    std::unique_ptr<SliderAttachment> freqAtt, gainAtt, qAtt, outAtt;
    std::unique_ptr<ComboAttachment> typeAtt, slopeAtt;
    std::unique_ptr<ButtonAttachment> onAtt;

    int boundBand = -2;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AuroraEQEditor)
};
