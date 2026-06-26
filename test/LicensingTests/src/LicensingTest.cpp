#define UNIT_TESTING
#include <doctest/doctest.h>

#include <DidiCompensate/PluginProcessor.h>

#include <memory>

namespace {

auto makeSnapshot(didi_compensate::licensing::LicenseState state,
                  bool enforcementEnabled,
                  bool allowsProcessing,
                  juce::String headline = {}) -> didi_compensate::licensing::LicenseSnapshot
{
    didi_compensate::licensing::LicenseSnapshot snapshot;
    snapshot.state = state;
    snapshot.headline = headline.isNotEmpty() ? headline : "test";
    snapshot.detail = snapshot.headline;
    snapshot.configured = true;
    snapshot.enforcementEnabled = enforcementEnabled;
    snapshot.allowsProcessing = allowsProcessing;
    snapshot.activated = allowsProcessing;
    return snapshot;
}

struct FakeLicenseService final : didi_compensate::licensing::LicenseService {
    didi_compensate::licensing::LicenseSnapshot snapshot =
        makeSnapshot(didi_compensate::licensing::LicenseState::active, false, true, "active");
    int refreshCalls = 0;
    int activateCalls = 0;
    int deactivateCalls = 0;
    int offlineRequestCalls = 0;
    int offlineResponseCalls = 0;
    juce::String lastLicenseKey;
    juce::File lastFile;

    [[nodiscard]] auto getSnapshot() const -> didi_compensate::licensing::LicenseSnapshot override
    {
        return snapshot;
    }

    [[nodiscard]] auto isEnforcementEnabled() const noexcept -> bool override
    {
        return snapshot.enforcementEnabled;
    }

    auto refresh() -> didi_compensate::licensing::LicenseOperationResult override
    {
        ++refreshCalls;
        return {.succeeded = snapshot.allowsProcessing, .snapshot = snapshot, .message = snapshot.detail};
    }

    auto activateOnline(const juce::String& licenseKey) -> didi_compensate::licensing::LicenseOperationResult override
    {
        ++activateCalls;
        lastLicenseKey = licenseKey;
        snapshot = makeSnapshot(
            didi_compensate::licensing::LicenseState::active, snapshot.enforcementEnabled, true, "activated");
        return {.succeeded = true, .snapshot = snapshot, .message = snapshot.detail};
    }

    auto deactivateCurrentLicense() -> didi_compensate::licensing::LicenseOperationResult override
    {
        ++deactivateCalls;
        snapshot = makeSnapshot(didi_compensate::licensing::LicenseState::notActivated,
                                snapshot.enforcementEnabled,
                                ! snapshot.enforcementEnabled,
                                "deactivated");
        snapshot.activated = false;
        return {.succeeded = true, .snapshot = snapshot, .message = snapshot.detail};
    }

    auto generateOfflineActivationRequest(const juce::String& licenseKey, const juce::File& outputFile)
        -> didi_compensate::licensing::LicenseOperationResult override
    {
        ++offlineRequestCalls;
        lastLicenseKey = licenseKey;
        lastFile = outputFile;
        snapshot = makeSnapshot(didi_compensate::licensing::LicenseState::notActivated,
                                snapshot.enforcementEnabled,
                                ! snapshot.enforcementEnabled,
                                "offline-request");
        snapshot.activated = false;
        return {.succeeded = true, .snapshot = snapshot, .message = snapshot.detail};
    }

    auto applyOfflineActivationResponse(const juce::File& responseFile)
        -> didi_compensate::licensing::LicenseOperationResult override
    {
        ++offlineResponseCalls;
        lastFile = responseFile;
        snapshot = makeSnapshot(
            didi_compensate::licensing::LicenseState::active, snapshot.enforcementEnabled, true, "offline-activated");
        snapshot.offlineActivation = true;
        return {.succeeded = true, .snapshot = snapshot, .message = snapshot.detail};
    }
};

} // namespace

TEST_CASE("processor delegates licensing operations through the injected service")
{
    auto fakeService = std::make_unique<FakeLicenseService>();
    auto* fakeServicePtr = fakeService.get();

    didi_compensate::AudioPluginAudioProcessor processor {std::move(fakeService)};

    CHECK(fakeServicePtr->refreshCalls >= 1);
    CHECK(processor.getLicenseSnapshot().state == didi_compensate::licensing::LicenseState::active);

    const auto activateResult = processor.activateLicenseOnline("BETA-KEY-123");
    CHECK(activateResult.succeeded);
    CHECK(fakeServicePtr->activateCalls == 1);
    CHECK(fakeServicePtr->lastLicenseKey == "BETA-KEY-123");

    const auto offlineRequestFile =
        juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("didi_compensate_activation.req");
    const auto offlineRequestResult = processor.generateOfflineActivationRequest("OFFLINE-KEY-456", offlineRequestFile);
    CHECK(offlineRequestResult.succeeded);
    CHECK(fakeServicePtr->offlineRequestCalls == 1);
    CHECK(fakeServicePtr->lastLicenseKey == "OFFLINE-KEY-456");
    CHECK(fakeServicePtr->lastFile == offlineRequestFile);

    const auto offlineResponseFile =
        juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("didi_compensate_activation.resp");
    const auto offlineResponseResult = processor.applyOfflineActivationResponse(offlineResponseFile);
    CHECK(offlineResponseResult.succeeded);
    CHECK(fakeServicePtr->offlineResponseCalls == 1);
    CHECK(fakeServicePtr->lastFile == offlineResponseFile);
    CHECK(processor.getLicenseSnapshot().offlineActivation);

    const auto deactivateResult = processor.deactivateLicense();
    CHECK(deactivateResult.succeeded);
    CHECK(fakeServicePtr->deactivateCalls == 1);
    CHECK(processor.getLicenseSnapshot().state == didi_compensate::licensing::LicenseState::notActivated);
}

TEST_CASE("enforced inactive license falls back to pass-through audio")
{
    auto fakeService = std::make_unique<FakeLicenseService>();
    fakeService->snapshot = makeSnapshot(didi_compensate::licensing::LicenseState::expired, true, false, "expired");

    didi_compensate::AudioPluginAudioProcessor processor {std::move(fakeService)};
    processor.prepareToPlay(48000.0, 128);

    juce::AudioBuffer<float> buffer(2, 128);
    for(int sample = 0; sample < buffer.getNumSamples(); ++sample) {
        buffer.setSample(0, sample, std::sin(static_cast<float>(sample) * 0.1f));
        buffer.setSample(1, sample, std::cos(static_cast<float>(sample) * 0.07f) * 0.5f);
    }

    juce::AudioBuffer<float> original(buffer);
    juce::MidiBuffer midi;
    processor.processBlock(buffer, midi);

    CHECK(processor.isLicenseEnforced());
    CHECK_FALSE(processor.isLicenseProcessingAllowed());

    for(int channel = 0; channel < buffer.getNumChannels(); ++channel) {
        for(int sample = 0; sample < buffer.getNumSamples(); ++sample) {
            CHECK(buffer.getSample(channel, sample) == doctest::Approx(original.getSample(channel, sample)));
        }
    }
}
