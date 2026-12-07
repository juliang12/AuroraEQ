#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "EQDsp.h"
#include "SpectrumFifo.h"

class AuroraEQProcessor final : public juce::AudioProcessor
{
public:
    AuroraEQProcessor();
    ~AuroraEQProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static juce::String paramID (int band, const juce::String& name)
    {
        return "b" + juce::String (band) + "_" + name;
    }

    // Lee los valores actuales de una banda (seguro desde cualquier hilo).
    eq::BandParams getBandParams (int band) const;
    double getCurrentSampleRate() const { return currentSampleRate.load(); }

    juce::AudioProcessorValueTreeState apvts;
    SpectrumFifo preFifo, postFifo;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    struct BandParamPtrs
    {
        std::atomic<float>* on = nullptr;
        std::atomic<float>* type = nullptr;
        std::atomic<float>* freq = nullptr;
        std::atomic<float>* gain = nullptr;
        std::atomic<float>* q = nullptr;
        std::atomic<float>* slope = nullptr;
    };

    struct BandRuntime
    {
        juce::SmoothedValue<double, juce::ValueSmoothingTypes::Multiplicative> freq, q;
        juce::SmoothedValue<double, juce::ValueSmoothingTypes::Linear> gain;
        eq::Design design;
        int lastType = -1, lastSlope = -1;
        bool wasOn = false;
        std::array<std::array<eq::BiquadState, eq::maxSections>, 2> state {};
    };

    std::array<BandParamPtrs, eq::numBands> params;
    std::array<BandRuntime, eq::numBands> bands;
    std::atomic<float>* outGainParam = nullptr;
    juce::SmoothedValue<float> outGain;
    std::atomic<double> currentSampleRate { 44100.0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AuroraEQProcessor)
};
