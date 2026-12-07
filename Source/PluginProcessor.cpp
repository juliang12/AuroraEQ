#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    juce::NormalisableRange<float> logRange (float minV, float maxV)
    {
        return { minV, maxV,
                 [] (float s, float e, float n) { return s * std::pow (e / s, n); },
                 [] (float s, float e, float v) { return std::log (v / s) / std::log (e / s); },
                 [] (float s, float e, float v) { return juce::jlimit (s, e, v); } };
    }

    juce::String freqToText (float hz, int)
    {
        if (hz >= 1000.0f)
            return juce::String (hz / 1000.0f, hz >= 10000.0f ? 1 : 2) + " kHz";
        return juce::String (hz, hz < 100.0f ? 1 : 0) + " Hz";
    }

    float textToFreq (const juce::String& t)
    {
        auto v = t.getFloatValue();
        if (t.containsIgnoreCase ("k"))
            v *= 1000.0f;
        return v;
    }

    juce::String gainToText (float db, int)
    {
        return (db > 0.0f ? "+" : "") + juce::String (db, 1) + " dB";
    }

    const juce::StringArray typeNames { "Campana", "Low Shelf", "High Shelf", "Low Cut",
                                        "High Cut", "Notch", "Band Pass" };

    juce::StringArray slopeNames()
    {
        juce::StringArray s;
        for (auto db : eq::slopeDbPerOct)
            s.add (juce::String (db) + " dB/oct");
        return s;
    }

    constexpr float defaultFreqs[eq::numBands] = { 50, 120, 300, 700, 1500, 3500, 8000, 15000 };
}

//==============================================================================
AuroraEQProcessor::AuroraEQProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "AuroraEQ", createLayout())
{
    for (int b = 0; b < eq::numBands; ++b)
    {
        auto& p = params[(size_t) b];
        p.on    = apvts.getRawParameterValue (paramID (b, "on"));
        p.type  = apvts.getRawParameterValue (paramID (b, "type"));
        p.freq  = apvts.getRawParameterValue (paramID (b, "freq"));
        p.gain  = apvts.getRawParameterValue (paramID (b, "gain"));
        p.q     = apvts.getRawParameterValue (paramID (b, "q"));
        p.slope = apvts.getRawParameterValue (paramID (b, "slope"));
    }
    outGainParam = apvts.getRawParameterValue ("out_gain");
}

juce::AudioProcessorValueTreeState::ParameterLayout AuroraEQProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    for (int b = 0; b < eq::numBands; ++b)
    {
        const auto prefix = "Banda " + juce::String (b + 1) + " ";
        auto group = std::make_unique<juce::AudioProcessorParameterGroup> (
            "band" + juce::String (b), "Banda " + juce::String (b + 1), "|");

        group->addChild (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID { paramID (b, "on"), 1 }, prefix + "Activa", false));

        group->addChild (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { paramID (b, "type"), 1 }, prefix + "Tipo", typeNames, 0));

        group->addChild (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { paramID (b, "freq"), 1 }, prefix + "Frecuencia",
            logRange (20.0f, 20000.0f), defaultFreqs[b],
            juce::AudioParameterFloatAttributes()
                .withLabel ("Hz")
                .withStringFromValueFunction (freqToText)
                .withValueFromStringFunction (textToFreq)));

        group->addChild (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { paramID (b, "gain"), 1 }, prefix + "Ganancia",
            juce::NormalisableRange<float> (-30.0f, 30.0f, 0.01f), 0.0f,
            juce::AudioParameterFloatAttributes()
                .withLabel ("dB")
                .withStringFromValueFunction (gainToText)));

        group->addChild (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { paramID (b, "q"), 1 }, prefix + "Q",
            logRange (0.1f, 18.0f), 1.0f,
            juce::AudioParameterFloatAttributes()
                .withStringFromValueFunction ([] (float v, int) { return juce::String (v, 2); })));

        group->addChild (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { paramID (b, "slope"), 1 }, prefix + "Pendiente", slopeNames(), 1));

        layout.add (std::move (group));
    }

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "out_gain", 1 }, "Salida",
        juce::NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f,
        juce::AudioParameterFloatAttributes()
            .withLabel ("dB")
            .withStringFromValueFunction (gainToText)));

    return layout;
}

eq::BandParams AuroraEQProcessor::getBandParams (int band) const
{
    const auto& p = params[(size_t) band];
    eq::BandParams bp;
    bp.enabled    = p.on->load() > 0.5f;
    bp.type       = (eq::FilterType) juce::jlimit (0, eq::numTypes - 1, (int) p.type->load());
    bp.freq       = p.freq->load();
    bp.gainDb     = p.gain->load();
    bp.q          = p.q->load();
    bp.slopeIndex = juce::jlimit (0, eq::numSlopes - 1, (int) p.slope->load());
    return bp;
}

//==============================================================================
void AuroraEQProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate.store (sampleRate);

    for (int b = 0; b < eq::numBands; ++b)
    {
        auto& rt = bands[(size_t) b];
        const auto bp = getBandParams (b);
        rt.freq.reset (sampleRate, 0.04);
        rt.q.reset (sampleRate, 0.04);
        rt.gain.reset (sampleRate, 0.04);
        rt.freq.setCurrentAndTargetValue (bp.freq);
        rt.q.setCurrentAndTargetValue (bp.q);
        rt.gain.setCurrentAndTargetValue (bp.gainDb);
        rt.lastType = rt.lastSlope = -1;
        rt.wasOn = false;
        for (auto& ch : rt.state)
            for (auto& s : ch)
                s.reset();
    }

    outGain.reset (sampleRate, 0.05);
    outGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (outGainParam->load()));
}

bool AuroraEQProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

void AuroraEQProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numChannels = juce::jmin (getTotalNumOutputChannels(), getTotalNumInputChannels(), 2);
    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    preFifo.push (buffer, numChannels, numSamples);

    const double sr = getSampleRate();

    // 1) Actualizar objetivos de suavizado y detectar cambios de tipo/pendiente.
    std::array<bool, eq::numBands> active {};
    std::array<bool, eq::numBands> needsDesign {};
    std::array<eq::BandParams, eq::numBands> bp;

    for (int b = 0; b < eq::numBands; ++b)
    {
        auto& rt = bands[(size_t) b];
        bp[(size_t) b] = getBandParams (b);
        const auto& p = bp[(size_t) b];

        if (! p.enabled)
        {
            rt.wasOn = false;
            continue;
        }

        if (! rt.wasOn)
        {
            // Al activar una banda arrancamos sin rampa y con el estado limpio.
            rt.freq.setCurrentAndTargetValue (p.freq);
            rt.q.setCurrentAndTargetValue (p.q);
            rt.gain.setCurrentAndTargetValue (p.gainDb);
            for (auto& ch : rt.state)
                for (auto& s : ch)
                    s.reset();
            rt.wasOn = true;
            needsDesign[(size_t) b] = true;
        }

        rt.freq.setTargetValue (p.freq);
        rt.q.setTargetValue (p.q);
        rt.gain.setTargetValue (p.gainDb);

        if ((int) p.type != rt.lastType || p.slopeIndex != rt.lastSlope)
        {
            if (rt.lastType != -1 && (int) p.type != rt.lastType)
                for (auto& ch : rt.state)
                    for (auto& s : ch)
                        s.reset();
            rt.lastType = (int) p.type;
            rt.lastSlope = p.slopeIndex;
            needsDesign[(size_t) b] = true;
        }

        active[(size_t) b] = true;
    }

    // 2) Procesar en sub-bloques de 32 muestras, recalculando coeficientes
    //    sólo mientras algún parámetro está en rampa (sin "zipper noise").
    constexpr int chunk = 32;
    for (int start = 0; start < numSamples; start += chunk)
    {
        const int len = juce::jmin (chunk, numSamples - start);

        for (int b = 0; b < eq::numBands; ++b)
        {
            if (! active[(size_t) b])
                continue;

            auto& rt = bands[(size_t) b];
            const bool smoothing = rt.freq.isSmoothing() || rt.q.isSmoothing() || rt.gain.isSmoothing();

            if (smoothing || needsDesign[(size_t) b])
            {
                auto p = bp[(size_t) b];
                p.freq   = rt.freq.skip (len);
                p.q      = rt.q.skip (len);
                p.gainDb = rt.gain.skip (len);
                rt.design = eq::designBand (p, sr);
                needsDesign[(size_t) b] = false;
            }

            const int nSec = rt.design.numSections;
            for (int ch = 0; ch < numChannels; ++ch)
            {
                auto* d = buffer.getWritePointer (ch, start);
                auto& st = rt.state[(size_t) ch];
                for (int i = 0; i < len; ++i)
                {
                    double x = d[i];
                    for (int s = 0; s < nSec; ++s)
                        x = st[(size_t) s].process (rt.design.sections[(size_t) s], x);
                    d[i] = (float) x;
                }
            }
        }
    }

    // 3) Ganancia de salida.
    outGain.setTargetValue (juce::Decibels::decibelsToGain (outGainParam->load()));
    if (outGain.isSmoothing())
    {
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = outGain.getNextValue();
            for (int ch = 0; ch < numChannels; ++ch)
                buffer.getWritePointer (ch)[i] *= g;
        }
    }
    else if (std::abs (outGain.getTargetValue() - 1.0f) > 1.0e-6f)
    {
        buffer.applyGain (0, numSamples, outGain.getTargetValue());
    }

    postFifo.push (buffer, numChannels, numSamples);
}

//==============================================================================
void AuroraEQProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void AuroraEQProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* AuroraEQProcessor::createEditor()
{
    return new AuroraEQEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AuroraEQProcessor();
}
