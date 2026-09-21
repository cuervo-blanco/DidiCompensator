#include "DidiCompensator/standalone/AudioSettings.h"

namespace didi_compensator::standalone {

AudioSettingsPanel::AudioSettingsPanel(juce::AudioDeviceManager& devices,
                                       juce::Value muteInput,
                                       bool feedback,
                                       int maxChannels,
                                       Theme& theme)
    : hasFeedbackLoop(feedback),
      lookAndFeel(theme),
      deviceSelector(devices, 0, maxChannels, 0, maxChannels, false, false, true, false),
      shouldMuteLabel({}, TRANS("Feedback Loop:")),
      shouldMuteButton(TRANS("Mute audio input"))
{
    setOpaque(true);
    setLookAndFeel(&lookAndFeel);
    deviceSelector.setLookAndFeel(&lookAndFeel);
    shouldMuteButton.setClickingTogglesState(true);
    shouldMuteButton.getToggleStateValue().referTo(muteInput);
    addAndMakeVisible(deviceSelector);
    if(hasFeedbackLoop) {
        addAndMakeVisible(shouldMuteButton);
        addAndMakeVisible(shouldMuteLabel);
        shouldMuteLabel.attachToComponent(&shouldMuteButton, true);
    }
    refreshAppearance();
}
AudioSettingsPanel::~AudioSettingsPanel()
{
    deviceSelector.setLookAndFeel(nullptr);
    setLookAndFeel(nullptr);
}

void AudioSettingsPanel::paint(juce::Graphics& g)
{
    g.fillAll(Theme::backgroundColour());
}

void AudioSettingsPanel::resized()
{
    const juce::ScopedValueSetter<bool> scope(isResizing, true);

    auto bounds = getLocalBounds();

    if(hasFeedbackLoop) {
        const auto itemHeight = deviceSelector.getItemHeight();
        auto extra = bounds.removeFromTop(itemHeight);
        const auto separatorHeight = itemHeight >> 1;

        shouldMuteButton.setBounds(juce::Rectangle<int>(
            extra.proportionOfWidth(0.35f), separatorHeight, extra.proportionOfWidth(0.60f), itemHeight));
        bounds.removeFromTop(separatorHeight);
    }

    deviceSelector.setBounds(bounds);
}

void AudioSettingsPanel::childBoundsChanged(juce::Component* childComp)
{
    if(! isResizing && childComp == &deviceSelector) {
        setToRecommendedSize();
    }
}

void AudioSettingsPanel::setToRecommendedSize()
{
    const auto extraHeight = [&] {
        if(! hasFeedbackLoop) {
            return 0;
        }

        const auto itemHeight = deviceSelector.getItemHeight();
        return itemHeight + (itemHeight >> 1);
    }();

    setSize(getWidth(), deviceSelector.getHeight() + extraHeight);
}

void AudioSettingsPanel::refreshAppearance()
{
    lookAndFeel.refreshColours();
    repaint();
    deviceSelector.repaint();
    shouldMuteLabel.repaint();
    shouldMuteButton.repaint();
}

AudioSettingsDialog::AudioSettingsDialog(juce::AudioDeviceManager& devicesToUse,
                                         juce::Value mute,
                                         bool feedback,
                                         int maximumChannels,
                                         Theme& themeToUse)
    : devices(devicesToUse), muteInput(mute), hasFeedbackLoop(feedback), maxChannels(maximumChannels), theme(themeToUse)
{
}
AudioSettingsDialog::~AudioSettingsDialog()
{
    close();
}
void AudioSettingsDialog::show(juce::Component& parent)
{
    if(dialog != nullptr) {
        dialog->toFront(true);
        return;
    }
    juce::DialogWindow::LaunchOptions options;
    auto panel = std::make_unique<AudioSettingsPanel>(devices, muteInput, hasFeedbackLoop, maxChannels, theme);
    auto* panelPtr = panel.get();
    panel->setSize(500, 550);
    panel->setToRecommendedSize();
    options.content.setOwned(panel.release());
    options.dialogTitle = TRANS("Audio Settings");
    options.dialogBackgroundColour = Theme::backgroundColour();
    options.componentToCentreAround = &parent;
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = true;
    options.resizable = false;
    if(auto* window = options.launchAsync()) {
        window->setLookAndFeel(&theme);
        dialog = window;
        content = panelPtr;
        refreshAppearance();
    }
}
void AudioSettingsDialog::close()
{
    if(dialog != nullptr) {
        dialog->exitModalState(0);
        dialog->setLookAndFeel(nullptr);
        delete dialog.getComponent();
    }
    dialog = nullptr;
    content = nullptr;
}
void AudioSettingsDialog::refreshAppearance()
{
    if(content != nullptr)
        content->refreshAppearance();
    if(dialog != nullptr) {
        dialog->setBackgroundColour(Theme::backgroundColour());
        dialog->repaint();
    }
}
} // namespace didi_compensator::standalone
