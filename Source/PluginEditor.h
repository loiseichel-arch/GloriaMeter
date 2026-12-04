#pragma once

#include "PluginProcessor.h"
#include "ui/Windows.h"

// The plugin window itself stays small: the logo, one button per meter
// window (Dials, Plasma, Phase: opens / closes it), the calibration screw
// shared by all meters, and "keep on top" for the meter windows.
class GloriaMeterEditor : public juce::AudioProcessorEditor,
                          private WindowManager::Listener,
                          private juce::AudioProcessorValueTreeState::Listener,
                          private juce::AsyncUpdater
{
public:
    explicit GloriaMeterEditor (GloriaMeterProcessor&);
    ~GloriaMeterEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    static constexpr int W = 360, H = 200;

private:
    void windowsChanged() override { repaint(); }
    void parameterChanged (const juce::String&, float) override { triggerAsyncUpdate(); }
    void handleAsyncUpdate() override { repaint(); }

    juce::Rectangle<float> openRect (int k) const;
    juce::Rectangle<float> screwRect() const   { return { 20.0f, 114.0f, 36.0f, 36.0f }; }
    juce::Rectangle<float> minusRect() const   { return { 66.0f, 116.0f, 32.0f, 32.0f }; }
    juce::Rectangle<float> plusRect() const    { return { 104.0f, 116.0f, 32.0f, 32.0f }; }
    juce::Rectangle<float> onTopRect() const   { return { 20.0f, 164.0f, 150.0f, 22.0f }; }
    int hitAt (juce::Point<float>) const;
    void nudgeCalibration (float dB);

    GloriaMeterProcessor& proc;
    WindowManager& windows;
    style::Fonts fonts;
    int hover = -1;
    float dragStartCal = 0.0f;
    bool draggingScrew = false;
};
