#include "DidiCompensate/licensing/UnavailableLicenseService.h"

namespace didi_compensate::licensing {
namespace {

    auto makeUnavailableResult(const LicenseSnapshot& snapshot, const juce::String& message) -> LicenseOperationResult
    {
        return {
            .succeeded = false,
            .snapshot = snapshot,
            .message = message.isNotEmpty() ? message : snapshot.detail,
        };
    }

} // namespace

UnavailableLicenseService::UnavailableLicenseService(juce::String reason, bool enforcementEnabled)
{
    snapshot.state = enforcementEnabled ? LicenseState::invalidConfiguration : LicenseState::unavailable;
    snapshot.headline = enforcementEnabled ? "Licensing setup incomplete" : "Licensing unavailable";
    snapshot.detail = reason.isNotEmpty() ? std::move(reason) : "This build does not include licensing support.";
    snapshot.configured = false;
    snapshot.enforcementEnabled = enforcementEnabled;
    snapshot.allowsProcessing = ! enforcementEnabled;
    snapshot.activated = false;
}

auto UnavailableLicenseService::getSnapshot() const -> LicenseSnapshot
{
    return snapshot;
}

auto UnavailableLicenseService::isEnforcementEnabled() const noexcept -> bool
{
    return snapshot.enforcementEnabled;
}

auto UnavailableLicenseService::refresh() -> LicenseOperationResult
{
    return makeUnavailableResult(snapshot, snapshot.detail);
}

auto UnavailableLicenseService::activateOnline(const juce::String& licenseKey) -> LicenseOperationResult
{
    juce::ignoreUnused(licenseKey);
    return makeUnavailableResult(snapshot, "This build cannot activate licenses because Cryptlex is not configured.");
}

auto UnavailableLicenseService::deactivateCurrentLicense() -> LicenseOperationResult
{
    return makeUnavailableResult(snapshot, "This build cannot deactivate licenses because Cryptlex is not configured.");
}

auto UnavailableLicenseService::generateOfflineActivationRequest(const juce::String& licenseKey,
                                                                 const juce::File& outputFile) -> LicenseOperationResult
{
    juce::ignoreUnused(licenseKey, outputFile);
    return makeUnavailableResult(snapshot,
                                 "This build cannot generate offline requests because Cryptlex is not configured.");
}

auto UnavailableLicenseService::applyOfflineActivationResponse(const juce::File& responseFile) -> LicenseOperationResult
{
    juce::ignoreUnused(responseFile);
    return makeUnavailableResult(
        snapshot, "This build cannot import offline activation responses because Cryptlex is not configured.");
}

} // namespace didi_compensate::licensing
