#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "SpectrumAnalyzer.h"

// Pantalla principal: rejilla, analizador de espectro, curva total del EQ y
// nodos arrastrables por banda.
//
//  - Doble clic en zona vacía: crea una banda.
//  - Arrastrar nodo: frecuencia (X) y ganancia (Y).  Shift = ajuste fino.
//  - Rueda del mouse sobre un nodo: Q.
//  - Doble clic sobre un nodo o Alt+clic: elimina la banda.
//  - Clic derecho sobre un nodo: menú de tipo / pendiente / eliminar.
class EQGraph final : public juce::Component, private juce::Timer
{
public:
    explicit EQGraph (AuroraEQProcessor&);
    ~EQGraph() override;

    std::function<void (int)> onSelectionChanged;

    int getSelectedBand() const { return selected; }
    void setSelectedBand (int band);
    void setDisplayRange (float db) { displayRange = db; repaint(); }
    void setAnalyzerVisible (bool shouldShow);

    void paint (juce::Graphics&) override;
    void resized() override;

    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    void timerCallback() override;

    float freqToX (double f) const;
    double xToFreq (float x) const;
    float gainToY (double db) const;
    double yToGain (float y) const;
    float spectrumToY (float db) const;

    juce::Point<float> nodePosition (int band) const;
    int hitTestNode (juce::Point<float>) const;

    juce::RangedAudioParameter* param (int band, const char* name) const;
    void setParam (int band, const char* name, float value);
    void beginGesture (int band);
    void endGesture (int band);

    void createBandAt (juce::Point<float>);
    void removeBand (int band);
    void showBandMenu (int band);

    void drawGrid (juce::Graphics&);
    void drawSpectrum (juce::Graphics&, const SpectrumAnalyzer&, bool filled);
    void drawCurves (juce::Graphics&);
    void drawNodes (juce::Graphics&);
    void drawInfo (juce::Graphics&);

    AuroraEQProcessor& proc;
    SpectrumAnalyzer preAnalyzer, postAnalyzer;
    bool analyzerVisible = true;

    juce::Rectangle<float> plot;
    float displayRange = 12.0f;
    int selected = -1, hovered = -1, dragging = -1;
    juce::Point<float> dragStart;
    double dragStartFreq = 1000.0, dragStartGain = 0.0;

    static constexpr double minFreq = 20.0, maxFreq = 20000.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EQGraph)
};
