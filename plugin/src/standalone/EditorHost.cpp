#include "DidiCompensator/standalone/EditorHost.h"
#include "DidiCompensator/PluginEditor.h"

namespace didi_compensator::standalone {

class EditorHost::NotificationArea final : public juce::Component
{
public:
    enum { height = 30 };

    explicit NotificationArea(juce::Button::Listener* settingsButtonListener)
        : notification("notification", {}), settingsButton(TRANS("Settings..."))
    {
        setOpaque(true);

        notification.setColour(juce::Label::textColourId, juce::Colours::black);
        notification.setJustificationType(juce::Justification::centredLeft);

        settingsButton.addListener(settingsButtonListener);

        addAndMakeVisible(notification);
        addAndMakeVisible(settingsButton);
        refreshTranslations();
    }

    void refreshTranslations()
    {
        notification.setText(TRANS("Audio input is muted to avoid feedback loop"), juce::dontSendNotification);
        settingsButton.setButtonText(TRANS("Settings..."));
        resized();
    }

    void paint(juce::Graphics& g) override
    {
        auto bounds = getLocalBounds();

        g.setColour(juce::Colours::darkgoldenrod);
        g.fillRect(bounds.removeFromBottom(1));

        g.setColour(juce::Colours::lightgoldenrodyellow);
        g.fillRect(bounds);
    }

    void resized() override
    {
        auto bounds = getLocalBounds().reduced(5);
        settingsButton.setBounds(bounds.removeFromRight(116));
        notification.setBounds(bounds);
    }

private:
    juce::Label notification;
    juce::TextButton settingsButton;
};

EditorHost::EditorHost(juce::AudioProcessor& processorToUse,
                       juce::Value muteInput,
                       bool hasFeedbackLoop,
                       std::function<void()> showAudioSettings)
    : processor(processorToUse),
      showSettings(std::move(showAudioSettings)),
      notification(std::make_unique<NotificationArea>(static_cast<juce::Button::Listener*>(this))),
      editor(processor.hasEditor() ? processor.createEditorAndMakeActive()
                                   : new juce::GenericAudioProcessorEditor(processor))
{
    inputMutedValue.referTo(muteInput);
    if(editor != nullptr) {
        editor->addComponentListener(this);
        handleMovedOrResized();
        addAndMakeVisible(editor.get());
    }
    addChildComponent(*notification);
    if(hasFeedbackLoop) {
        inputMutedValue.addListener(this);
        shouldShowNotification = inputMutedValue.getValue();
    }
    inputMutedChanged(shouldShowNotification);
}
EditorHost::~EditorHost()
{
    inputMutedValue.removeListener(this);
    if(editor != nullptr) {
        editor->removeComponentListener(this);
        processor.editorBeingDeleted(editor.get());
        editor.reset();
    }
}

void EditorHost::refreshTranslations()
{
    if(auto* dashboardEditor = dynamic_cast<didi_compensator::AudioPluginAudioProcessorEditor*>(editor.get())) {
        dashboardEditor->refreshTranslatedStrings();
    }

    notification->refreshTranslations();
}

void EditorHost::resized()
{
    handleResized();
}

auto EditorHost::getEditorConstrainer() const -> juce::ComponentBoundsConstrainer*
{
    if(auto* activeEditor = editor.get()) {
        return activeEditor->getConstrainer();
    }

    return nullptr;
}

auto EditorHost::getEditorBounds() const -> juce::Rectangle<int>
{
    if(editor != nullptr) {
        return editor->getBounds();
    }

    return {};
}

void EditorHost::setEditorSize(int width, int height)
{
    if(editor == nullptr) {
        return;
    }

    auto newBounds = editor->getBounds();
    newBounds.setSize(width, height);
    editor->setBoundsConstrained(newBounds);
    handleMovedOrResized();
}

auto EditorHost::computeBorder(const juce::DocumentWindow& window) const -> juce::BorderSize<int>
{
    const auto nativeFrame = [&window]() -> juce::BorderSize<int> {
        if(auto* peer = window.getPeer()) {
            if(const auto frameSize = peer->getFrameSizeIfPresent()) {
                return *frameSize;
            }
        }

        return {};
    }();

    return nativeFrame.addedTo(window.getContentComponentBorder())
        .addedTo(juce::BorderSize<int> {shouldShowNotification ? NotificationArea::height : 0, 0, 0, 0});
}

void EditorHost::inputMutedChanged(bool newInputMutedValue)
{
    shouldShowNotification = newInputMutedValue;
    notification->setVisible(shouldShowNotification);

    if(editor != nullptr) {
        const auto extraHeight = shouldShowNotification ? NotificationArea::height : 0;
        const auto rect = getSizeToContainEditor();
        setSize(rect.getWidth(), rect.getHeight() + extraHeight);
    }
}

void EditorHost::valueChanged(juce::Value& value)
{
    inputMutedChanged(value.getValue());
}

void EditorHost::buttonClicked(juce::Button*)
{
    if(showSettings)
        showSettings();
}

void EditorHost::handleResized()
{
    auto bounds = getLocalBounds();

    if(shouldShowNotification) {
        notification->setBounds(bounds.removeFromTop(NotificationArea::height));
    }

    if(editor != nullptr) {
        const auto newPosition = bounds.getTopLeft().toFloat().transformedBy(editor->getTransform().inverted());

        if(preventResizingEditor) {
            editor->setTopLeftPosition(newPosition.roundToInt());
        } else {
            editor->setBoundsConstrained(
                editor->getLocalArea(this, bounds.toFloat()).withPosition(newPosition).toNearestInt());
        }
    }
}

void EditorHost::handleMovedOrResized()
{
    const juce::ScopedValueSetter<bool> resizingScope(preventResizingEditor, true);

    if(editor != nullptr) {
        const auto rect = getSizeToContainEditor();
        setSize(rect.getWidth(), rect.getHeight() + (shouldShowNotification ? NotificationArea::height : 0));
    }
}

void EditorHost::componentMovedOrResized(juce::Component&, bool, bool)
{
    handleMovedOrResized();
}

auto EditorHost::getSizeToContainEditor() const -> juce::Rectangle<int>
{
    if(editor != nullptr) {
        return getLocalArea(editor.get(), editor->getLocalBounds());
    }

    return {};
}

} // namespace didi_compensator::standalone
