#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace tape
{
enum Parameter
{
    drive, wear, output, wow, flutter, brake, hiss, crackle, mix,
    loopLength, loop, playing, delayTime, feedback, echo,
    startTime, tempoSync, subdivision, stopSteps, startSteps, loopSteps, delaySteps,
    stopSync, startSync, loopSync, delaySync, stopFeel, startFeel, loopFeel, delayFeel,
    parameterCount
};

enum SyncMode { followLegacySync, freeTiming, syncedTiming };
inline constexpr std::array syncModes { "Follow Legacy Sync", "Free", "Sync" };
inline constexpr std::array timingFeels { "Straight", "Dotted", "Triplet" };
inline constexpr std::array localTimingFeels { "Follow Legacy Feel", "Straight", "Dotted", "Triplet" };

struct ParameterSpec
{
    const char* id;
    const char* name;
    const char* unit;
    const char* description;
    float minimum, maximum, initial, interval;
    float centre = 0.0f;
    bool toggle = false;
    int version = 1;
};

inline constexpr std::array<ParameterSpec, parameterCount> parameters {{
    { "drive", "Drive", "dB", "Push the tape into soft saturation.", 0, 24, 4, 0.1f },
    { "wear", "Wear", "%", "Darken the tape and introduce brief dropouts.", 0, 100, 8, 1 },
    { "output", "Output", "dB", "Trim the final output level.", -18, 12, 0, 0.1f },
    { "wow", "Wow", "%", "Slow, uneven pitch drift.", 0, 100, 8, 1 },
    { "flutter", "Flutter", "%", "Fast, fine pitch movement.", 0, 100, 5, 1 },
    { "brake", "Stop Time", "ms", "Set how long Stop takes to bring the tape to a halt.", 70, 2600, 650, 1, 650 },
    { "hiss", "Hiss", "%", "Add continuous tape noise.", 0, 100, 0, 1 },
    { "crackle", "Crackle", "%", "Add intermittent pops and crackle.", 0, 100, 0, 1 },
    { "mix", "Mix", "%", "Blend the complete tape effect with the dry input.", 0, 100, 100, 1 },
    { "loopLength", "Length", "s", "Set how much recent audio the next Hold press captures.", 0.12f, 8, 1.5f, 0.01f, 1.5f },
    { "loop", "Loop Hold", "", "Capture and repeat recent audio. Press again to return to the input.", 0, 1, 0, 1, 0, true },
    { "playing", "Tape Play", "", "Start or stop the tape motor.", 0, 1, 1, 1, 0, true },
    { "delayTime", "Time", "ms", "Set the time between tape echoes.", 35, 2000, 380, 1, 380 },
    { "feedback", "Feedback", "%", "Set how long echoes repeat.", 0, 86, 35, 1 },
    { "echo", "Echo", "%", "Set the level of the tape echoes.", 0, 100, 0, 1 },
    { "startTime", "Start Time", "ms", "Set how long Play takes to reach full speed.", 70, 2600, 650, 1, 650, false, 2 },
    { "tempoSync", "Legacy Tempo Sync", "", "Sync for controls set to follow legacy automation.", 0, 1, 0, 1, 0, true, 2 },
    { "subdivision", "Legacy Timing Feel", "", "Timing feel for controls set to follow legacy automation.", 0, 2, 0, 1, 0, false, 2 },
    { "stopSteps", "Stop Time (Sync)", "/16", "", 1, 16, 5, 1, 0, false, 2 },
    { "startSteps", "Start Time (Sync)", "/16", "", 1, 16, 5, 1, 0, false, 2 },
    { "loopSteps", "Loop Length (Sync)", "/16", "", 1, 32, 12, 1, 0, false, 2 },
    { "delaySteps", "Delay Time (Sync)", "/16", "", 1, 16, 3, 1, 0, false, 2 },
    { "stopSync", "Stop Time Sync", "", "", 0, 2, 0, 1, 0, false, 3 },
    { "startSync", "Start Time Sync", "", "", 0, 2, 0, 1, 0, false, 3 },
    { "loopSync", "Loop Length Sync", "", "", 0, 2, 0, 1, 0, false, 3 },
    { "delaySync", "Delay Time Sync", "", "", 0, 2, 0, 1, 0, false, 3 },
    { "stopFeel", "Stop Time Feel", "", "", 0, 3, 0, 1, 0, false, 3 },
    { "startFeel", "Start Time Feel", "", "", 0, 3, 0, 1, 0, false, 3 },
    { "loopFeel", "Loop Length Feel", "", "", 0, 3, 0, 1, 0, false, 3 },
    { "delayFeel", "Delay Time Feel", "", "", 0, 3, 0, 1, 0, false, 3 }
}};

struct TimingParameter { Parameter free, synced, syncMode, feel; };
inline constexpr std::array<TimingParameter, 4> timingParameters {{
    { brake, stopSteps, stopSync, stopFeel }, { startTime, startSteps, startSync, startFeel },
    { loopLength, loopSteps, loopSync, loopFeel }, { delayTime, delaySteps, delaySync, delayFeel }
}};

constexpr bool timingIsSynced(float legacy, float local) noexcept
{
    const auto mode = static_cast<int>(local);
    return mode == followLegacySync ? legacy >= 0.5f : mode == syncedTiming;
}

constexpr std::size_t timingFeelIndex(float legacy, float local) noexcept
{
    const auto mode = static_cast<std::size_t>(local);
    return mode == 0 ? static_cast<std::size_t>(legacy) : mode - 1;
}

using Settings = std::array<float, parameterCount>;
using Frame = std::array<float, 2>;

void applyTempoSync(Settings&, double bpm) noexcept;

class TapeEngine
{
public:
    void prepare(double newSampleRate, const Settings&);
    void reset();
    void setControls(const Settings&, bool snap = false) noexcept;
    Frame tick(Frame dry) noexcept;

    float getSpeed() const noexcept { return static_cast<float>(speed); }
    float getLoopProgress() const noexcept;
    float getLoopSeconds() const noexcept;
    bool isLooping() const noexcept { return loopActive; }

private:
    struct Ring
    {
        void resize(double seconds, double sampleRate);
        void clear();
        void push(Frame) noexcept;
        Frame read(double samplesAgo) const noexcept;
        std::vector<Frame> data;
        std::size_t next = 0;
    };

    struct Channel
    {
        float low = 0.0f, sub = 0.0f, oxide = 0.0f, previousDriven = 0.0f;
        float noiseLow = 0.0f, crackleTail = 0.0f, echoLow = 0.0f;
    };

    float random() noexcept;
    float cutoff(float hz) const noexcept;
    float smooth(Parameter index) noexcept;
    Frame record(Frame) noexcept;
    Frame modulation(Frame) noexcept;
    Frame repeat(Frame) noexcept;
    Frame transport(Frame) noexcept;
    Frame delay(Frame) noexcept;

    double sampleRate = 48000.0;
    float smoothing = 0.0f, dropoutRelease = 0.0f, dropoutSmoothing = 0.0f;
    float lowCoefficient = 0.0f, subCoefficient = 0.0f, noiseCoefficient = 0.0f;
    float crackleRelease = 0.0f, echoCoefficient = 0.0f;
    double speed = 1.0, motorStep = 0.0;
    float motorBlend = 0.0f, motorCrossfadeStep = 0.0f;
    float dropout = 0.0f, dropoutEnvelope = 0.0f, wearAge = 0.0f, targetWearAge = 0.0f;
    double wowPhase = 0.0, flutterPhase = 0.0, driftPhase = 0.0, motorLag = 0.0;
    double echoFrom = 0.0, echoTo = 0.0, echoRequested = 0.0;
    bool echoFromSpread = false, echoToSpread = false, echoRequestedSpread = false;
    float echoTransition = 1.0f, echoTransitionStep = 0.0f;
    std::size_t recorded = 0, loopPosition = 0, loopSamples = 0, spliceSamples = 0;
    std::size_t spliceLimit = 0, minimumCapture = 0;
    float loopBlend = 0.0f;
    bool loopActive = false, loopRequested = false, motorRunning = true;
    std::uint32_t randomState = 0x92be42f1;
    Settings controls {}, current {};
    Ring modulationTape, loopTape, motorTape, echoTape;
    std::array<Channel, 2> channels {};
};
} // namespace tape
