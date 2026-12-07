#include "EQGraph.h"
#include "Theme.h"

namespace
{
    constexpr float nodeRadius = 7.0f;

    juce::String formatFreq (double hz)
    {
        if (hz >= 1000.0)
            return juce::String (hz / 1000.0, hz >= 10000.0 ? 1 : 2) + " kHz";
        return juce::String (hz, hz < 100.0 ? 1 : 0) + " Hz";
    }

    juce::String formatGain (double db)
    {
        return (db > 0.0 ? "+" : "") + juce::String (db, 1) + " dB";
    }
}

EQGraph::EQGraph (AuroraEQProcessor& p) : proc (p)
{
    setOpaque (true);
    startTimerHz (60);
}

EQGraph::~EQGraph() { stopTimer(); }

void EQGraph::setSelectedBand (int band)
{
    if (selected == band)
        return;
    selected = band;
    if (onSelectionChanged)
        onSelectionChanged (selected);
    repaint();
}

void EQGraph::setAnalyzerVisible (bool shouldShow)
{
    analyzerVisible = shouldShow;
    proc.preFifo.enabled = shouldShow;
    proc.postFifo.enabled = shouldShow;
    repaint();
}

void EQGraph::timerCallback()
{
    if (analyzerVisible)
    {
        preAnalyzer.update (proc.preFifo);
        postAnalyzer.update (proc.postFifo);
    }
    repaint();
}

void EQGraph::resized()
{
    plot = getLocalBounds().toFloat().reduced (1.0f).withTrimmedRight (34.0f).withTrimmedBottom (20.0f);
}

//==============================================================================
// Mapeos de coordenadas

float EQGraph::freqToX (double f) const
{
    const double n = std::log (f / minFreq) / std::log (maxFreq / minFreq);
    return plot.getX() + (float) n * plot.getWidth();
}

double EQGraph::xToFreq (float x) const
{
    const double n = (x - plot.getX()) / plot.getWidth();
    return minFreq * std::pow (maxFreq / minFreq, n);
}

float EQGraph::gainToY (double db) const
{
    return juce::jmap ((float) db, -displayRange, displayRange, plot.getBottom() - 8.0f, plot.getY() + 8.0f);
}

double EQGraph::yToGain (float y) const
{
    return juce::jmap (y, plot.getBottom() - 8.0f, plot.getY() + 8.0f, -displayRange, displayRange);
}

float EQGraph::spectrumToY (float db) const
{
    return juce::jmap (db, -90.0f, 6.0f, plot.getBottom(), plot.getY());
}

juce::Point<float> EQGraph::nodePosition (int band) const
{
    const auto bp = proc.getBandParams (band);
    const float y = eq::typeUsesGain (bp.type) ? gainToY (bp.gainDb) : gainToY (0.0);
    return { freqToX (bp.freq), y };
}

int EQGraph::hitTestNode (juce::Point<float> pos) const
{
    int best = -1;
    float bestDist = nodeRadius + 5.0f;

    for (int b = 0; b < eq::numBands; ++b)
    {
        if (! proc.getBandParams (b).enabled)
            continue;
        const float d = nodePosition (b).getDistanceFrom (pos);
        if (d < bestDist)
        {
            bestDist = d;
            best = b;
        }
    }
    return best;
}

//==============================================================================
// Parámetros (con gestos para que el host grabe la automatización)

juce::RangedAudioParameter* EQGraph::param (int band, const char* name) const
{
    return proc.apvts.getParameter (AuroraEQProcessor::paramID (band, name));
}

void EQGraph::setParam (int band, const char* name, float value)
{
    if (auto* p = param (band, name))
        p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void EQGraph::beginGesture (int band)
{
    param (band, "freq")->beginChangeGesture();
    param (band, "gain")->beginChangeGesture();
}

void EQGraph::endGesture (int band)
{
    param (band, "freq")->endChangeGesture();
    param (band, "gain")->endChangeGesture();
}

void EQGraph::createBandAt (juce::Point<float> pos)
{
    for (int b = 0; b < eq::numBands; ++b)
    {
        if (proc.getBandParams (b).enabled)
            continue;

        const double f = juce::jlimit (minFreq, maxFreq, xToFreq (pos.x));
        auto type = eq::FilterType::Bell;
        if (f < 30.0)       type = eq::FilterType::LowCut;
        else if (f > 15000) type = eq::FilterType::HighCut;

        auto set = [&] (const char* name, float v)
        {
            auto* p = param (b, name);
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (v));
            p->endChangeGesture();
        };

        set ("type", (float) (int) type);
        set ("freq", (float) f);
        set ("gain", eq::typeUsesGain (type) ? (float) juce::jlimit (-30.0, 30.0, yToGain (pos.y)) : 0.0f);
        set ("q", type == eq::FilterType::Bell ? 1.0f : 0.707f);
        set ("on", 1.0f);

        setSelectedBand (b);
        return;
    }
}

void EQGraph::removeBand (int band)
{
    auto* p = param (band, "on");
    p->beginChangeGesture();
    p->setValueNotifyingHost (0.0f);
    p->endChangeGesture();

    if (selected == band)
        setSelectedBand (-1);
}

void EQGraph::showBandMenu (int band)
{
    const auto bp = proc.getBandParams (band);
    static const char* typeNames[] = { "Campana", "Low Shelf", "High Shelf", "Low Cut",
                                       "High Cut", "Notch", "Band Pass" };

    juce::PopupMenu menu, slopes;
    menu.addSectionHeader ("Banda " + juce::String (band + 1));
    for (int t = 0; t < eq::numTypes; ++t)
        menu.addItem (100 + t, typeNames[t], true, (int) bp.type == t);

    for (int s = 0; s < eq::numSlopes; ++s)
        slopes.addItem (200 + s, juce::String (eq::slopeDbPerOct[s]) + " dB/oct", true, bp.slopeIndex == s);
    menu.addSubMenu ("Pendiente", slopes, eq::typeUsesSlope (bp.type));

    menu.addSeparator();
    menu.addItem (1, "Eliminar banda");

    juce::Component::SafePointer<EQGraph> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(),
                        [safe, band] (int result)
                        {
                            if (safe == nullptr || result == 0)
                                return;
                            auto set = [&] (const char* name, float v)
                            {
                                auto* p = safe->param (band, name);
                                p->beginChangeGesture();
                                p->setValueNotifyingHost (p->convertTo0to1 (v));
                                p->endChangeGesture();
                            };
                            if (result == 1)            safe->removeBand (band);
                            else if (result >= 200)     set ("slope", (float) (result - 200));
                            else if (result >= 100)     set ("type", (float) (result - 100));
                        });
}

//==============================================================================
// Mouse

void EQGraph::mouseMove (const juce::MouseEvent& e)
{
    const int h = hitTestNode (e.position);
    if (h != hovered)
    {
        hovered = h;
        setMouseCursor (h >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::CrosshairCursor);
        repaint();
    }
}

void EQGraph::mouseExit (const juce::MouseEvent&)
{
    hovered = -1;
    repaint();
}

void EQGraph::mouseDown (const juce::MouseEvent& e)
{
    const int hit = hitTestNode (e.position);

    if (hit < 0)
    {
        setSelectedBand (-1);
        return;
    }

    setSelectedBand (hit);

    if (e.mods.isPopupMenu())
    {
        showBandMenu (hit);
        return;
    }

    if (e.mods.isAltDown())
    {
        removeBand (hit);
        return;
    }

    dragging = hit;
    dragStart = e.position;
    const auto bp = proc.getBandParams (hit);
    dragStartFreq = bp.freq;
    dragStartGain = bp.gainDb;
    beginGesture (hit);
}

void EQGraph::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging < 0)
        return;

    const float k = e.mods.isShiftDown() ? 0.15f : 1.0f;   // Shift = ajuste fino
    const auto delta = (e.position - dragStart) * k;
    const auto bp = proc.getBandParams (dragging);

    const double f = juce::jlimit (minFreq, maxFreq, xToFreq (freqToX (dragStartFreq) + delta.x));
    setParam (dragging, "freq", (float) f);

    if (eq::typeUsesGain (bp.type))
    {
        const double g = juce::jlimit (-30.0, 30.0, yToGain (gainToY (dragStartGain) + delta.y));
        setParam (dragging, "gain", (float) g);
    }
}

void EQGraph::mouseUp (const juce::MouseEvent&)
{
    if (dragging >= 0)
        endGesture (dragging);
    dragging = -1;
}

void EQGraph::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int hit = hitTestNode (e.position);
    if (hit >= 0)
        removeBand (hit);
    else if (plot.contains (e.position))
        createBandAt (e.position);
}

void EQGraph::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    int target = hitTestNode (e.position);
    if (target < 0)
        target = selected;
    if (target < 0 || ! proc.getBandParams (target).enabled)
        return;

    auto* p = param (target, "q");
    const float q = p->convertFrom0to1 (p->getValue());
    const float factor = std::exp (w.deltaY * (e.mods.isShiftDown() ? 0.5f : 2.0f));
    p->beginChangeGesture();
    p->setValueNotifyingHost (p->convertTo0to1 (juce::jlimit (0.1f, 18.0f, q * factor)));
    p->endChangeGesture();
}

//==============================================================================
// Dibujo

void EQGraph::paint (juce::Graphics& g)
{
    g.fillAll (theme::background);

    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff15181e), plot.getX(), plot.getY(),
                                             juce::Colour (0xff0b0d10), plot.getX(), plot.getBottom(), false));
    g.fillRect (plot);

    drawGrid (g);

    if (analyzerVisible)
    {
        g.saveState();
        g.reduceClipRegion (plot.toNearestInt());
        drawSpectrum (g, preAnalyzer, false);
        drawSpectrum (g, postAnalyzer, true);
        g.restoreState();
    }

    {
        g.saveState();
        g.reduceClipRegion (plot.toNearestInt());
        drawCurves (g);
        g.restoreState();
    }

    drawNodes (g);
    drawInfo (g);
}

void EQGraph::drawGrid (juce::Graphics& g)
{
    g.setFont (juce::FontOptions (11.0f));

    // Frecuencias
    const double lines[] = { 20, 30, 40, 50, 60, 70, 80, 90, 100, 200, 300, 400, 500, 600, 700, 800, 900,
                             1000, 2000, 3000, 4000, 5000, 6000, 7000, 8000, 9000, 10000, 20000 };
    for (auto f : lines)
    {
        const bool major = juce::exactlyEqual (f, 100.0) || juce::exactlyEqual (f, 1000.0) || juce::exactlyEqual (f, 10000.0);
        g.setColour (major ? theme::gridStrong : theme::grid.withAlpha (0.6f));
        g.drawVerticalLine ((int) freqToX (f), plot.getY(), plot.getBottom());
    }

    const std::pair<double, const char*> labels[] = { { 50, "50" }, { 100, "100" }, { 200, "200" }, { 500, "500" },
                                                      { 1000, "1k" }, { 2000, "2k" }, { 5000, "5k" }, { 10000, "10k" } };
    g.setColour (theme::textDim);
    for (auto& [f, txt] : labels)
        g.drawText (txt, juce::Rectangle<float> (40.0f, 16.0f).withCentre ({ freqToX (f), plot.getBottom() + 10.0f }),
                    juce::Justification::centred);

    // Ganancia
    const float step = displayRange <= 6.0f ? 2.0f : displayRange <= 12.0f ? 3.0f : 6.0f;
    for (float db = -displayRange; db <= displayRange + 0.01f; db += step)
    {
        const float y = gainToY (db);
        g.setColour (std::abs (db) < 0.01f ? theme::gridStrong.brighter (0.2f) : theme::grid);
        g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
        g.setColour (std::abs (db) < 0.01f ? theme::text : theme::textDim);
        g.drawText ((db > 0 ? "+" : "") + juce::String ((int) db),
                    juce::Rectangle<float> (plot.getRight() + 2.0f, y - 8.0f, 30.0f, 16.0f),
                    juce::Justification::centredLeft);
    }
}

void EQGraph::drawSpectrum (juce::Graphics& g, const SpectrumAnalyzer& an, bool filled)
{
    const double sr = proc.getCurrentSampleRate();
    const float step = 2.0f;
    juce::Path p;
    bool started = false;

    for (float x = plot.getX(); x <= plot.getRight(); x += step)
    {
        const double f1 = xToFreq (x - step * 0.5f);
        const double f2 = xToFreq (x + step * 0.5f);
        const double fc = xToFreq (x);
        // Inclinación de +4.5 dB/oct (como los analizadores profesionales)
        const float tilt = 4.5f * (float) std::log2 (fc / 1000.0);
        const float y = juce::jlimit (plot.getY(), plot.getBottom(), spectrumToY (an.getLevel (f1, f2, sr) + tilt));

        if (! started) { p.startNewSubPath (x, y); started = true; }
        else           p.lineTo (x, y);
    }

    if (filled)
    {
        juce::Path fill (p);
        fill.lineTo (plot.getRight(), plot.getBottom());
        fill.lineTo (plot.getX(), plot.getBottom());
        fill.closeSubPath();
        g.setGradientFill (juce::ColourGradient (theme::spectrum.withAlpha (0.28f), 0, plot.getY(),
                                                 theme::spectrum.withAlpha (0.04f), 0, plot.getBottom(), false));
        g.fillPath (fill);
        g.setColour (theme::spectrum.withAlpha (0.45f));
        g.strokePath (p, juce::PathStrokeType (1.0f));
    }
    else
    {
        g.setColour (juce::Colours::white.withAlpha (0.13f));
        g.strokePath (p, juce::PathStrokeType (1.0f));
    }
}

void EQGraph::drawCurves (juce::Graphics& g)
{
    const double sr = proc.getCurrentSampleRate();
    const int w = juce::jmax (2, (int) plot.getWidth());
    std::vector<float> total ((size_t) w, 0.0f), band ((size_t) w);
    const float zeroY = gainToY (0.0);
    bool any = false;

    for (int b = 0; b < eq::numBands; ++b)
    {
        const auto bp = proc.getBandParams (b);
        if (! bp.enabled)
            continue;
        any = true;

        const auto design = eq::designBand (bp, sr);
        juce::Path curve;
        for (int i = 0; i < w; ++i)
        {
            const float x = plot.getX() + (float) i;
            const double f = juce::jmin (xToFreq (x), sr * 0.5);
            band[(size_t) i] = (float) design.magnitudeDb (f, sr);
            total[(size_t) i] += band[(size_t) i];
            const float y = juce::jlimit (plot.getY() - 50.0f, plot.getBottom() + 50.0f, gainToY (band[(size_t) i]));
            if (i == 0) curve.startNewSubPath (x, y);
            else        curve.lineTo (x, y);
        }

        const auto col = theme::bandColour (b);
        const bool emphasised = b == selected || b == hovered;

        juce::Path area (curve);
        area.lineTo (plot.getX() + (float) (w - 1), zeroY);
        area.lineTo (plot.getX(), zeroY);
        area.closeSubPath();
        g.setColour (col.withAlpha (emphasised ? 0.22f : 0.08f));
        g.fillPath (area);
        g.setColour (col.withAlpha (emphasised ? 0.75f : 0.3f));
        g.strokePath (curve, juce::PathStrokeType (1.0f));
    }

    // Curva total con un leve "glow"
    juce::Path sum;
    for (int i = 0; i < w; ++i)
    {
        const float x = plot.getX() + (float) i;
        const float y = juce::jlimit (plot.getY() - 50.0f, plot.getBottom() + 50.0f, gainToY (total[(size_t) i]));
        if (i == 0) sum.startNewSubPath (x, y);
        else        sum.lineTo (x, y);
    }

    g.setColour (theme::curve.withAlpha (0.12f));
    g.strokePath (sum, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (theme::curve.withAlpha (any ? 0.95f : 0.5f));
    g.strokePath (sum, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (! any)
    {
        g.setColour (theme::textDim);
        g.setFont (juce::FontOptions (14.0f));
        g.drawText ("Doble clic para crear una banda", plot.withTrimmedTop (plot.getHeight() * 0.25f).withHeight (24.0f),
                    juce::Justification::centred);
    }
}

void EQGraph::drawNodes (juce::Graphics& g)
{
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));

    for (int b = 0; b < eq::numBands; ++b)
    {
        if (! proc.getBandParams (b).enabled)
            continue;

        const auto pos = nodePosition (b);
        const auto col = theme::bandColour (b);
        const bool sel = b == selected;
        const float r = nodeRadius + (b == hovered || b == dragging ? 1.5f : 0.0f);
        const auto rect = juce::Rectangle<float> (r * 2, r * 2).withCentre (pos);

        if (sel)
        {
            g.setColour (col.withAlpha (0.25f));
            g.fillEllipse (rect.expanded (5.0f));
        }

        g.setColour (col);
        g.fillEllipse (rect);
        g.setColour (sel ? juce::Colours::white : juce::Colours::black.withAlpha (0.5f));
        g.drawEllipse (rect, sel ? 1.8f : 1.0f);
        g.setColour (juce::Colours::black.withAlpha (0.8f));
        g.drawText (juce::String (b + 1), rect, juce::Justification::centred);
    }
}

void EQGraph::drawInfo (juce::Graphics& g)
{
    const int b = dragging >= 0 ? dragging : hovered >= 0 ? hovered : -1;
    if (b < 0)
        return;

    const auto bp = proc.getBandParams (b);
    juce::String txt = formatFreq (bp.freq);
    if (eq::typeUsesGain (bp.type))
        txt << "   " << formatGain (bp.gainDb);
    if (eq::typeUsesSlope (bp.type))
        txt << "   " << eq::slopeDbPerOct[bp.slopeIndex] << " dB/oct";
    txt << "   Q " << juce::String (bp.q, 2);

    const auto font = juce::FontOptions (12.0f);
    const float tw = juce::GlyphArrangement::getStringWidth (font, txt) + 16.0f;
    const auto pos = nodePosition (b);
    auto box = juce::Rectangle<float> (tw, 22.0f).withCentre ({ pos.x, pos.y - 26.0f });
    if (box.getY() < plot.getY() + 2.0f)
        box.setY (pos.y + 16.0f);
    box = box.constrainedWithin (plot.reduced (2.0f));

    g.setColour (theme::panel.withAlpha (0.92f));
    g.fillRoundedRectangle (box, 4.0f);
    g.setColour (theme::bandColour (b).withAlpha (0.8f));
    g.drawRoundedRectangle (box, 4.0f, 1.0f);
    g.setColour (theme::text);
    g.setFont (font);
    g.drawText (txt, box, juce::Justification::centred);
}
