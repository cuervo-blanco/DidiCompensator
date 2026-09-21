#pragma once
#include "Theme.h"
#include <juce_audio_utils/juce_audio_utils.h>

namespace didi_compensator::standalone {

class AudioSettingsPanel final : public juce::Component
{
public:
    AudioSettingsPanel(juce::AudioDeviceManager& devices,
                       juce::Value muteInput,
                       bool hasFeedbackLoop,
                       int maxChannels,
                       Theme& theme);
    ~AudioSettingsPanel() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void childBoundsChanged(juce::Component*) override;
    void setToRecommendedSize();
    void refreshAppearance();

private:
    const bool hasFeedbackLoop;
    Theme& lookAndFeel;
    juce::AudioDeviceSelectorComponent deviceSelector;
    juce::Label shouldMuteLabel;
    juce::ToggleButton shouldMuteButton;
    bool isResizing = false;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AudioSettingsPanel)
};

// The modal manager owns an open dialog. This controller closes it synchronously
// before its borrowed device manager and theme are destroyed.
class AudioSettingsDialog
{
public:
    AudioSettingsDialog(juce::AudioDeviceManager& devices,
                        juce::Value muteInput,
                        bool hasFeedbackLoop,
                        int maxChannels,
                        Theme& theme);
    ~AudioSettingsDialog();
    void show(juce::Component& parent);
    void close();
    void refreshAppearance();

private:
    juce::AudioDeviceManager& devices;
    juce::Value muteInput;
    bool hasFeedbackLoop;
    int maxChannels;
    Theme& theme;
    juce::Component::SafePointer<juce::DialogWindow> dialog;
    juce::Component::SafePointer<AudioSettingsPanel> content;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AudioSettingsDialog)
};
} // namespace didi_compensator::standalone
