#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "BinaryData.h"

// GloriaMeter has its own look (not the hand-drawn paper of the other Planet
// Gloria plugins): the amber back-lit VU of the Planet Gloria wallpaper and a
// Neve-style orange plasma. Font: Space Grotesk (SIL OFL), compiled in.
namespace style
{
namespace colour
{
    const juce::Colour ink      { 0xff3A2E1C };   // dial ink
    const juce::Colour red      { 0xffA33A26 };   // dial red zone, logo ring
    const juce::Colour logoInk  { 0xff24180A };
    const juce::Colour needle   { 0xff151310 };
    const juce::Colour cream    { 0xffEAD7B5 };   // text on dark
    const juce::Colour muted    { 0xffB59A74 };   // secondary text on dark
    const juce::Colour scale    { 0xffD9B98C };   // plasma scale labels
    const juce::Colour redLight { 0xffD0583C };   // red on dark backgrounds
    const juce::Colour line     { 0xff4A3520 };   // pill borders
    const juce::Colour orange   { 0xffFF9A3C };   // plasma lit
    const juce::Colour orangeHi { 0xffFFB56B };   // plasma readouts
    const juce::Colour hot      { 0xffFF5A2E };   // plasma lit, red zone
    const juce::Colour offOrange{ 0xff261609 };   // plasma unlit
    const juce::Colour offHot   { 0xff2E120B };
    const juce::Colour clipOn   { 0xffFF3B1F };
    const juce::Colour clipOff  { 0xff3A140C };
}

struct Fonts
{
    Fonts()
        : light   (juce::Typeface::createSystemTypefaceFor (BinaryData::SpaceGroteskLight_ttf,   BinaryData::SpaceGroteskLight_ttfSize)),
          regular (juce::Typeface::createSystemTypefaceFor (BinaryData::SpaceGroteskRegular_ttf, BinaryData::SpaceGroteskRegular_ttfSize)),
          medium  (juce::Typeface::createSystemTypefaceFor (BinaryData::SpaceGroteskMedium_ttf,  BinaryData::SpaceGroteskMedium_ttfSize))
    {}

    // size = CSS font-size (em), like the wallpaper's SVG
    juce::Font make (const juce::Typeface::Ptr& t, float size) const
    {
        return juce::Font (juce::FontOptions (t).withPointHeight (size));
    }
    juce::Font lightF   (float s) const { return make (light, s); }
    juce::Font regularF (float s) const { return make (regular, s); }
    juce::Font mediumF  (float s) const { return make (medium, s); }

    juce::Typeface::Ptr light, regular, medium;
};

// Text with CSS-like letter spacing, centred on x (baseline at y).
inline void drawSpaced (juce::Graphics& g, const juce::Font& f, const juce::String& text,
                        float cx, float baseline, float spacing)
{
    float total = 0;
    for (auto ch : text)
        total += juce::GlyphArrangement::getStringWidth (f, juce::String::charToString (ch)) + spacing;
    juce::GlyphArrangement ga;
    float x = cx - total * 0.5f;
    for (auto ch : text)
    {
        const auto s = juce::String::charToString (ch);
        ga.addLineOfText (f, s, x, baseline);
        x += juce::GlyphArrangement::getStringWidth (f, s) + spacing;
    }
    ga.draw (g);
}

// Text centred on x with its baseline at y (SVG text-anchor="middle").
inline void drawCentredBaseline (juce::Graphics& g, const juce::Font& f, const juce::String& text, float cx, float baseline)
{
    juce::GlyphArrangement ga;
    const float w = juce::GlyphArrangement::getStringWidth (f, text);
    ga.addLineOfText (f, text, cx - w * 0.5f, baseline);
    ga.draw (g);
}

// The Planet Gloria planet: ink circle with a red tilted ring (132 x 132 units).
inline void drawPlanet (juce::Graphics& g, juce::Colour body, juce::Colour ring, float strokeW, bool backRing)
{
    g.setColour (body);
    g.drawEllipse (32.0f, 32.0f, 68.0f, 68.0f, strokeW);
    juce::Path front;
    front.startNewSubPath (14, 82);
    front.cubicTo (8, 92, 30, 94, 66, 82);
    front.cubicTo (102, 70, 124, 50, 118, 42);
    g.setColour (ring);
    g.strokePath (front, juce::PathStrokeType (strokeW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    if (backRing)
    {
        juce::Path back;
        back.startNewSubPath (14, 82);
        back.cubicTo (10, 74, 22, 62, 40, 54);
        g.setColour (ring.withMultipliedAlpha (0.55f));
        g.strokePath (back, juce::PathStrokeType (strokeW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.setColour (ring);
    const float r = backRing ? 4.0f : strokeW * 1.4f;
    g.fillEllipse (118.0f - r, 42.0f - r, 2 * r, 2 * r);
}

// A rounded "pill" toggle, as in the mock-up.
inline void drawPill (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, bool on, bool hover,
                      const juce::Font& f)
{
    const float rad = r.getHeight() * 0.5f;
    if (on)
    {
        g.setColour (colour::orange.withAlpha (0.14f));
        g.fillRoundedRectangle (r, rad);
    }
    else if (hover)
    {
        g.setColour (colour::cream.withAlpha (0.05f));
        g.fillRoundedRectangle (r, rad);
    }
    g.setColour (on ? colour::orange : colour::line);
    g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
    g.setColour (on ? colour::orangeHi : colour::muted);
    g.setFont (f);
    g.drawText (text, r, juce::Justification::centred, false);
}

inline float pillWidth (const juce::String& text, const juce::Font& f, float padX)
{
    return juce::GlyphArrangement::getStringWidth (f, text) + 2 * padX;
}

inline juce::String signedText (float v, int decimals)
{
    const auto s = juce::String (std::abs (v), decimals);
    if (s == juce::String (0.0f, decimals)) return s;
    return (v < 0 ? juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x92")) : juce::String ("+")) + s;
}

inline juce::String minusText (float v, int decimals)   // no "+" for positive values
{
    const auto s = juce::String (std::abs (v), decimals);
    return (v < 0 && s != juce::String (0.0f, decimals) ? juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x92")) : juce::String()) + s;
}
} // namespace style
