#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
template <std::size_t count>
auto makeChoice(const juce::ParameterID& id, const char* name, const std::array<const char*, count>& labels)
{
    juce::StringArray choices;
    for (const auto* label : labels)
        choices.add(label);
    return std::make_unique<juce::AudioParameterChoice>(id, name, choices, 0);
}

juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (std::size_t i = 0; i < tape::parameters.size(); ++i)
    {
        const auto& spec = tape::parameters[i];
        const juce::ParameterID id { spec.id, spec.version };
        if (i == tape::subdivision)
        {
            layout.add(makeChoice(id, spec.name, tape::timingFeels));
            continue;
        }

        if (i >= tape::stopSync && i <= tape::delaySync)
        {
            layout.add(makeChoice(id, spec.name, tape::syncModes));
            continue;
        }

        if (i >= tape::stopFeel && i <= tape::delayFeel)
        {
            layout.add(makeChoice(id, spec.name, tape::localTimingFeels));
            continue;
        }

        if (spec.toggle)
        {
            layout.add(std::make_unique<juce::AudioParameterBool>(id, spec.name, spec.initial > 0.5f));
            continue;
        }

        juce::NormalisableRange<float> range { spec.minimum, spec.maximum, spec.interval };
        if (spec.centre > spec.minimum)
            range.setSkewForCentre(spec.centre);

        const auto attributes = juce::AudioParameterFloatAttributes().withLabel(spec.unit);
        layout.add(std::make_unique<juce::AudioParameterFloat>(id, spec.name, range, spec.initial, attributes));
    }
    return layout;
}
}

TapeMasterProcessor::TapeMasterProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                                      .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      state(*this, nullptr, "TapeMasterState", makeLayout())
{
    for (std::size_t i = 0; i < rawParameters.size(); ++i)
        rawParameters[i] = state.getRawParameterValue(tape::parameters[i].id);
}

tape::Settings TapeMasterProcessor::readSettings() const noexcept
{
    tape::Settings values;
    for (std::size_t i = 0; i < values.size(); ++i)
        values[i] = rawParameters[i]->load(std::memory_order_relaxed);
    tape::applyTempoSync(values, hostTempo);
    return values;
}

void TapeMasterProcessor::prepareToPlay(double sampleRate, int)
{
    hostTempo = 120.0;
    engine.prepare(sampleRate, readSettings());
    peakDecay = static_cast<float>(std::exp(-1.0 / (0.32 * sampleRate)));
    prepared = true;
    peakEnvelope = {};
    for (auto& peak : peaks)
        peak.store(0.0f, std::memory_order_relaxed);
    tapeSpeed.store(engine.getSpeed(), std::memory_order_relaxed);
    capturedLength.store(0.0f, std::memory_order_relaxed);
    loopProgress.store(0.0f, std::memory_order_relaxed);
    meterChannels.store(getTotalNumOutputChannels(), std::memory_order_relaxed);
}

void TapeMasterProcessor::reset()
{
    if (prepared)
    {
        engine.setControls(readSettings());
        engine.reset();
    }

    peakEnvelope = {};
    for (auto& peak : peaks)
        peak.store(0.0f, std::memory_order_relaxed);
    tapeSpeed.store(engine.getSpeed(), std::memory_order_relaxed);
    capturedLength.store(0.0f, std::memory_order_relaxed);
    loopProgress.store(0.0f, std::memory_order_relaxed);
}

bool TapeMasterProcessor::isBusesLayoutSupported(const BusesLayout& layout) const
{
    const auto outputBus = layout.getMainOutputChannelSet();
    return outputBus == layout.getMainInputChannelSet()
        && (outputBus == juce::AudioChannelSet::mono() || outputBus == juce::AudioChannelSet::stereo());
}

void TapeMasterProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    if (!prepared || buffer.getNumChannels() == 0)
        return;

    if (const auto* playhead = getPlayHead())
        if (const auto position = playhead->getPosition())
            if (const auto bpm = position->getBpm(); bpm && std::isfinite(*bpm) && *bpm > 0.0)
                hostTempo = *bpm;

    engine.setControls(readSettings());
    auto* left = buffer.getWritePointer(0);
    auto* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        const auto frame = engine.tick({ left[i], right != nullptr ? right[i] : 0.0f });
        left[i] = frame[0];
        peakEnvelope[0] = std::max(std::abs(frame[0]), peakEnvelope[0] * peakDecay);
        if (right != nullptr)
        {
            right[i] = frame[1];
            peakEnvelope[1] = std::max(std::abs(frame[1]), peakEnvelope[1] * peakDecay);
        }
    }

    for (std::size_t i = 0; i < peaks.size(); ++i)
        peaks[i].store(peakEnvelope[i], std::memory_order_relaxed);
    tapeSpeed.store(engine.getSpeed(), std::memory_order_relaxed);
    capturedLength.store(engine.getLoopSeconds(), std::memory_order_relaxed);
    loopProgress.store(engine.getLoopProgress(), std::memory_order_relaxed);
}

void TapeMasterProcessor::getStateInformation(juce::MemoryBlock& destination)
{
    if (auto xml = state.copyState().createXml())
        copyXmlToBinary(*xml, destination);
}

void TapeMasterProcessor::setStateInformation(const void* data, int bytes)
{
    const auto xml = getXmlFromBinary(data, bytes);
    if (xml == nullptr || !xml->hasTagName(state.state.getType().toString()))
        return;

    auto restored = juce::ValueTree::fromXml(*xml);
    const auto* startId = tape::parameters[tape::startTime].id;
    if (!restored.getChildWithProperty("id", startId).isValid())
    {
        const auto oldRamp = restored.getChildWithProperty("id", tape::parameters[tape::brake].id);
        if (oldRamp.hasProperty("value"))
        {
            auto start = oldRamp.createCopy();
            start.setProperty("id", startId, nullptr);
            restored.appendChild(start, nullptr);
        }
    }

    state.replaceState(restored);
}

juce::AudioProcessorEditor* TapeMasterProcessor::createEditor()
{
    return new TapeMasterEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new TapeMasterProcessor();
}
