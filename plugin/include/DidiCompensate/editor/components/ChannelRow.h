#pragma once

#include <juce_gui_extra/juce_gui_extra.h>

#include <functional>

namespace didi_compensate::editor::components {
struct ChannelRowState {
    juce::String titleText;
    juce::String roleText;
    juce::String lagText;
    juce::String targetDelayText;
    juce::String appliedDelayText;
    juce::String inputLevelText;
    juce::String outputLevelText;
    juce::String confidenceText;
    juce::String polarityText;
    juce::String correlationText;
    juce::Colour titleColour;
    juce::Colour numberColour;
    juce::Colour roleColour;
    juce::Colour lagColour;
    juce::Colour targetDelayColour;
    juce::Colour appliedDelayColour;
    juce::Colour inputLevelColour;
    juce::Colour outputLevelColour;
    juce::Colour confidenceColour;
    juce::Colour polarityColour;
    juce::Colour correlationTextColour;
    juce::Colour correlationMeterColour;
    double inputLevelProgress {0.0};
    double outputLevelProgress {0.0};
    double confidenceProgress {0.0};
    bool inputClip {false};
    bool outputClip {false};
    bool correlationAvailable {false};
    bool alignmentEnabled {false};
    bool alignmentButtonEnabled {false};
    bool gainEnabled {false};
    bool polarityButtonEnabled {false};
    float correlationDisplayValue {0.0f};
};

class ChannelRow final : public juce::Component
{
public:
    using HelpRegistrar = std::function<void(juce::Component&, const juce::String&)>;
    using TitleChangeHandler = std::function<void(const juce::String&)>;

    explicit ChannelRow(int channelIndex);

    void applyTheme();
    void refreshStaticText();
    void setState(const ChannelRowState& newState);
    void setTitleChangeHandler(TitleChangeHandler handler);
    void registerHelpTargets(const HelpRegistrar& registerHelp);
    [[nodiscard]] bool isTitleBeingEdited() const noexcept;

    juce::Slider& gainSlider() noexcept;
    const juce::Slider& gainSlider() const noexcept;
    juce::ToggleButton& alignmentButton() noexcept;
    const juce::ToggleButton& alignmentButton() const noexcept;
    juce::TextButton& polarityButton() noexcept;
    const juce::TextButton& polarityButton() const noexcept;
    juce::Label& titleLabel() noexcept;
    const juce::Label& titleLabel() const noexcept;
    juce::Label& numberLabel() noexcept;
    const juce::Label& numberLabel() const noexcept;

    void resized() override;
    void paint(juce::Graphics& g) override;

private:
    const int channelIndex;
    TitleChangeHandler titleChangeHandler;
    ChannelRowState state;

    juce::Label channelNumberLabel;
    juce::Label channelTitleLabel;
    juce::Label channelRoleLabel;
    juce::Label lagValueLabel;
    juce::Label targetDelayValueLabel;
    juce::Label appliedDelayValueLabel;
    juce::Label inputLevelValueLabel;
    juce::Label outputLevelValueLabel;
    juce::Label confidenceValueLabel;
    juce::Label polarityValueLabel;
    juce::Label correlationValueLabel;
    juce::Slider channelGainSlider;
    juce::ToggleButton channelAlignmentButton;
    juce::TextButton polarityInvertButton;
    std::unique_ptr<juce::Component> inputLevelBar;
    std::unique_ptr<juce::Component> outputLevelBar;
    std::unique_ptr<juce::Component> confidenceBar;

    juce::Rectangle<int> correlationMeterBounds;
    double inputLevelProgress {0.0};
    double outputLevelProgress {0.0};
    double confidenceProgress {0.0};
    bool inputClipIndicator {false};
    bool outputClipIndicator {false};
};
} // namespace didi_compensate::editor::components
