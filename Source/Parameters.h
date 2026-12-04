#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace params
{
namespace id
{
    inline constexpr auto calibration = "calibration";   // dBFS (sine peak) that reads 0 VU
    inline constexpr auto mode        = "mode";          // plasma mode
}

inline constexpr float calMin = -24.0f, calMax = -8.0f, calDefault = -18.0f;

enum Mode { peak = 0, rms, vu, lufs };
inline juce::StringArray modeNames() { return { "Peak", "RMS", "VU", "LUFS" }; }

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { id::calibration, 1 }, "Calibration",
        juce::NormalisableRange<float> (calMin, calMax, 0.5f), calDefault,
        juce::AudioParameterFloatAttributes().withLabel ("dBFS")
            .withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " dBFS"; })));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { id::mode, 1 }, "Plasma Mode", modeNames(), (int) peak));   // Peak by default (04/12)
    return layout;
}

inline float paramValue (juce::RangedAudioParameter* p) { return p->convertFrom0to1 (p->getValue()); }

inline void setParam (juce::RangedAudioParameter* p, float v)
{
    p->beginChangeGesture();
    p->setValueNotifyingHost (p->convertTo0to1 (v));
    p->endChangeGesture();
}
} // namespace params
