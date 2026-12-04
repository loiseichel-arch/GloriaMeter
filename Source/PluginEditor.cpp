#include "PluginEditor.h"

using namespace style;
namespace pid = params::id;

enum Hit { hitNone = -1, hitOpen0 = 0, hitOpen1, hitOpen2, hitScrew = 10, hitMinus, hitPlus, hitOnTop };

GloriaMeterEditor::GloriaMeterEditor (GloriaMeterProcessor& p)
    : AudioProcessorEditor (&p), proc (p), windows (p.windows())
{
    setSize (W, H);
    windows.addListener (this);
    proc.apvts.addParameterListener (pid::calibration, this);
   #if ! GLORIAMETER_TESTS
    windows.restoreFromState();
   #endif
}

GloriaMeterEditor::~GloriaMeterEditor()
{
    proc.apvts.removeParameterListener (pid::calibration, this);
    windows.removeListener (this);
    cancelPendingUpdate();
}

juce::Rectangle<float> GloriaMeterEditor::openRect (int k) const
{
    const float w = (W - 40.0f - 16.0f) / 3.0f;
    return { 20.0f + (float) k * (w + 8.0f), 66.0f, w, 34.0f };
}

int GloriaMeterEditor::hitAt (juce::Point<float> p) const
{
    for (int k = 0; k < 3; ++k) if (openRect (k).contains (p)) return k;
    if (screwRect().contains (p)) return hitScrew;
    if (minusRect().contains (p)) return hitMinus;
    if (plusRect().contains (p))  return hitPlus;
    if (onTopRect().contains (p)) return hitOnTop;
    return hitNone;
}

void GloriaMeterEditor::nudgeCalibration (float dB)
{
    auto* prm = proc.apvts.getParameter (pid::calibration);
    params::setParam (prm, juce::jlimit (params::calMin, params::calMax, params::paramValue (prm) + dB));
}

void GloriaMeterEditor::mouseDown (const juce::MouseEvent& e)
{
    const int h = hitAt (e.position);
    if (h >= 0 && h < 3) { windows.setOpen (h, ! windows.isOpen (h)); return; }
    if (h == hitScrew)
    {
        auto* prm = proc.apvts.getParameter (pid::calibration);
        if (e.mods.isAltDown())   // Alt/Option + click: back to -18 dBFS (all Planet Gloria plugins)
        {
            params::setParam (prm, params::calDefault);
            return;
        }
        draggingScrew = true;
        dragStartCal = params::paramValue (prm);
        prm->beginChangeGesture();
        return;
    }
    if (h == hitMinus) nudgeCalibration (-1.0f);
    if (h == hitPlus)  nudgeCalibration (1.0f);
    if (h == hitOnTop) windows.setOnTop (! windows.onTop());
}

void GloriaMeterEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (! draggingScrew) return;
    // Up = higher calibration. 0.5 dB per 6 px (Cmd/Ctrl: finer, 0.5 dB per 18 px).
    const float perPx = e.mods.isCommandDown() ? 0.5f / 18.0f : 0.5f / 6.0f;
    float v = dragStartCal - (float) e.getDistanceFromDragStartY() * perPx;
    v = juce::jlimit (params::calMin, params::calMax, std::round (v * 2.0f) * 0.5f);
    auto* prm = proc.apvts.getParameter (pid::calibration);
    prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

void GloriaMeterEditor::mouseUp (const juce::MouseEvent&)
{
    if (draggingScrew)
        proc.apvts.getParameter (pid::calibration)->endChangeGesture();
    draggingScrew = false;
}

void GloriaMeterEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (hitAt (e.position) == hitScrew)
        params::setParam (proc.apvts.getParameter (pid::calibration), params::calDefault);
}

void GloriaMeterEditor::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (hitAt (e.position) == hitScrew && std::abs (w.deltaY) > 0.0f)
        nudgeCalibration (w.deltaY > 0 ? 0.5f : -0.5f);
}

void GloriaMeterEditor::mouseMove (const juce::MouseEvent& e)
{
    const int h = hitAt (e.position);
    if (h != hover) { hover = h; repaint(); }
    setMouseCursor (h == hitScrew ? juce::MouseCursor::UpDownResizeCursor
                    : h != hitNone ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void GloriaMeterEditor::mouseExit (const juce::MouseEvent&)
{
    if (hover != hitNone) { hover = hitNone; repaint(); }
}

void GloriaMeterEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient::vertical (juce::Colour (0xff201509), 0, juce::Colour (0xff100A05), (float) H));
    g.fillAll();

    // logo
    {
        juce::Graphics::ScopedSaveState s (g);
        g.addTransform (juce::AffineTransform::scale (34.0f / 132.0f).translated (18.0f, 14.0f));
        drawPlanet (g, colour::cream, colour::redLight, 5.0f, false);
    }
    {
        const auto f = fonts.regularF (19.0f);
        juce::GlyphArrangement ga;
        float x = 62.0f;
        auto add = [&] (const juce::String& t, juce::Colour c)
        {
            for (auto ch : t)
            {
                const auto s = juce::String::charToString (ch);
                g.setColour (c);
                g.setFont (f);
                g.drawSingleLineText (s, juce::roundToInt (x), 38);
                x += juce::GlyphArrangement::getStringWidth (f, s) + 5.0f;
            }
        };
        add ("GLORIA", colour::cream);
        add ("METER", colour::redLight);
    }

    // window buttons
    for (int k = 0; k < 3; ++k)
        drawPill (g, openRect (k), WindowManager::kindName (k), windows.isOpen (k), hover == k, fonts.regularF (13.0f));

    // calibration screw
    {
        const auto r = screwRect();
        const float cal = proc.calibration();
        g.setColour (juce::Colour (0xff0A0603));
        g.fillEllipse (r);
        const auto in = r.reduced (3.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffD9CBB2), in.getX() + in.getWidth() * 0.35f, in.getY() + in.getHeight() * 0.3f,
                                                 juce::Colour (0xff3A2F20), in.getX() + in.getWidth() * 1.1f, in.getY() + in.getHeight() * 1.1f, true));
        g.fillEllipse (in);
        if (hover == hitScrew || draggingScrew)
        {
            g.setColour (colour::orange.withAlpha (0.5f));
            g.drawEllipse (r.expanded (1.5f), 1.0f);
        }
        juce::Path slot;
        slot.addRoundedRectangle (-11.5f, -1.7f, 23.0f, 3.4f, 1.0f);
        g.setColour (juce::Colour (0xff1A140C));
        g.fillPath (slot, juce::AffineTransform::rotation (juce::degreesToRadians ((cal + 16.0f) * 15.0f))
                              .translated (r.getCentreX(), r.getCentreY()));
    }
    auto smallButton = [&] (juce::Rectangle<float> r, const juce::String& t, bool hv)
    {
        g.setColour (hv ? juce::Colour (0xff2A1C0E) : juce::Colour (0xff1F150B));
        g.fillEllipse (r);
        g.setColour (colour::line);
        g.drawEllipse (r.reduced (0.5f), 1.0f);
        g.setColour (colour::cream);
        g.setFont (fonts.regularF (18.0f));
        g.drawText (t, r.translated (0, -1), juce::Justification::centred, false);
    };
    smallButton (minusRect(), juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x92")), hover == hitMinus);
    smallButton (plusRect(), "+", hover == hitPlus);
    g.setColour (colour::cream);
    g.setFont (fonts.regularF (13.0f));
    g.drawText ("0 VU = " + minusText (proc.calibration(), 1) + " dBFS", juce::Rectangle<float> (148.0f, 116.0f, 200.0f, 32.0f),
                juce::Justification::centredLeft, false);

    // keep on top
    {
        const auto r = onTopRect();
        const auto box = juce::Rectangle<float> (r.getX(), r.getCentreY() - 7.0f, 14.0f, 14.0f);
        g.setColour (windows.onTop() ? colour::orange : colour::line);
        g.drawRoundedRectangle (box.reduced (0.5f), 3.0f, 1.0f);
        if (windows.onTop())
        {
            g.setColour (colour::orange);
            g.fillRoundedRectangle (box.reduced (3.5f), 1.5f);
        }
        g.setColour (hover == hitOnTop ? colour::cream : colour::muted);
        g.setFont (fonts.regularF (12.0f));
        g.drawText ("keep meters on top", r.withTrimmedLeft (22.0f), juce::Justification::centredLeft, false);
    }
    g.setColour (colour::muted.withAlpha (0.6f));
    g.setFont (fonts.regularF (10.0f));
    g.drawText ("v" JucePlugin_VersionString, juce::Rectangle<float> (W - 80.0f, 164.0f, 60.0f, 22.0f), juce::Justification::centredRight, false);
}

void GloriaMeterEditor::resized() {}
