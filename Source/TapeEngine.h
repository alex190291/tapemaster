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
    loopLength, loop, playing, delayTime, feedback, echo, parameterCount
};

struct ParameterSpec
{
    const char* id;
    const char* name;
    const char* unit;
    const char* description;
    float minimum, maximum, initial, interval;
    float centre = 0.0f;
    bool toggle = false;
};

inline constexpr std::array<ParameterSpec, parameterCount> parameters {{
    { "drive", "Drive", "dB", "Push the tape into soft saturation.", 0, 24, 4, 0.1f },
    { "wear", "Wear", "%", "Darken the tape and introduce brief dropouts.", 0, 100, 8, 1 },
    { "output", "Output", "dB", "Trim the final output level.", -18, 12, 0, 0.1f },
    { "wow", "Wow", "%", "Slow, uneven pitch drift.", 0, 100, 8, 1 },
    { "flutter", "Flutter", "%", "Fast, fine pitch movement.", 0, 100, 5, 1 },
    { "brake", "Ramp", "ms", "Set how long Play and Stop take to change tape speed.", 70, 2600, 650, 1, 650 },
    { "hiss", "Hiss", "%", "Add continuous tape noise.", 0, 100, 0, 1 },
    { "crackle", "Crackle", "%", "Add intermittent pops and crackle.", 0, 100, 0, 1 },
    { "mix", "Mix", "%", "Blend the complete tape effect with the dry input.", 0, 100, 100, 1 },
    { "loopLength", "Length", "s", "Set how much recent audio the next Hold press captures.", 0.12f, 8, 1.5f, 0.01f, 1.5f },
    { "loop", "Loop Hold", "", "Capture and repeat recent audio. Press again to return to the input.", 0, 1, 0, 1, 0, true },
    { "playing", "Tape Play", "", "Start or stop the tape motor.", 0, 1, 1, 1, 0, true },
    { "delayTime", "Time", "ms", "Set the time between tape echoes.", 35, 2000, 380, 1, 380 },
    { "feedback", "Feedback", "%", "Set how long echoes repeat.", 0, 86, 35, 1 },
    { "echo", "Echo", "%", "Set the level of the tape echoes.", 0, 100, 0, 1 }
}};

using Settings = std::array<float, parameterCount>;
using Frame = std::array<float, 2>;

class TapeEngine
{
public:
    void prepare(double newSampleRate, const Settings&);
    void reset();
    void setControls(const Settings&, bool snap = false) noexcept;
    Frame tick(Frame dry) noexcept;

    float getSpeed() const noexcept { return speed; }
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
    float speed = 1.0f, motorStep = 0.0f, motorBlend = 0.0f, motorCrossfadeStep = 0.0f;
    float dropout = 0.0f, dropoutEnvelope = 0.0f, wearAge = 0.0f, targetWearAge = 0.0f;
    double wowPhase = 0.0, flutterPhase = 0.0, driftPhase = 0.0, motorLag = 0.0;
    double echoFrom = 0.0, echoTo = 0.0, echoRequested = 0.0;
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
