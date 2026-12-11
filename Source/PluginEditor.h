#pragma once

#include "PluginProcessor.h"

class TapeMasterEditor final : public juce::AudioProcessorEditor
{
public:
    explicit TapeMasterEditor(TapeMasterProcessor&);
    ~TapeMasterEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    class Deck;
    std::unique_ptr<Deck> deck;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TapeMasterEditor)
};
