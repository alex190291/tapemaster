#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <limits>
#include "TapeEngine.h"

class TapeMasterProcessor final : public juce::AudioProcessor
{
public:
    TapeMasterProcessor();

    void prepareToPlay(double sampleRate, int maxBlockSize) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "TapeMaster"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return std::numeric_limits<double>::infinity(); }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int index) override { return index == 0 ? "Default" : juce::String(); }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    juce::AudioProcessorValueTreeState state;
    std::array<std::atomic<float>, 2> peaks {};
    std::atomic<float> tapeSpeed { 1.0f };
    std::atomic<float> loopProgress { 0.0f };
    std::atomic<float> capturedLength { 0.0f };
    std::atomic<int> meterChannels { 2 };

private:
    tape::Settings readSettings() const noexcept;

    std::array<std::atomic<float>*, tape::parameterCount> rawParameters {};
    tape::TapeEngine engine;
    std::array<float, 2> peakEnvelope {};
    float peakDecay = 0.0f;
    double hostTempo = 120.0;
    bool prepared = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TapeMasterProcessor)
};
