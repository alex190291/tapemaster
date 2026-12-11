#include "TapeEngine.h"

#include <algorithm>
#include <cmath>

namespace tape
{
namespace
{
constexpr double tau = 6.283185307179586;
constexpr double minimumSyncTempo = 20.0;
constexpr double longestSixteenth = (60.0 / minimumSyncTempo) * 0.25 * 1.5;
constexpr double longestLoop = longestSixteenth * parameters[loopSteps].maximum;
constexpr double longestEcho = longestSixteenth * parameters[delaySteps].maximum;
constexpr double longestMotorRamp = longestSixteenth * parameters[stopSteps].maximum;
constexpr double echoSpread = 1.028;

float lerp(float a, float b, float t) noexcept
{
    return a + t * (b - a);
}

Frame blend(Frame from, Frame to, float amount) noexcept
{
    return { lerp(from[0], to[0], amount), lerp(from[1], to[1], amount) };
}

void advance(double& phase, double increment) noexcept
{
    phase += increment;
    if (phase >= tau)
        phase -= tau;
}
}

void applyTempoSync(Settings& values, double bpm) noexcept
{
    constexpr std::array feel { 1.0, 1.5, 2.0 / 3.0 };
    const auto sixteenth = 15.0 / std::max(bpm, minimumSyncTempo);
    for (const auto& timing : timingParameters)
    {
        if (!timingIsSynced(values[tempoSync], values[timing.syncMode]))
            continue;

        const auto feelIndex = timingFeelIndex(values[subdivision], values[timing.feel]);
        const auto unitsPerSecond = timing.free == loopLength ? 1.0 : 1000.0;
        values[timing.free] = static_cast<float>(values[timing.synced] * sixteenth * feel[feelIndex] * unitsPerSecond);
    }
}

void TapeEngine::Ring::resize(double seconds, double rate)
{
    data.assign(static_cast<std::size_t>(std::ceil(seconds * rate)) + 4, {});
    next = 0;
}

void TapeEngine::Ring::clear()
{
    std::fill(data.begin(), data.end(), Frame {});
    next = 0;
}

void TapeEngine::Ring::push(Frame frame) noexcept
{
    data[next] = frame;
    if (++next == data.size())
        next = 0;
}

Frame TapeEngine::Ring::read(double samplesAgo) const noexcept
{
    // One sample ago denotes the most recent write.
    samplesAgo = std::clamp(samplesAgo, 1.0, static_cast<double>(data.size() - 2));
    const auto offset = static_cast<std::size_t>(samplesAgo);
    const auto index = next >= offset ? next - offset : next + data.size() - offset;
    const auto older = index == 0 ? data.size() - 1 : index - 1;
    return blend(data[index], data[older], static_cast<float>(samplesAgo - static_cast<double>(offset)));
}

void TapeEngine::prepare(double newSampleRate, const Settings& initial)
{
    sampleRate = newSampleRate;
    smoothing = cutoff(16.0f);
    dropoutRelease = std::exp(-1.0f / static_cast<float>(0.041 * sampleRate));
    dropoutSmoothing = cutoff(50.0f);
    lowCoefficient = cutoff(115.0f);
    subCoefficient = cutoff(42.0f);
    noiseCoefficient = cutoff(3300.0f);
    crackleRelease = std::exp(-1.0f / static_cast<float>(0.0016 * sampleRate));
    echoCoefficient = cutoff(4100.0f);
    echoTransitionStep = static_cast<float>(1.0 / (0.055 * sampleRate));
    motorCrossfadeStep = static_cast<float>(1.0 / (0.11 * sampleRate));
    spliceLimit = static_cast<std::size_t>(0.009 * sampleRate);
    minimumCapture = static_cast<std::size_t>(0.075 * sampleRate);

    modulationTape.resize(0.016, sampleRate);
    loopTape.resize(longestLoop + 0.025, sampleRate);
    motorTape.resize(longestMotorRamp + 0.1, sampleRate);
    echoTape.resize(longestEcho * echoSpread + 0.05, sampleRate);
    setControls(initial, true);
    reset();
}

void TapeEngine::reset()
{
    modulationTape.clear();
    loopTape.clear();
    motorTape.clear();
    echoTape.clear();
    channels = {};
    wowPhase = flutterPhase = driftPhase = motorLag = 0.0;
    dropout = dropoutEnvelope = motorBlend = loopBlend = 0.0f;
    recorded = loopPosition = loopSamples = spliceSamples = 0;
    loopActive = false;
    randomState = 0x92be42f1;
    speed = motorRunning ? 1.0 : 0.0;
    current = controls;
    wearAge = targetWearAge;
    echoFrom = echoTo = echoRequested;
    echoFromSpread = echoToSpread = echoRequestedSpread;
    echoTransition = 1.0f;
}

void TapeEngine::setControls(const Settings& values, bool snap) noexcept
{
    controls = values;
    controls[drive] = std::pow(10.0f, values[drive] / 20.0f);
    controls[output] = std::pow(10.0f, values[output] / 20.0f);
    targetWearAge = values[wear] * 0.01f;
    controls[wear] = cutoff(17500.0f * std::pow(0.092f, targetWearAge));
    for (auto index : { wow, flutter, hiss, crackle, mix, feedback, echo })
        controls[index] *= 0.01f;

    echoRequested = values[delayTime] * 0.001 * sampleRate;
    echoRequestedSpread = !timingIsSynced(values[tempoSync], values[delaySync]);
    motorRunning = values[playing] >= 0.5f;
    motorStep = 1.0 / (values[motorRunning ? startTime : brake] * 0.001 * sampleRate);
    loopRequested = values[loop] >= 0.5f;

    if (snap)
    {
        current = controls;
        wearAge = targetWearAge;
    }
}

float TapeEngine::random() noexcept
{
    randomState ^= randomState << 13;
    randomState ^= randomState >> 17;
    randomState ^= randomState << 5;
    return static_cast<float>(randomState >> 8) * (1.0f / 16777216.0f);
}

float TapeEngine::cutoff(float hz) const noexcept
{
    return static_cast<float>(-std::expm1(-tau * hz / sampleRate));
}

float TapeEngine::smooth(Parameter index) noexcept
{
    current[index] += smoothing * (controls[index] - current[index]);
    return current[index];
}

Frame TapeEngine::record(Frame input) noexcept
{
    const auto inputGain = smooth(drive);
    const auto driveBlend = std::clamp((inputGain - 1.0f) * 0.42f, 0.0f, 1.0f);
    const auto oxideCoefficient = smooth(wear);
    wearAge += smoothing * (targetWearAge - wearAge);
    const auto age = wearAge;
    const auto hissGain = smooth(hiss);
    const auto crackleAmount = smooth(crackle);

    if (random() * sampleRate < 6.0f * age * age)
        dropout = std::max(dropout, age * (0.20f + 0.62f * random()));
    dropout *= dropoutRelease;
    dropoutEnvelope += dropoutSmoothing * (dropout - dropoutEnvelope);

    for (std::size_t ch = 0; ch < input.size(); ++ch)
    {
        auto& state = channels[ch];
        const auto driven = std::clamp(input[ch] * inputGain, -64.0f, 64.0f);
        const auto previous = state.previousDriven;
        state.previousDriven = driven;
        // Antiderivative of x / sqrt(1 + x*x), with the quotient rationalized.
        const auto saturated = 1.2f * (driven + previous)
            / (std::sqrt(1.0f + driven * driven) + std::sqrt(1.0f + previous * previous));
        auto signal = lerp(input[ch], saturated, driveBlend);

        state.low += lowCoefficient * (signal - state.low);
        state.sub += subCoefficient * (signal - state.sub);
        signal += 0.30f * driveBlend * (state.low - state.sub);
        state.oxide += oxideCoefficient * (signal - state.oxide);
        signal = lerp(signal, state.oxide, std::min(1.0f, age * 3.2f));
        signal *= 1.0f - dropoutEnvelope;

        const auto white = 2.0f * random() - 1.0f;
        state.noiseLow += noiseCoefficient * (white - state.noiseLow);
        if (random() * sampleRate < 26.0f * crackleAmount)
            state.crackleTail += (2.0f * random() - 1.0f) * 0.22f;
        const auto click = state.crackleTail * (0.32f + 0.68f * white);
        state.crackleTail *= crackleRelease;
        input[ch] = signal + 0.025f * hissGain * hissGain * (white - state.noiseLow)
            + crackleAmount * click;
    }
    return input;
}

Frame TapeEngine::modulation(Frame frame) noexcept
{
    const auto wowAmount = smooth(wow);
    const auto flutterAmount = smooth(flutter);
    advance(wowPhase, tau * 0.53 / sampleRate);
    advance(driftPhase, tau * 0.19 / sampleRate);
    advance(flutterPhase, tau * 8.7 / sampleRate);

    const auto drift = 0.64 * std::sin(wowPhase) + 0.36 * std::sin(driftPhase);
    const auto wobble = 0.82 * std::sin(flutterPhase) + 0.18 * std::sin(2.0 * flutterPhase);
    const auto seconds = 0.0040 * wowAmount * (1.0 + drift)
                       + 0.00072 * flutterAmount * (1.0 + wobble);
    modulationTape.push(frame);
    return modulationTape.read(1.0 + seconds * sampleRate);
}

Frame TapeEngine::repeat(Frame live) noexcept
{
    if (loopRequested && !loopActive && recorded >= minimumCapture)
    {
        const auto desired = std::max<std::size_t>(1, static_cast<std::size_t>(
            std::llround(controls[loopLength] * sampleRate)));
        spliceSamples = std::min(spliceLimit, recorded / 8);
        loopSamples = std::min(desired, recorded - spliceSamples);
        loopPosition = 0;
        loopActive = true;
    }

    if (!loopActive)
    {
        loopTape.push(live);
        recorded = std::min(recorded + 1, loopTape.data.size() - 2);
        return live;
    }

    const auto distance = loopSamples + spliceSamples - loopPosition;
    auto captured = loopTape.read(static_cast<double>(distance));
    if (loopPosition >= loopSamples)
    {
        const auto overlap = loopPosition - loopSamples;
        const auto head = loopTape.read(static_cast<double>(loopSamples + spliceSamples - overlap));
        captured = blend(captured, head,
                         static_cast<float>(overlap + 1) / static_cast<float>(spliceSamples));
    }
    if (++loopPosition == loopSamples + spliceSamples)
        loopPosition = spliceSamples;

    loopBlend = std::clamp(loopBlend + (loopRequested ? 1.0f : -1.0f) * smoothing, 0.0f, 1.0f);
    if (!loopRequested && loopBlend <= 0.0f)
    {
        loopActive = false;
        recorded = 0;
    }
    return blend(live, captured, loopBlend);
}

Frame TapeEngine::transport(Frame frame) noexcept
{
    motorTape.push(frame);
    const auto priorSpeed = speed;
    speed = std::clamp(speed + (motorRunning ? motorStep : -motorStep), 0.0, 1.0);

    if (speed <= 0.0)
    {
        motorLag = 0.0;
        motorBlend = 1.0f;
        return {};
    }

    if (speed < 1.0)
    {
        if (priorSpeed <= 0.0)
            motorLag = 0.055 * sampleRate;

        // Tape head travel advances by speed samples for each sample of incoming audio.
        motorLag += 1.0 - speed;
        motorBlend = std::min(1.0f, motorBlend + smoothing);
    }
    else
    {
        motorBlend = std::max(0.0f, motorBlend - motorCrossfadeStep);
    }

    if (motorBlend <= 0.0f)
    {
        motorLag = 0.0;
        return frame;
    }

    // Repeated transport reversals can fill the runway while hovering at low speed.
    motorLag = std::min(motorLag, (longestMotorRamp + 0.08) * sampleRate);
    const auto slowed = motorTape.read(1.0 + motorLag);
    const auto motorGain = static_cast<float>(std::min(1.0, speed * 2.0));
    const Frame tapeSignal { slowed[0] * motorGain, slowed[1] * motorGain };
    return blend(frame, tapeSignal, motorBlend);
}

Frame TapeEngine::delay(Frame input) noexcept
{
    if (echoTransition >= 1.0f && (std::abs(echoRequested - echoTo) > 0.5
                               || echoRequestedSpread != echoToSpread))
    {
        echoFrom = echoTo;
        echoTo = echoRequested;
        echoFromSpread = echoToSpread;
        echoToSpread = echoRequestedSpread;
        echoTransition = 0.0f;
    }

    const auto level = smooth(echo);
    const auto regen = smooth(feedback);
    Frame outputFrame = input;
    for (std::size_t ch = 0; ch < input.size(); ++ch)
    {
        auto sample = echoTape.read(ch == 1 && echoToSpread ? echoTo * echoSpread : echoTo)[ch];
        if (echoTransition < 1.0f)
            sample = lerp(echoTape.read(ch == 1 && echoFromSpread ? echoFrom * echoSpread : echoFrom)[ch],
                          sample, echoTransition);

        auto& state = channels[ch].echoLow;
        state += echoCoefficient * (sample - state);
        outputFrame[ch] += level * state;
        const auto fed = regen * state;
        input[ch] += fed / (1.0f + 0.3f * std::abs(fed));
    }
    echoTape.push(input);
    echoTransition = std::min(1.0f, echoTransition + echoTransitionStep);
    return outputFrame;
}

Frame TapeEngine::tick(Frame dry) noexcept
{
    const auto wet = delay(transport(repeat(modulation(record(dry)))));
    auto frame = blend(dry, wet, smooth(mix));
    const auto gain = smooth(output);
    for (auto& sample : frame)
        sample *= gain;
    return frame;
}

float TapeEngine::getLoopProgress() const noexcept
{
    return loopActive ? static_cast<float>(loopPosition - std::min(loopPosition, spliceSamples))
                            / static_cast<float>(loopSamples) : 0.0f;
}

float TapeEngine::getLoopSeconds() const noexcept
{
    return loopActive ? static_cast<float>(static_cast<double>(loopSamples) / sampleRate) : 0.0f;
}
} // namespace tape
