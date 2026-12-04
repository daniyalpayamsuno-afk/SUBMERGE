#include <juce_audio_utils/juce_audio_utils.h>
#include <BinaryData.h>
#include "Presets.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace submerge
{
using State = juce::AudioProcessorValueTreeState;
constexpr auto depthId = "depth";
constexpr auto pressureId = "pressure";
constexpr auto mixId = "mix";
constexpr auto bypassId = "bypass";

State::ParameterLayout makeLayout()
{
    State::ParameterLayout layout;
    const auto add = [&layout](const char* id, const char* name, float initial)
    {
        layout.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { id, 1 }, name, juce::NormalisableRange<float> { 0, 100, 0.1f },
            initial, juce::AudioParameterFloatAttributes().withLabel("%")));
    };
    add(depthId, "Depth", presets[0].depth);
    add(pressureId, "Pressure", presets[0].pressure);
    add(mixId, "Mix", presets[0].mix);
    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { bypassId, 1 }, "Bypass", false));
    return layout;
}

class Processor final : public juce::AudioProcessor
{
public:
    Processor() : AudioProcessor(BusesProperties()
                    .withInput("Input", juce::AudioChannelSet::stereo(), true)
                    .withOutput("Output", juce::AudioChannelSet::stereo(), true)) {}

    const juce::String getName() const override { return "SUBMERGE"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.16; }
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Factory"; }
    void changeProgramName(int, const juce::String&) override {}
    juce::AudioProcessorParameter* getBypassParameter() const override
    {
        return state.getParameter(bypassId);
    }

    bool isBusesLayoutSupported(const BusesLayout& layout) const override
    {
        const auto output = layout.getMainOutputChannelSet();
        return layout.getMainInputChannelSet() == output
            && (output == juce::AudioChannelSet::mono() || output == juce::AudioChannelSet::stereo());
    }

    void prepareToPlay(double sampleRate, int) override
    {
        rate = sampleRate;
        const auto samples = [this](double seconds)
        {
            return juce::jmax(1, juce::roundToInt(rate * seconds));
        };
        delay.setSize(2, samples(0.050) + 1);
        delay.clear();
        taps = {{{samples(0.009), samples(0.023), samples(0.036)},
                 {samples(0.012), samples(0.019), samples(0.041)}}};
        writeIndex = 0;
        filters = {};
        envelope = 0.0f;
        attack = 1.0f - std::exp(-1.0f / static_cast<float>(rate * 0.0015));
        release = 1.0f - std::exp(-1.0f / static_cast<float>(rate * 0.055));
        resetSmoother(cutoff, cutoffCoefficient(depth->load() * 0.01f), 0.045);
        resetSmoother(depthSmooth, depth->load() * 0.01f, 0.045);
        resetSmoother(pressureSmooth, pressure->load() * 0.01f, 0.045);
        resetSmoother(mixSmooth, mix->load() * 0.01f, 0.025);
        resetSmoother(active, bypass->load() < 0.5f ? 1.0f : 0.0f, 0.012);
    }

    void releaseResources() override {}

    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
    {
        process(buffer, false);
    }

    void processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
    {
        process(buffer, true);
    }

    void getStateInformation(juce::MemoryBlock& bytes) override
    {
        if (const auto xml = state.copyState().createXml())
            copyXmlToBinary(*xml, bytes);
    }

    void setStateInformation(const void* bytes, int size) override
    {
        if (auto xml = getXmlFromBinary(bytes, size))
            if (xml->hasTagName(state.state.getType().toString()))
                state.replaceState(juce::ValueTree::fromXml(*xml));
    }

    void loadPreset(std::size_t index)
    {
        if (index >= presets.size())
            return;
        const auto& preset = presets[index];
        setValue(depthId, preset.depth);
        setValue(pressureId, preset.pressure);
        setValue(mixId, preset.mix);
    }

    int matchingPreset() const noexcept
    {
        const auto d = depth->load(), p = pressure->load(), m = mix->load();
        for (std::size_t i = 0; i < presets.size(); ++i)
        {
            const auto& preset = presets[i];
            if (std::abs(preset.depth - d) < 0.04f && std::abs(preset.pressure - p) < 0.04f
                && std::abs(preset.mix - m) < 0.04f)
                return static_cast<int>(i);
        }
        return -1;
    }

    State state { *this, nullptr, "SUBMERGE_STATE", makeLayout() };

private:
    using Smoother = juce::SmoothedValue<float>;
    struct Filter { float first = 0, second = 0; };

    void resetSmoother(Smoother& value, float initial, double duration)
    {
        value.reset(rate, duration);
        value.setCurrentAndTargetValue(initial);
    }

    float cutoffCoefficient(float d) const noexcept
    {
        const auto hi = juce::jmin(19000.0f, static_cast<float>(rate * 0.43));
        const auto hz = hi * std::pow(195.0f / hi, d);
        return 1.0f - std::exp(-juce::MathConstants<float>::twoPi * hz / static_cast<float>(rate));
    }

    void setValue(const char* id, float value)
    {
        auto& param = *state.getParameter(id);
        const auto normalized = param.convertTo0to1(value);
        if (param.getValue() != normalized)
        {
            param.beginChangeGesture();
            param.setValueNotifyingHost(normalized);
            param.endChangeGesture();
        }
    }

    void process(juce::AudioBuffer<float>& buffer, bool hostBypassed) noexcept
    {
        juce::ScopedNoDenormals noDenormals;
        const int channels = juce::jmin(2, getTotalNumInputChannels(), buffer.getNumChannels());
        for (int c = channels; c < buffer.getNumChannels(); ++c)
            buffer.clear(c, 0, buffer.getNumSamples());
        if (channels == 0 || delay.getNumSamples() == 0)
            return;

        const auto d = depth->load() * 0.01f;
        if (d != depthSmooth.getTargetValue())
            cutoff.setTargetValue(cutoffCoefficient(d));
        depthSmooth.setTargetValue(d);
        pressureSmooth.setTargetValue(pressure->load() * 0.01f);
        mixSmooth.setTargetValue(mix->load() * 0.01f);
        active.setTargetValue(!hostBypassed && bypass->load() < 0.5f ? 1.0f : 0.0f);

        const auto length = delay.getNumSamples();
        auto* const* audio = buffer.getArrayOfWritePointers();
        auto* const* history = delay.getArrayOfWritePointers();
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            float peak = 0.0f;
            for (int c = 0; c < channels; ++c)
                peak = std::max(peak, std::abs(audio[c][i]));
            envelope += (peak - envelope) * (peak > envelope ? attack : release);
            const auto coefficient = cutoff.getNextValue();
            const auto immersion = depthSmooth.getNextValue();
            const auto force = pressureSmooth.getNextValue();
            const auto blend = mixSmooth.getNextValue() * active.getNextValue();
            const auto compression = 1.0f / (1.0f + force * juce::jmax(0.0f, envelope - 0.14f) * 2.8f);
            const auto echo = force * (0.13f + 0.23f * immersion);

            for (int c = 0; c < channels; ++c)
            {
                const auto dry = audio[c][i];
                auto& f = filters[static_cast<std::size_t>(c)];
                f.first += coefficient * (dry - f.first);
                f.second += coefficient * (f.first - f.second);
                const auto filtered = dry + (f.second - dry) * juce::jmin(1.0f, immersion * 4.0f);
                const auto direct = filtered * compression;
                auto* ring = history[c];
                const auto& tap = taps[static_cast<std::size_t>(c)];
                const auto reflections = 0.54f * ring[(writeIndex + length - tap[0]) % length]
                                       + 0.29f * ring[(writeIndex + length - tap[1]) % length]
                                       + 0.17f * ring[(writeIndex + length - tap[2]) % length];
                ring[writeIndex] = direct;
                const auto wet = direct * (1.0f - echo) + reflections * echo;
                audio[c][i] = dry + blend * (wet - dry);
            }
            if (++writeIndex == length)
                writeIndex = 0;
        }
    }

    const std::atomic<float>* depth = state.getRawParameterValue(depthId);
    const std::atomic<float>* pressure = state.getRawParameterValue(pressureId);
    const std::atomic<float>* mix = state.getRawParameterValue(mixId);
    const std::atomic<float>* bypass = state.getRawParameterValue(bypassId);
    double rate = 48000.0;
    float envelope = 0, attack = 0, release = 0;
    int writeIndex = 0;
    std::array<std::array<int, 3>, 2> taps {};
    std::array<Filter, 2> filters {};
    juce::AudioBuffer<float> delay;
    Smoother cutoff, depthSmooth, pressureSmooth, mixSmooth, active;
};

juce::Image imageFrom(const void* data, int bytes)
{
    return juce::ImageCache::getFromMemory(data, bytes);
}

class GlassLook final : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h,
                          float position, float start, float end, juce::Slider&) override
    {
        const auto size = static_cast<float>(juce::jmin(w, h)) - 6.0f;
        const auto rect = juce::Rectangle<float>(size, size)
            .withCentre(juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                        static_cast<float>(w), static_cast<float>(h)).getCentre());
        const auto centre = rect.getCentre();
        g.drawImage(socket, rect);
        const float angle = start + (end - start) * position;
        {
            const juce::Graphics::ScopedSaveState save(g);
            g.addTransform(juce::AffineTransform::rotation(angle, centre.x, centre.y));
            g.drawImage(knob, rect.reduced(size * 0.135f));
            const auto mark = juce::Rectangle<float>(size * 0.024f, size * 0.125f)
                .withCentre({centre.x, centre.y - size * 0.28f});
            g.setColour(juce::Colour(0xff07313d));
            g.fillRoundedRectangle(mark.expanded(2.0f), 4.0f);
            g.setColour(juce::Colour(0xffe6ffff));
            g.fillRoundedRectangle(mark, 3.0f);
        }
    }

    void drawLinearSlider(juce::Graphics& g, int x, int y, int w, int h, float position,
                          float, float, juce::Slider::SliderStyle, juce::Slider&) override
    {
        const auto cx = static_cast<float>(x) + static_cast<float>(w) * 0.5f;
        const float trackHeight = static_cast<float>(h) + 18.0f;
        const float trackWidth = juce::jmin(43.0f, trackHeight * 0.22f);
        g.drawImage(track, { cx - trackWidth / 2.0f, static_cast<float>(y) - 9.0f, trackWidth, trackHeight });
        g.drawImage(thumb, { cx - 30.0f, position - 21.0f, 60.0f, 42.0f });
    }

    int getSliderThumbRadius(juce::Slider&) override { return 21; }

    void drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&,
                              bool hover, bool down) override
    {
        g.drawImage(button, b.getLocalBounds().toFloat());
        if (hover || b.hasKeyboardFocus(false) || b.getToggleState())
        {
            g.setColour(juce::Colours::white.withAlpha(down ? 0.30f : 0.15f));
            g.fillRoundedRectangle(b.getLocalBounds().toFloat().reduced(3.0f), 13.0f);
        }
    }

private:
    const juce::Image socket = imageFrom(BinaryData::socket_png, BinaryData::socket_pngSize);
    const juce::Image knob = imageFrom(BinaryData::knob_png, BinaryData::knob_pngSize);
    const juce::Image track = imageFrom(BinaryData::track_png, BinaryData::track_pngSize);
    const juce::Image thumb = imageFrom(BinaryData::thumb_png, BinaryData::thumb_pngSize);
    const juce::Image button = imageFrom(BinaryData::button_png, BinaryData::button_pngSize);
};

class Editor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Editor(Processor& processor)
        : AudioProcessorEditor(processor), owner(processor)
    {
        setLookAndFeel(&glass);
        setup(depth, "Depth", "Darkens the tone as you dive", 45, true);
        setup(pressure, "Pressure", "Softens attacks and adds close reflections", 28, false);
        setup(mix, "Mix", "Blends original and submerged signal", 73, false);
        for (auto* b : { &presetButton, &bypass })
        {
            b->setColour(juce::TextButton::textColourOffId, juce::Colours::white);
            b->setColour(juce::TextButton::textColourOnId, juce::Colours::white);
            b->setWantsKeyboardFocus(true);
            addAndMakeVisible(b);
        }
        presetButton.setTitle("Factory presets");
        presetButton.setTooltip("Open the factory preset menu");
        presetButton.onClick = [this] { showPresets(); };
        bypass.setClickingTogglesState(true);
        bypass.setTitle("Bypass");
        bypass.setTooltip("Toggle effect bypass");
        bypass.onStateChange = [this] { refreshBypass(); };

        depthAttachment = std::make_unique<State::SliderAttachment>(owner.state, depthId, depth);
        pressureAttachment = std::make_unique<State::SliderAttachment>(owner.state, pressureId, pressure);
        mixAttachment = std::make_unique<State::SliderAttachment>(owner.state, mixId, mix);
        bypassAttachment = std::make_unique<State::ButtonAttachment>(owner.state, bypassId, bypass);

        setResizable(true, true);
        setResizeLimits(580, 362, 1248, 780);
        if (auto* constrainer = getConstrainer())
            constrainer->setFixedAspectRatio(1.6);
        setSize(768, 480);
        refreshBypass();
        timerCallback();
        startTimerHz(12);
    }

    ~Editor() override
    {
        stopTimer();
        setLookAndFeel(nullptr);
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colour(0xff142e35));
        auto area = getLocalBounds().toFloat();
        g.drawImage(panel, area);
        g.setColour(juce::Colour(0x44e4fbfd));
        g.fillRoundedRectangle(area.reduced(12.0f), 19.0f);
        g.setColour(ink);
        g.setFont(juce::FontOptions(static_cast<float>(getHeight()) * 0.031f, juce::Font::bold).withKerningFactor(0.12f));
        g.drawFittedText("D.A PRODUCTION", box(32, 21, 365, 26), juce::Justification::centredLeft, 1);
        g.setFont(juce::FontOptions(static_cast<float>(getHeight()) * 0.095f, juce::Font::bold).withKerningFactor(0.04f));
        g.drawFittedText("SUBMERGE", box(29, 49, 490, 65), juce::Justification::centredLeft, 1);
        g.setColour(juce::Colour(0x6034606a));
        g.fillRoundedRectangle(box(428, 132, 281, 290).toFloat(), 22.0f);
        g.setColour(ink);
        g.setFont(juce::FontOptions(static_cast<float>(getHeight()) * 0.034f, juce::Font::bold).withKerningFactor(0.07f));
        g.drawFittedText("DEPTH", box(74, 403, 270, 31), juce::Justification::centred, 1);
        g.setColour(juce::Colour(0xffefffff));
        g.drawFittedText("PRESSURE", box(442, 143, 125, 29), juce::Justification::centred, 1);
        g.drawFittedText("MIX", box(568, 143, 125, 29), juce::Justification::centred, 1);
    }

    void resized() override
    {
        depth.setBounds(box(68, 122, 282, 279));
        pressure.setBounds(box(453, 174, 102, 220));
        mix.setBounds(box(581, 174, 102, 220));
        presetButton.setBounds(box(495, 47, 225, 46));
        bypass.setBounds(box(598, 431, 112, 33));
    }

private:
    juce::Rectangle<int> box(int x, int y, int w, int h) const
    {
        const auto sx = static_cast<float>(getWidth()) / 768.0f;
        const auto sy = static_cast<float>(getHeight()) / 480.0f;
        return { juce::roundToInt(x * sx), juce::roundToInt(y * sy),
                 juce::roundToInt(w * sx), juce::roundToInt(h * sy) };
    }

    void setup(juce::Slider& slider, const char* label, const char* help, double initial, bool rotary)
    {
        slider.setName(label);
        slider.setTitle(label);
        slider.setTooltip(help);
        slider.setSliderStyle(rotary ? juce::Slider::RotaryHorizontalVerticalDrag : juce::Slider::LinearVertical);
        if (rotary)
            slider.setRotaryParameters(juce::MathConstants<float>::pi * 1.25f,
                                       juce::MathConstants<float>::pi * 2.75f, true);
        slider.setMouseDragSensitivity(190);
        slider.setRange(0.0, 100.0, 0.1);
        slider.setNumDecimalPlacesToDisplay(1);
        slider.setTextValueSuffix(" %");
        slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 70, 24);
        slider.setColour(juce::Slider::textBoxTextColourId, ink);
        slider.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xffd9f5f6));
        slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colour(0xff60979e));
        slider.setDoubleClickReturnValue(true, initial);
        slider.setWantsKeyboardFocus(true);
        addAndMakeVisible(slider);
    }

    void showPresets()
    {
        juce::PopupMenu menu;
        const auto current = owner.matchingPreset();
        for (std::size_t group = 0; group < categories.size(); ++group)
        {
            juce::PopupMenu entries;
            for (std::size_t i = group * 10; i < group * 10 + 10; ++i)
                entries.addItem(static_cast<int>(i + 1), presets[i].name, true, current == static_cast<int>(i));
            menu.addSubMenu(categories[group], entries);
        }
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&presetButton),
            [safe = juce::Component::SafePointer<Editor>(this)](int id)
            {
                if (safe != nullptr && id > 0 && id <= static_cast<int>(presets.size()))
                {
                    safe->owner.loadPreset(static_cast<std::size_t>(id - 1));
                    safe->timerCallback();
                }
            });
    }

    void refreshBypass()
    {
        bypass.setButtonText(bypass.getToggleState() ? "BYPASSED" : "ACTIVE");
    }

    void timerCallback() override
    {
        const auto current = owner.matchingPreset();
        if (current != shownPreset)
        {
            shownPreset = current;
            const auto text = current < 0 ? juce::String("Custom")
                                         : juce::String(presets[static_cast<std::size_t>(current)].name);
            presetButton.setButtonText(text + "  " + juce::String::charToString(0x25be));
        }
    }

    Processor& owner;
    GlassLook glass;
    const juce::Colour ink { 0xff073039 };
    const juce::Image panel = imageFrom(BinaryData::panel_png, BinaryData::panel_pngSize);
    juce::Slider depth, pressure, mix;
    juce::TextButton presetButton, bypass;
    juce::TooltipWindow tooltips { this, 700 };
    std::unique_ptr<State::SliderAttachment> depthAttachment, pressureAttachment, mixAttachment;
    std::unique_ptr<State::ButtonAttachment> bypassAttachment;
    int shownPreset = -2;
};

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
} // namespace submerge

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new submerge::Processor();
}
