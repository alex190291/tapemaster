#include "PluginEditor.h"

#include <BinaryData.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace
{
constexpr int deckWidth = 1100;
constexpr int deckHeight = 706;
constexpr float pi = juce::MathConstants<float>::pi;

const juce::Colour chassis { 0xff161715 };
const juce::Colour cream { 0xffede5d7 };
const juce::Colour secondary { 0xffa9a092 };
const juce::Colour brass { 0xffe6ae6e };
const juce::Colour teal { 0xffa8d7ba };
const juce::Colour coral { 0xffee927a };

juce::Font font(float height, bool bold = false, bool mono = false, float tracking = 0.0f)
{
    const auto family = mono ? juce::Font::getDefaultMonospacedFontName()
                             : juce::Font::getDefaultSansSerifFontName();
    return juce::Font(juce::FontOptions(family, height, bold ? juce::Font::bold : juce::Font::plain))
        .withExtraKerningFactor(tracking);
}

void textAt(juce::Graphics& g, const juce::String& text, juce::Rectangle<int> bounds,
            juce::Colour colour, float size, juce::Justification align = juce::Justification::centredLeft,
            bool bold = false, bool mono = false, float tracking = 0.0f)
{
    g.setColour(colour);
    g.setFont(font(size, bold, mono, tracking));
    g.drawText(text, bounds, align, false);
}

void panel(juce::Graphics& g, juce::Rectangle<float> box)
{
    g.setColour(juce::Colours::black.withAlpha(0.55f));
    g.fillRoundedRectangle(box.translated(0.0f, 2.0f), 12.0f);
    g.setGradientFill({ juce::Colour(0xff272622), box.getTopLeft(),
                        juce::Colour(0xff1d1d1a), box.getBottomLeft(), false });
    g.fillRoundedRectangle(box, 12.0f);
    g.setColour(juce::Colour(0xff424038));
    g.drawRoundedRectangle(box.reduced(0.5f), 11.5f, 1.0f);
}

void groupLabel(juce::Graphics& g, const juce::String& label, int x, int y, int width)
{
    textAt(g, label, { x, y, width, 15 }, brass, 11.0f,
           juce::Justification::centredLeft, true, true, 0.13f);
}

void screw(juce::Graphics& g, float x, float y)
{
    const juce::Rectangle<float> head { x - 4.1f, y - 4.1f, 8.2f, 8.2f };
    g.setGradientFill({ juce::Colour(0xff6a6255), head.getTopLeft(),
                        juce::Colour(0xff28251f), head.getBottomRight(), false });
    g.fillEllipse(head);
    g.setColour(juce::Colour(0xff11110f));
    g.drawEllipse(head, 0.8f);
    g.drawLine(x - 1.7f, y + 1.7f, x + 1.7f, y - 1.7f, 1.0f);
}

juce::String valueText(double value, const tape::ParameterSpec& spec)
{
    const auto unit = juce::String(spec.unit);
    const auto decimals = spec.interval < 0.1f ? 2 : spec.interval < 1.0f ? 1 : 0;
    auto display = juce::String(value, decimals);
    if (spec.minimum < 0.0f && value > 0.0)
        display = "+" + display;
    return display + (unit == "%" || unit == "/16" ? unit : " " + unit);
}

class KnobLook final : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float position, float start, float end, juce::Slider& slider) override
    {
        const auto cx = static_cast<float>(x) + static_cast<float>(width) * 0.5f;
        const auto cy = static_cast<float>(y) + static_cast<float>(height) * 0.5f - 10.0f;
        const auto angle = start + position * (end - start);
        const auto hovered = slider.isMouseOverOrDragging() || slider.hasKeyboardFocus(false);
        const auto colour = hovered ? cream : brass;
        constexpr float radius = 25.0f;

        for (int i = 0; i <= 16; ++i)
        {
            const auto tick = start + (end - start) * static_cast<float>(i) / 16.0f;
            const auto inner = i % 4 == 0 ? 28.0f : 29.5f;
            g.setColour(i % 4 == 0 ? juce::Colour(0xff736b5e) : juce::Colour(0xff48443b));
            g.drawLine(cx + std::sin(tick) * inner, cy - std::cos(tick) * inner,
                       cx + std::sin(tick) * 31.5f, cy - std::cos(tick) * 31.5f);
        }

        auto arc = [&](float from, float to, juce::Colour fill)
        {
            juce::Path path;
            path.addCentredArc(cx, cy, radius, radius, 0.0f, from, to, true);
            g.setColour(fill);
            g.strokePath(path, juce::PathStrokeType(2.4f, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));
        };
        arc(start, end, juce::Colour(0xff494036));
        const auto bipolar = slider.getMinimum() < 0.0;
        const auto zero = bipolar ? start + static_cast<float>(slider.valueToProportionOfLength(0)) * (end - start)
                                  : start;
        if (std::abs(zero - angle) > 0.001f)
            arc(std::min(zero, angle), std::max(zero, angle), colour);

        const juce::Rectangle<float> rim { cx - 21.0f, cy - 21.0f, 42.0f, 42.0f };
        g.setColour(juce::Colours::black.withAlpha(0.65f));
        g.fillEllipse(rim.expanded(1.0f).translated(0.0f, 2.2f));
        juce::ColourGradient bevel(juce::Colour(0xff77716a), rim.getTopLeft(),
                                   juce::Colour(0xff171615), rim.getBottomRight(), false);
        bevel.addColour(0.45, juce::Colour(0xff373633));
        g.setGradientFill(bevel);
        g.fillEllipse(rim);

        const auto face = rim.reduced(3.0f);
        juce::ColourGradient metal(juce::Colour(0xff4c4943), face.getTopLeft(),
                                    juce::Colour(0xff262522), face.getBottomRight(), false);
        metal.addColour(0.52, juce::Colour(0xff34322e));
        g.setGradientFill(metal);
        g.fillEllipse(face);
        g.setColour(juce::Colour(0xff1a1917));
        g.drawEllipse(face, 0.7f);
        for (float ring : { 3.0f, 5.0f, 7.0f, 9.0f })
        {
            g.setColour(juce::Colours::white.withAlpha(0.034f));
            g.drawEllipse(face.reduced(ring), 0.65f);
        }

        g.setColour(colour);
        g.drawLine(cx + std::sin(angle) * 8.0f, cy - std::cos(angle) * 8.0f,
                   cx + std::sin(angle) * 16.0f, cy - std::cos(angle) * 16.0f, 2.2f);

        const auto nameArea = juce::Rectangle<int>(x, y + height - 31, width, 15);
        textAt(g, slider.getName().toUpperCase(), nameArea, cream, 11.5f,
               juce::Justification::centred, true, false, 0.085f);
        textAt(g, slider.getTextFromValue(slider.getValue()), nameArea.translated(0, 15),
               hovered ? cream : brass, 12.0f, juce::Justification::centred, false, true);
    }
};

class Knob final : public juce::Slider
{
public:
    Knob(tape::Parameter parameter, KnobLook& look)
        : Slider(juce::Slider::RotaryVerticalDrag, juce::Slider::NoTextBox)
    {
        const auto& spec = tape::parameters[static_cast<std::size_t>(parameter)];
        setName(spec.name);
        setTitle(spec.name);
        setDescription(spec.description);
        setTooltip(juce::String(spec.description) + " Double-click to reset.");
        setLookAndFeel(&look);
        setRotaryParameters(pi * 1.25f, pi * 2.75f, true);
        setMouseDragSensitivity(190);
        setWantsKeyboardFocus(true);
    }

    ~Knob() override { setLookAndFeel(nullptr); }
};

class TransportKey final : public juce::Button
{
public:
    enum Symbol { stop, play, hold, none };

    TransportKey(const char* label, Symbol shape, juce::Colour illumination)
        : Button(label), symbol(shape), lamp(illumination)
    {
        setTitle(label);
        setClickingTogglesState(false);
        setWantsKeyboardFocus(true);
    }

    void paintButton(juce::Graphics& g, bool hover, bool down) override
    {
        const auto area = getLocalBounds().toFloat();
        const auto active = getToggleState();
        g.setColour(juce::Colours::black.withAlpha(0.75f));
        g.fillRoundedRectangle(area, 7.0f);
        const auto buttonFace = area.reduced(2.0f).translated(0, down ? 1.0f : 0.0f);
        const auto top = active ? lamp.interpolatedWith(juce::Colour(0xff302a23), 0.76f)
                                : juce::Colour(hover ? 0xff46433b : 0xff383630);
        const auto bottom = active ? lamp.interpolatedWith(chassis, 0.90f) : juce::Colour(0xff252420);
        g.setGradientFill({ top, buttonFace.getTopLeft(), bottom, buttonFace.getBottomLeft(), false });
        g.fillRoundedRectangle(buttonFace, 5.5f);
        g.setColour(active || hasKeyboardFocus(false) ? lamp.withAlpha(0.82f) : juce::Colour(0xff555046));
        g.drawRoundedRectangle(buttonFace.reduced(0.5f), 5.0f, 1.0f);

        const auto origin = juce::Point<float>(16.5f, area.getCentreY() + (down ? 1.0f : 0.0f));
        g.setColour(active ? lamp : secondary);
        if (symbol == stop)
            g.fillRoundedRectangle({ origin.x - 4.5f, origin.y - 4.5f, 9.0f, 9.0f }, 0.7f);
        else if (symbol == play)
        {
            juce::Path icon;
            icon.addTriangle(origin.x - 3.5f, origin.y - 5.5f, origin.x + 5.0f, origin.y,
                             origin.x - 3.5f, origin.y + 5.5f);
            g.fillPath(icon);
        }
        else if (symbol == hold)
        {
            juce::Path icon;
            icon.addCentredArc(origin.x, origin.y, 4.9f, 4.3f, 0.0f, 0.75f, 6.0f, true);
            g.strokePath(icon, juce::PathStrokeType(1.3f));
            icon.clear();
            icon.addTriangle(origin.x - 2.0f, origin.y - 1.4f, origin.x + 2.6f, origin.y - 3.8f,
                             origin.x - 2.0f, origin.y - 6.0f);
            g.fillPath(icon);
        }
        const auto label = getLocalBounds().translated(0, down ? 1 : 0);
        textAt(g, getButtonText().toUpperCase(), symbol == none ? label : label.withTrimmedLeft(30),
               isEnabled() ? (active ? lamp : cream) : secondary, getHeight() < 28 ? 10.5f : 12.0f,
               symbol == none ? juce::Justification::centred : juce::Justification::centredLeft,
               true, false, 0.075f);
    }

private:
    Symbol symbol;
    juce::Colour lamp;
};

class Reels final : public juce::Component
{
public:
    Reels()
        : artwork(juce::ImageCache::getFromMemory(BinaryData::tapebay_jpg, BinaryData::tapebay_jpgSize)
                      .rescaled(548, 366, juce::Graphics::highResamplingQuality))
    {
        setInterceptsMouseClicks(false, false);
        setOpaque(true);
    }

    void advance(float speed)
    {
        if (speed <= 0.001f)
            return;
        supplyAngle = std::fmod(supplyAngle + 0.073f * speed, 2.0f * pi);
        takeupAngle = std::fmod(takeupAngle + 0.099f * speed, 2.0f * pi);
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colour(0xff171511));
        g.drawImageAt(artwork, 0, 0);
        spin(g, 139.0f, 138.0f, 118.0f, 121.5f, supplyAngle);
        spin(g, 406.5f, 138.0f, 119.0f, 121.5f, takeupAngle);
    }

private:
    void spin(juce::Graphics& g, float x, float y, float rx, float ry, float rotation)
    {
        juce::Graphics::ScopedSaveState saved(g);
        juce::Path shape;
        shape.addEllipse(x - rx, y - ry, 2.0f * rx, 2.0f * ry);
        g.reduceClipRegion(shape);
        const auto transform = juce::AffineTransform::translation(-x, -y).scaled(1.0f, rx / ry)
            .rotated(rotation).scaled(1.0f, ry / rx).translated(x, y);
        g.drawImageTransformed(artwork, transform);
    }

    juce::Image artwork;
    float supplyAngle = 0.0f, takeupAngle = 0.0f;
};
} // namespace

class TapeMasterEditor::Deck final : public juce::Component, private juce::Timer
{
public:
    explicit Deck(TapeMasterProcessor& owner) : processor(owner), tooltip(this, 650)
    {
        setOpaque(true);
        setSize(deckWidth, deckHeight);
        addAndMakeVisible(reels);
        reels.setBounds(24, 101, 548, 366);
        for (auto index : { tape::drive, tape::wear, tape::output, tape::wow, tape::flutter,
                            tape::hiss, tape::crackle, tape::mix, tape::feedback, tape::echo })
        {
            addKnob(index);
            bindKnob(index, index);
        }
        for (const auto& timing : tape::timingParameters)
            addKnob(timing.free);

        placeRow({ tape::drive, tape::wear, tape::output }, 122);
        knobs[tape::wow]->setBounds(657, 248, 150, 88);
        knobs[tape::flutter]->setBounds(855, 248, 150, 88);
        placeRow({ tape::hiss, tape::crackle, tape::mix }, 374);
        placeRow({ tape::delayTime, tape::feedback, tape::echo }, 533);
        knobs[tape::brake]->setBounds(41, 550, 99, 88);
        knobs[tape::startTime]->setBounds(144, 550, 99, 88);
        knobs[tape::loopLength]->setBounds(456, 524, 98, 97);

        for (auto* button : { &stop, &play, &hold })
            addAndMakeVisible(*button);
        stop.setBounds(43, 516, 95, 34);
        play.setBounds(146, 516, 95, 34);
        hold.setBounds(287, 528, 125, 44);
        stop.setTooltip("Slow the tape to a halt at the Stop Time setting.");
        play.setTooltip("Bring the tape up to speed at the Start Time setting.");
        hold.setTooltip(tape::parameters[tape::loop].description);
        hold.setDescription(tape::parameters[tape::loop].description);

        for (std::size_t i = 0; i < timingButtons.size(); ++i)
            addTimingButtons(i);

        legacySyncAttachment = std::make_unique<juce::ParameterAttachment>(
            *owner.state.getParameter(tape::parameters[tape::tempoSync].id),
            [this](float value)
            {
                legacySync = value;
                for (std::size_t i = 0; i < timingButtons.size(); ++i)
                    updateTimingControls(i);
            });
        legacyFeelAttachment = std::make_unique<juce::ParameterAttachment>(
            *owner.state.getParameter(tape::parameters[tape::subdivision].id),
            [this](float value)
            {
                legacyFeel = value;
                for (std::size_t i = 0; i < timingButtons.size(); ++i)
                    updateTimingControls(i);
            });
        legacySyncAttachment->sendInitialUpdate();
        legacyFeelAttachment->sendInitialUpdate();

        motorAttachment = std::make_unique<juce::ParameterAttachment>(
            *owner.state.getParameter(tape::parameters[tape::playing].id),
            [this](float value)
            {
                stop.setToggleState(value < 0.5f, juce::dontSendNotification);
                play.setToggleState(value >= 0.5f, juce::dontSendNotification);
            });
        loopAttachment = std::make_unique<juce::ParameterAttachment>(
            *owner.state.getParameter(tape::parameters[tape::loop].id),
            [this](float value) { hold.setToggleState(value >= 0.5f, juce::dontSendNotification); });
        motorAttachment->sendInitialUpdate();
        loopAttachment->sendInitialUpdate();

        stop.onClick = [this] { motorAttachment->setValueAsCompleteGesture(0.0f); };
        play.onClick = [this] { motorAttachment->setValueAsCompleteGesture(1.0f); };
        hold.onClick = [this] { loopAttachment->setValueAsCompleteGesture(hold.getToggleState() ? 0.0f : 1.0f); };
        startTimerHz(30);
    }

    void paint(juce::Graphics& g) override
    {
        g.setGradientFill({ juce::Colour(0xff292923), 0.0f, 0.0f, chassis, 0.0f, deckHeight, false });
        g.fillAll();
        g.setColour(juce::Colour(0xff4b473c));
        g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1.0f), 14.0f, 1.0f);

        drawHeader(g);
        panel(g, { 22.0f, 99.0f, 552.0f, 370.0f });
        const auto cardX = 587.0f;
        const auto cardW = 489.0f;
        panel(g, { cardX, 101.0f, cardW, 114.0f });
        panel(g, { cardX, 227.0f, cardW, 114.0f });
        panel(g, { cardX, 353.0f, cardW, 114.0f });
        panel(g, { cardX, 482.0f, cardW, 186.0f });
        panel(g, { 24.0f, 482.0f, 548.0f, 186.0f });
        groupLabel(g, "TAPE COLOR", 606, 110, 150);
        groupLabel(g, "PITCH MOTION", 606, 236, 150);
        groupLabel(g, "TAPE SURFACE", 606, 362, 150);
        groupLabel(g, "TAPE DELAY", 606, 495, 150);
        groupLabel(g, "TRANSPORT", 43, 495, 140);
        groupLabel(g, "TAPE LOOP", 287, 495, 130);

        g.setColour(juce::Colour(0xff423d34));
        g.drawVerticalLine(264, 500.0f, 650.0f);
        g.drawHorizontalLine(deckHeight - 26, 24.0f, 1076.0f);
        textAt(g, "DOUBLE-CLICK A KNOB TO RESET", { 26, deckHeight - 22, 300, 16 }, secondary, 10.0f,
               juce::Justification::centredLeft, false, true, 0.075f);
        textAt(g, "VST3  /  MONO + STEREO", { 786, deckHeight - 22, 289, 16 }, secondary, 10.0f,
               juce::Justification::centredRight, false, true, 0.075f);
        drawTransportDisplays(g);
    }

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    struct TimingButtons
    {
        TransportKey sync { "Sync", TransportKey::none, teal };
        TransportKey feel { "Straight", TransportKey::none, teal };
        std::unique_ptr<juce::ParameterAttachment> syncAttachment, feelAttachment;
        float syncMode = 0.0f, feelMode = 0.0f;
    };

    void addTimingButtons(std::size_t index)
    {
        const auto& timing = tape::timingParameters[index];
        auto& buttons = timingButtons[index];
        const auto* syncName = tape::parameters[timing.syncMode].name;
        const auto* feelName = tape::parameters[timing.feel].name;
        const auto knobBounds = knobs[timing.free]->getBounds();
        const auto x = knobBounds.getCentreX() - 50;
        const auto y = knobBounds.getBottom() + 1;
        buttons.sync.setBounds(x, y, 39, 23);
        buttons.feel.setBounds(x + 42, y, 58, 23);
        buttons.sync.setName(syncName);
        buttons.sync.setTitle(syncName);
        buttons.sync.setTooltip("Switch this knob between free time and host tempo.");
        buttons.feel.setName(feelName);
        buttons.feel.setTooltip("Cycle this knob through Straight, Dotted, and Triplet.");
        addAndMakeVisible(buttons.sync);
        addAndMakeVisible(buttons.feel);

        buttons.syncAttachment = std::make_unique<juce::ParameterAttachment>(
            *processor.state.getParameter(tape::parameters[timing.syncMode].id),
            [this, index](float value)
            {
                timingButtons[index].syncMode = value;
                updateTimingControls(index);
            });
        buttons.feelAttachment = std::make_unique<juce::ParameterAttachment>(
            *processor.state.getParameter(tape::parameters[timing.feel].id),
            [this, index](float value)
            {
                timingButtons[index].feelMode = value;
                updateTimingControls(index);
            });
        buttons.syncAttachment->sendInitialUpdate();
        buttons.feelAttachment->sendInitialUpdate();
        buttons.sync.onClick = [this, index]
        {
            auto& controls = timingButtons[index];
            const auto next = controls.sync.getToggleState() ? tape::freeTiming : tape::syncedTiming;
            controls.syncAttachment->setValueAsCompleteGesture(static_cast<float>(next));
        };
        buttons.feel.onClick = [this, index]
        {
            auto& controls = timingButtons[index];
            const auto current = tape::timingFeelIndex(legacyFeel, controls.feelMode);
            const auto next = (current + 1) % tape::timingFeels.size();
            controls.feelAttachment->setValueAsCompleteGesture(static_cast<float>(next + 1));
        };
    }

    void updateTimingControls(std::size_t index)
    {
        const auto& timing = tape::timingParameters[index];
        auto& buttons = timingButtons[index];
        const auto synced = tape::timingIsSynced(legacySync, buttons.syncMode);
        if (!sliderAttachments[timing.free] || synced != buttons.sync.getToggleState())
            bindKnob(timing.free, synced ? timing.synced : timing.free);
        buttons.sync.setToggleState(synced, juce::dontSendNotification);
        buttons.feel.setEnabled(synced);
        const auto label = juce::String(tape::timingFeels[tape::timingFeelIndex(legacyFeel, buttons.feelMode)]);
        buttons.feel.setButtonText(label);
        buttons.feel.setTitle(buttons.feel.getName() + ": " + label);
    }

    void addKnob(tape::Parameter index)
    {
        knobs[index] = std::make_unique<Knob>(index, knobLook);
        addAndMakeVisible(*knobs[index]);
    }

    void bindKnob(tape::Parameter knobIndex, tape::Parameter parameterIndex)
    {
        auto& attachment = sliderAttachments[knobIndex];
        auto& knob = *knobs[knobIndex];
        const auto& spec = tape::parameters[parameterIndex];
        attachment.reset();
        attachment = std::make_unique<SliderAttachment>(processor.state, spec.id, knob);
        knob.textFromValueFunction = [parameterIndex](double value)
        {
            return valueText(value, tape::parameters[parameterIndex]);
        };
        knob.repaint();
    }

    void placeRow(std::array<tape::Parameter, 3> row, int y)
    {
        for (std::size_t i = 0; i < row.size(); ++i)
            knobs[row[i]]->setBounds(609 + static_cast<int>(i) * 148, y, 150, 88);
    }

    void drawHeader(juce::Graphics& g)
    {
        const juce::Rectangle<float> badge { 32, 29, 47, 42 };
        g.setColour(juce::Colour(0xff151513));
        g.fillRoundedRectangle(badge, 8.0f);
        g.setColour(juce::Colour(0xff615142));
        g.drawRoundedRectangle(badge.reduced(0.5f), 7.5f, 1.0f);
        g.setColour(brass);
        g.drawEllipse(40.0f, 38.0f, 14.0f, 14.0f, 1.6f);
        g.drawEllipse(58.0f, 38.0f, 14.0f, 14.0f, 1.6f);
        g.fillEllipse(45.0f, 43.0f, 4.0f, 4.0f);
        g.fillEllipse(63.0f, 43.0f, 4.0f, 4.0f);
        g.drawLine(41.0f, 57.0f, 70.0f, 57.0f, 1.5f);
        g.drawLine(48.0f, 62.0f, 63.0f, 62.0f, 1.5f);

        textAt(g, "TapeMaster", { 92, 23, 300, 43 }, cream, 38.0f,
               juce::Justification::centredLeft, true, false, -0.035f);
        textAt(g, "REEL-TO-REEL TAPE EFFECT", { 95, 65, 280, 14 }, brass, 11.0f,
               juce::Justification::centredLeft, true, true, 0.14f);
        g.setColour(juce::Colour(0xff464139));
        g.drawHorizontalLine(88, 24.0f, 1076.0f);
        screw(g, 14.0f, 15.0f);
        screw(g, 1086.0f, 15.0f);
        screw(g, 14.0f, deckHeight - 16.0f);
        screw(g, 1086.0f, deckHeight - 16.0f);
        drawMeters(g);
    }

    void drawMeters(juce::Graphics& g)
    {
        const juce::Rectangle<float> glass { 727, 22, 349, 57 };
        g.setGradientFill({ juce::Colour(0xff111913), glass.getTopLeft(),
                            juce::Colour(0xff1a2118), glass.getBottomLeft(), false });
        g.fillRoundedRectangle(glass, 7.0f);
        g.setColour(juce::Colour(0xff3d4b3b));
        g.drawRoundedRectangle(glass.reduced(0.5f), 6.5f, 1.0f);
        textAt(g, "OUTPUT", { 742, 32, 65, 17 }, teal, 11.0f,
               juce::Justification::centredLeft, true, true, 0.085f);
        textAt(g, "dBFS", { 742, 53, 65, 13 }, secondary, 10.0f,
               juce::Justification::centredLeft, false, true);

        const auto mono = processor.meterChannels.load(std::memory_order_relaxed) == 1;
        for (int channel = 0; channel < (mono ? 1 : 2); ++channel)
        {
            const auto y = mono ? 43 : 32 + 13 * channel;
            const auto peak = processor.peaks[static_cast<std::size_t>(channel)].load(std::memory_order_relaxed);
            const auto db = juce::Decibels::gainToDecibels(peak, -60.0f);
            textAt(g, mono ? "M" : channel == 0 ? "L" : "R", { 804, y - 2, 15, 11 }, secondary, 10.0f);
            for (int i = 0; i < 24; ++i)
            {
                const auto threshold = -48.0f + static_cast<float>(i) * 2.25f;
                const auto fill = (threshold >= 0 ? coral : threshold > -10 ? brass : teal);
                g.setColour(db >= threshold ? fill : fill.withAlpha(0.13f));
                g.fillRoundedRectangle(static_cast<float>(823 + i * 10), static_cast<float>(y), 7.0f, 7.0f, 1.2f);
            }
        }

        textAt(g, "-48", { 821, 58, 31, 12 }, secondary, 9.5f, juce::Justification::centredLeft, false, true);
        textAt(g, "-24", { 911, 58, 45, 12 }, secondary, 9.5f, juce::Justification::centred, false, true);
        textAt(g, "0", { 1030, 58, 28, 12 }, brass, 9.5f, juce::Justification::centredRight, false, true);
    }

    void drawTransportDisplays(juce::Graphics& g)
    {
        const auto speed = processor.tapeSpeed.load(std::memory_order_relaxed);
        const auto running = play.getToggleState();
        const auto status = running ? (speed > 0.998f ? "RUNNING" : "STARTING")
                                    : (speed < 0.002f ? "STOPPED" : "BRAKING");
        const auto motorColour = running ? teal : coral;
        const auto captured = processor.capturedLength.load(std::memory_order_relaxed);
        const auto progress = processor.loopProgress.load(std::memory_order_relaxed);
        const auto engaged = hold.getToggleState();

        const juce::Rectangle<float> speedField { 132, 493, 109, 19 };
        const juce::Rectangle<float> loopField { 287, 588, 158, 33 };
        for (const auto& field : { speedField, loopField })
        {
            g.setColour(juce::Colour(0xff151712));
            g.fillRoundedRectangle(field, 5.0f);
            g.setColour(juce::Colour(0xff393c30));
            g.drawRoundedRectangle(field.reduced(0.5f), 4.5f, 1.0f);
        }
        g.setColour(motorColour);
        g.fillEllipse(139.0f, 500.0f, 5.0f, 5.0f);
        textAt(g, status, { 149, 493, 55, 19 }, motorColour, 9.5f,
               juce::Justification::centredLeft, true, true);
        textAt(g, juce::String(juce::roundToInt(speed * 100.0f)) + "%", { 201, 493, 33, 19 },
               cream, 10.0f, juce::Justification::centredRight, false, true);
        const auto message = engaged ? (captured > 0.0f ? "LOOP  " + juce::String(captured, 2) + " s"
                                                         : juce::String("CAPTURING"))
                                     : juce::String("LIVE INPUT");
        textAt(g, message, { 297, 590, 138, 19 }, engaged ? teal : secondary, 10.5f,
               juce::Justification::centredLeft, true, true);
        g.setColour(juce::Colour(0xff3a4438));
        g.fillRoundedRectangle(297.0f, 611.0f, 138.0f, 2.5f, 1.25f);
        if (engaged)
        {
            g.setColour(teal);
            g.fillRoundedRectangle(297.0f, 611.0f, progress * 138.0f, 2.5f, 1.25f);
        }
    }

    void timerCallback() override
    {
        reels.advance(processor.tapeSpeed.load(std::memory_order_relaxed));
        repaint(727, 22, 349, 57);
        repaint(131, 492, 111, 21);
        repaint(286, 587, 160, 35);
    }

    TapeMasterProcessor& processor;
    KnobLook knobLook;
    juce::TooltipWindow tooltip;
    Reels reels;
    TransportKey stop { "Stop", TransportKey::stop, coral };
    TransportKey play { "Play", TransportKey::play, teal };
    TransportKey hold { "Hold", TransportKey::hold, teal };
    std::array<std::unique_ptr<Knob>, tape::parameterCount> knobs;
    std::array<std::unique_ptr<SliderAttachment>, tape::parameterCount> sliderAttachments;
    std::array<TimingButtons, tape::timingParameters.size()> timingButtons;
    std::unique_ptr<juce::ParameterAttachment> motorAttachment, loopAttachment;
    std::unique_ptr<juce::ParameterAttachment> legacySyncAttachment, legacyFeelAttachment;
    float legacySync = 0.0f, legacyFeel = 0.0f;
};

TapeMasterEditor::TapeMasterEditor(TapeMasterProcessor& owner)
    : AudioProcessorEditor(owner), deck(std::make_unique<Deck>(owner))
{
    addAndMakeVisible(*deck);
    setResizable(true, true);
    setResizeLimits(825, 530, 1650, 1059);
    getConstrainer()->setFixedAspectRatio(static_cast<double>(deckWidth) / deckHeight);
    setSize(deckWidth, deckHeight);
}

TapeMasterEditor::~TapeMasterEditor() = default;

void TapeMasterEditor::paint(juce::Graphics& g)
{
    g.fillAll(chassis);
}

void TapeMasterEditor::resized()
{
    const auto scale = std::min(static_cast<float>(getWidth()) / deckWidth,
                                static_cast<float>(getHeight()) / deckHeight);
    deck->setTransform(juce::AffineTransform::scale(scale));
}
