#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ui/Windows.h"

GloriaMeterProcessor::GloriaMeterProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "GloriaMeterState", params::createLayout())
{
    calParam  = apvts.getRawParameterValue (params::id::calibration);
    modeParam = apvts.getRawParameterValue (params::id::mode);
    engine.prepare (48000.0);
}

GloriaMeterProcessor::~GloriaMeterProcessor()
{
    windowManager.reset();   // close the meter windows first
}

WindowManager& GloriaMeterProcessor::windows()
{
    JUCE_ASSERT_MESSAGE_THREAD
    if (windowManager == nullptr)
        windowManager = std::make_unique<WindowManager> (*this);
    return *windowManager;
}

bool GloriaMeterProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void GloriaMeterProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
}

void GloriaMeterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    for (auto c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, n);
    const int nch = juce::jmin (2, getTotalNumInputChannels(), buffer.getNumChannels());
    if (n == 0 || nch == 0)
        return;
    engine.process (buffer.getArrayOfReadPointers(), nch, n);   // the sound passes untouched
}

void GloriaMeterProcessor::updateTrackProperties (const TrackProperties& p)
{
    {
        const juce::SpinLock::ScopedLockType l (trackLock);
        track = p.name.value_or (juce::String());
    }   // the window titles pick it up on their next refresh
}

juce::String GloriaMeterProcessor::trackName() const
{
    const juce::SpinLock::ScopedLockType l (trackLock);
    return track;
}

void GloriaMeterProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void GloriaMeterProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            if (windowManager != nullptr && juce::MessageManager::existsAndIsCurrentThread())
                windowManager->restoreFromState();
        }
}

juce::AudioProcessorEditor* GloriaMeterProcessor::createEditor()
{
    return new GloriaMeterEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GloriaMeterProcessor();
}
