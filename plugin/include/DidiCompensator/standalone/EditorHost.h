#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>

namespace didi_compensator::standalone {

// Owns the editor, not the processor. Destroy this before replacing the processor.
class EditorHost final : public juce::Component,
                         private juce::Value::Listener,
                         private juce::Button::Listener,
                         private juce::ComponentListener
{
public:
    EditorHost(juce::AudioProcessor& processor,
               juce::Value muteInput,
               bool hasFeedbackLoop,
               std::function<void()> showAudioSettings);
    ~EditorHost() override;
    void refreshTranslations();
    void resized() override;
    auto getEditorConstrainer() const -> juce::ComponentBoundsConstrainer*;
    auto getEditorBounds() const -> juce::Rectangle<int>;
    void setEditorSize(int width, int height);
    auto computeBorder(const juce::DocumentWindow& window) const -> juce::BorderSize<int>;

private:
    class NotificationArea;
    void inputMutedChanged(bool muted);
    void valueChanged(juce::Value& value) override;
    void buttonClicked(juce::Button*) override;
    void componentMovedOrResized(juce::Component&, bool, bool) override;
    void handleResized();
    void handleMovedOrResized();
    auto getSizeToContainEditor() const -> juce::Rectangle<int>;
    juce::AudioProcessor& processor;
    std::function<void()> showSettings;
    std::unique_ptr<NotificationArea> notification;
    std::unique_ptr<juce::AudioProcessorEditor> editor;
    juce::Value inputMutedValue;
    bool shouldShowNotification = false;
    bool preventResizingEditor = false;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EditorHost)
};
} // namespace didi_compensator::standalone
