#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Style.h"

class GloriaMeterProcessor;

// Every meter view is drawn in its own fixed "base" size (the mock-up's) and
// scaled to fill its window, keeping its proportions (letterboxed). All
// vector: sharp at any size. Static layers are cached as images at the
// screen's pixel size and rebuilt shortly after a resize.
class ScaledView : public juce::Component, private juce::Timer
{
public:
    ScaledView (GloriaMeterProcessor&, float baseW, float baseH, juce::Colour letterbox);

    float baseWidth() const  { return bw; }
    float baseHeight() const { return bh; }
    void advance() { frame(); }                  // one display frame (used by the offline test)

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

protected:
    // In base coordinates.
    virtual void paintContent (juce::Graphics&) = 0;
    virtual void clicked (juce::Point<float>, const juce::MouseEvent&) {}
    virtual void hovered (juce::Point<float>) {}
    virtual void frame() {}                       // once per screen refresh, before repaint
    virtual void rebuildCaches() {}               // rebuild cached layers for the current size

    juce::AffineTransform baseToComponent() const;
    juce::Rectangle<float> contentArea() const;   // component coordinates
    float pixelScale() const;                     // base unit -> physical pixels
    bool cachesStale() const { return staleCaches; }

    GloriaMeterProcessor& proc;
    style::Fonts fonts;

private:
    void timerCallback() override;

    float bw, bh;
    juce::Colour box;
    bool staleCaches = true, builtOnce = false;
    juce::VBlankAttachment vblank;
};

class DialsView : public ScaledView
{
public:
    explicit DialsView (GloriaMeterProcessor&);
    void paint (juce::Graphics&) override;

private:
    void paintContent (juce::Graphics&) override {}
    void rebuildCaches() override;
    void renderBack (float pixPerBase);
    void renderFront (juce::Graphics&);
    float needleAngle (int ch) const;

    juce::Image back, front;
};

class PlasmaView : public ScaledView
{
public:
    explicit PlasmaView (GloriaMeterProcessor&);

private:
    void paintContent (juce::Graphics&) override;
    void clicked (juce::Point<float>, const juce::MouseEvent&) override;
    void hovered (juce::Point<float>) override;
    void frame() override;

    juce::Rectangle<float> pillRect (int i) const;
    juce::Rectangle<float> ledRect (int ch) const;
    juce::Rectangle<float> resetRect() const;

    struct Col { float value = -200.0f, hold = -200.0f, holdTime = 0.0f, shown = -200.0f; };
    std::array<Col, 2> cols;
    int shownMode = -1, hover = -1;
    double lastFrame = 0, lastReadout = 0;
    float integratedShown = -200.0f;
};

class PhaseView : public ScaledView
{
public:
    explicit PhaseView (GloriaMeterProcessor&);

private:
    void paintContent (juce::Graphics&) override;
    void frame() override;
    void rebuildCaches() override;

    juce::Image trail;                 // goniometer persistence, physical pixels
    std::vector<float> bufL, bufR;
    float gain = 4.0f, corrShown = 0.0f;
    double lastReadout = 0;
    float corrText = 0.0f;
};
