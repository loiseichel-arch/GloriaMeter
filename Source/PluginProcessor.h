#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters.h"
#include "dsp/MeterEngine.h"

class WindowManager;

// GloriaMeter: measures and lets the sound through untouched.
// The meter windows (Dials, Plasma, Phase) belong to the processor, not to
// the plugin window: they stay open when the plugin window is closed.
class GloriaMeterProcessor : public juce::AudioProcessor
{
public:
    GloriaMeterProcessor();
    ~GloriaMeterProcessor() override;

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
    void updateTrackProperties (const TrackProperties&) override;

    float calibration() const { return calParam->load(); }
    int mode() const { return juce::jlimit (0, 3, juce::roundToInt (modeParam->load())); }
    juce::String trackName() const;

    // message thread only
    WindowManager& windows();

    juce::AudioProcessorValueTreeState apvts;
    gm::MeterEngine engine;

private:
    std::atomic<float>* calParam = nullptr;
    std::atomic<float>* modeParam = nullptr;
    std::unique_ptr<WindowManager> windowManager;
    juce::String track;
    mutable juce::SpinLock trackLock;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GloriaMeterProcessor)
};
