#include "DidiCompensate/licensing/CryptlexLicenseService.h"

#include "DidiCompensateLicensingConfig.h"

#if DIDICOMPENSATE_CRYPTLEX_SDK_AVAILABLE
    #define LEXACTIVATOR_STATIC
    #include "LexActivator.h"
#endif

#include <array>
#include <cstdint>

namespace didi_compensate::licensing {
namespace {

#if DIDICOMPENSATE_CRYPTLEX_SDK_AVAILABLE
    constexpr auto scratchBufferSize = 256U;

    auto getLicensingDataDirectory() -> juce::File
    {
        auto directory = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                             .getChildFile("DidiSounds")
                             .getChildFile("DidiCompensate")
                             .getChildFile("Licensing");
        directory.createDirectory();
        return directory;
    }

    auto fromUnixTimestamp(std::uint32_t timestamp) -> juce::Time
    {
        if(timestamp == 0) {
            return {};
        }

        return juce::Time(static_cast<juce::int64>(timestamp) * 1000);
    }

    auto statusText(int statusCode) -> juce::String
    {
        switch(statusCode) {
            case LA_OK:
                return "License active";
            case LA_EXPIRED:
            case LA_TRIAL_EXPIRED:
            case LA_LOCAL_TRIAL_EXPIRED:
                return "License expired";
            case LA_SUSPENDED:
                return "License suspended";
            case LA_GRACE_PERIOD_OVER:
                return "Offline grace period expired";
            case LA_E_REVOKED:
                return "License revoked";
            case LA_E_ACTIVATION_NOT_FOUND:
                return "Activation not found";
            case LA_E_ACTIVATION_LIMIT:
                return "Activation limit reached";
            case LA_E_LICENSE_KEY:
                return "Invalid license key";
            case LA_E_OFFLINE_RESPONSE_FILE:
                return "Invalid offline activation response";
            case LA_E_OFFLINE_RESPONSE_FILE_EXPIRED:
                return "Offline activation response expired";
            case LA_E_INET:
                return "Cannot reach licensing server";
            case LA_E_FILE_PERMISSION:
                return "No permission to write activation data";
            case LA_E_PRODUCT_ID:
            case LA_E_PRODUCT_DATA:
            case LA_E_PRODUCT_FILE:
                return "Invalid product configuration";
            default:
                return "Licensing error " + juce::String(statusCode);
        }
    }

    auto readWideStringFromSdk(auto&& reader) -> juce::String
    {
        std::array<char, scratchBufferSize> buffer {};
        const auto status = reader(buffer.data(), static_cast<std::uint32_t>(buffer.size()));
        return status == LA_OK ? juce::String {buffer.data()} : juce::String {};
    }

    void populateMetadata(LicenseSnapshot& snapshot)
    {
        snapshot.licenseType =
            readWideStringFromSdk([](char* buffer, std::uint32_t length) { return GetLicenseType(buffer, length); });

        snapshot.activationMode = readWideStringFromSdk([](char* initialMode, std::uint32_t initialLength) {
            std::array<char, scratchBufferSize> currentMode {};
            const auto status = GetActivationMode(
                initialMode, initialLength, currentMode.data(), static_cast<std::uint32_t>(currentMode.size()));
            juce::ignoreUnused(currentMode);
            return status;
        });

        std::array<char, scratchBufferSize> initialActivationMode {};
        std::array<char, scratchBufferSize> currentActivationMode {};
        if(GetActivationMode(initialActivationMode.data(),
                             static_cast<std::uint32_t>(initialActivationMode.size()),
                             currentActivationMode.data(),
                             static_cast<std::uint32_t>(currentActivationMode.size()))
           == LA_OK) {
            snapshot.activationMode = currentActivationMode.data();
            snapshot.offlineActivation = snapshot.activationMode.containsIgnoreCase("offline");
        }

        std::uint32_t expiryDate = 0;
        if(GetLicenseExpiryDate(&expiryDate) == LA_OK) {
            snapshot.expiryDate = fromUnixTimestamp(expiryDate);
        }

        std::uint32_t maintenanceExpiryDate = 0;
        if(GetLicenseMaintenanceExpiryDate(&maintenanceExpiryDate) == LA_OK) {
            snapshot.maintenanceExpiryDate = fromUnixTimestamp(maintenanceExpiryDate);
        }

        std::uint32_t graceExpiryDate = 0;
        if(GetServerSyncGracePeriodExpiryDate(&graceExpiryDate) == LA_OK) {
            snapshot.serverSyncGracePeriodExpiryDate = fromUnixTimestamp(graceExpiryDate);
        }
    }

    auto createSnapshotFromStatus(int statusCode, bool enforcementEnabled, const LicenseSnapshot& previousSnapshot)
        -> LicenseSnapshot
    {
        auto snapshot = previousSnapshot;
        snapshot.statusCode = statusCode;
        snapshot.enforcementEnabled = enforcementEnabled;
        snapshot.configured = true;
        snapshot.trial = statusCode == LA_TRIAL_EXPIRED || statusCode == LA_LOCAL_TRIAL_EXPIRED;

        switch(statusCode) {
            case LA_OK:
                snapshot.state = LicenseState::active;
                snapshot.headline = "License active";
                snapshot.detail = "Cryptlex activation is valid.";
                snapshot.activated = true;
                snapshot.allowsProcessing = true;
                break;

            case LA_EXPIRED:
            case LA_TRIAL_EXPIRED:
            case LA_LOCAL_TRIAL_EXPIRED:
                snapshot.state = LicenseState::expired;
                snapshot.headline = "License expired";
                snapshot.detail = "The current activation has expired.";
                snapshot.activated = true;
                snapshot.allowsProcessing = false;
                break;

            case LA_SUSPENDED:
                snapshot.state = LicenseState::suspended;
                snapshot.headline = "License suspended";
                snapshot.detail = "This activation was suspended on the licensing server.";
                snapshot.activated = true;
                snapshot.allowsProcessing = false;
                break;

            case LA_GRACE_PERIOD_OVER:
                snapshot.state = LicenseState::gracePeriodOver;
                snapshot.headline = "Offline grace period over";
                snapshot.detail = "The app needs to sync with Cryptlex again before processing can continue.";
                snapshot.activated = true;
                snapshot.allowsProcessing = false;
                break;

            case LA_E_REVOKED:
            case LA_E_ACTIVATION_NOT_FOUND:
                snapshot.state = LicenseState::revoked;
                snapshot.headline = "License deactivated";
                snapshot.detail = "This activation is no longer valid.";
                snapshot.activated = false;
                snapshot.allowsProcessing = false;
                break;

            case LA_E_INET:
                snapshot.state = LicenseState::connectionError;
                snapshot.headline = "Cannot reach Cryptlex";
                snapshot.detail = "Network access is unavailable. The last known activation state is being kept.";
                snapshot.activated = previousSnapshot.activated;
                snapshot.allowsProcessing = previousSnapshot.activated || ! enforcementEnabled;
                break;

            case LA_E_PRODUCT_ID:
            case LA_E_PRODUCT_DATA:
            case LA_E_PRODUCT_FILE:
            case LA_E_FILE_PERMISSION:
                snapshot.state = LicenseState::invalidConfiguration;
                snapshot.headline = "Licensing setup incomplete";
                snapshot.detail = statusText(statusCode);
                snapshot.activated = false;
                snapshot.allowsProcessing = ! enforcementEnabled;
                break;

            case LA_E_LICENSE_KEY:
            case LA_E_ACTIVATION_LIMIT:
                snapshot.state = LicenseState::notActivated;
                snapshot.headline = "License not activated";
                snapshot.detail = statusText(statusCode);
                snapshot.activated = false;
                snapshot.allowsProcessing = ! enforcementEnabled;
                break;

            default:
                snapshot.state = LicenseState::error;
                snapshot.headline = "Licensing error";
                snapshot.detail = statusText(statusCode);
                snapshot.activated = previousSnapshot.activated && previousSnapshot.allowsProcessing;
                snapshot.allowsProcessing = previousSnapshot.allowsProcessing || ! enforcementEnabled;
                break;
        }

        if(statusCode == LA_OK || statusCode == LA_EXPIRED || statusCode == LA_SUSPENDED
           || statusCode == LA_GRACE_PERIOD_OVER || statusCode == LA_TRIAL_EXPIRED
           || statusCode == LA_LOCAL_TRIAL_EXPIRED) {
            populateMetadata(snapshot);
        }

        return snapshot;
    }
#endif

    auto makeSimpleResult(const LicenseSnapshot& snapshot, bool succeeded, juce::String message)
        -> LicenseOperationResult
    {
        return {
            .succeeded = succeeded,
            .snapshot = snapshot,
            .message = message.isNotEmpty() ? std::move(message) : snapshot.detail,
        };
    }

} // namespace

CryptlexLicenseService::CryptlexLicenseService()
{
    snapshot.headline = "License not activated";
    snapshot.detail = "Enter a beta key to activate this build.";
    snapshot.state = LicenseState::notActivated;
    snapshot.configured = true;
    snapshot.enforcementEnabled = build_config::enforceLicenses;
    snapshot.allowsProcessing = ! build_config::enforceLicenses;
}

auto CryptlexLicenseService::getSnapshot() const -> LicenseSnapshot
{
    const std::scoped_lock lock {mutex};
    return snapshot;
}

auto CryptlexLicenseService::isEnforcementEnabled() const noexcept -> bool
{
    return build_config::enforceLicenses;
}

auto CryptlexLicenseService::configureSdkIfNeeded() -> LicenseOperationResult
{
    std::scoped_lock lock {mutex};

#if ! DIDICOMPENSATE_CRYPTLEX_SDK_AVAILABLE
    snapshot.state = LicenseState::unavailable;
    snapshot.headline = "Cryptlex SDK unavailable";
    snapshot.detail = "This build was compiled without the licensing SDK.";
    snapshot.configured = false;
    snapshot.enforcementEnabled = false;
    snapshot.allowsProcessing = true;
    return makeSimpleResult(snapshot, false, snapshot.detail);
#else
    if(sdkConfigured) {
        return makeSimpleResult(snapshot, true, snapshot.detail);
    }

    if(! build_config::cryptlexConfigurationAvailable) {
        snapshot.state = LicenseState::invalidConfiguration;
        snapshot.headline = "Cryptlex config missing";
        snapshot.detail = "Product ID or Product.dat is missing from the build configuration.";
        snapshot.configured = false;
        snapshot.allowsProcessing = ! build_config::enforceLicenses;
        return makeSimpleResult(snapshot, false, snapshot.detail);
    }

    const auto dataDirectory = getLicensingDataDirectory();
    if(const auto status = SetDataDirectory(dataDirectory.getFullPathName().toRawUTF8()); status != LA_OK) {
        snapshot = createSnapshotFromStatus(status, build_config::enforceLicenses, snapshot);
        return makeSimpleResult(snapshot, false, "Failed to configure Cryptlex data directory.");
    }

    if(const auto status = SetProductData(build_config::productData); status != LA_OK) {
        snapshot = createSnapshotFromStatus(status, build_config::enforceLicenses, snapshot);
        return makeSimpleResult(snapshot, false, "Failed to load Product.dat into Cryptlex.");
    }

    if(const auto status = SetProductId(build_config::productId, LA_USER); status != LA_OK) {
        snapshot = createSnapshotFromStatus(status, build_config::enforceLicenses, snapshot);
        return makeSimpleResult(snapshot, false, "Failed to set the Cryptlex product ID.");
    }

    SetAppVersion(build_config::appVersion);
    SetReleaseVersion(build_config::appVersion);

    sdkConfigured = true;
    snapshot.configured = true;
    return makeSimpleResult(snapshot, true, snapshot.detail);
#endif
}

auto CryptlexLicenseService::refresh() -> LicenseOperationResult
{
    if(const auto configResult = configureSdkIfNeeded(); ! configResult.succeeded) {
        return configResult;
    }

#if ! DIDICOMPENSATE_CRYPTLEX_SDK_AVAILABLE
    return makeSimpleResult(getSnapshot(), false, "Cryptlex SDK unavailable.");
#else
    std::scoped_lock lock {mutex};
    snapshot = createSnapshotFromStatus(IsLicenseGenuine(), build_config::enforceLicenses, snapshot);
    return makeSimpleResult(snapshot, snapshot.state == LicenseState::active, snapshot.detail);
#endif
}

auto CryptlexLicenseService::activateOnline(const juce::String& licenseKey) -> LicenseOperationResult
{
    if(const auto configResult = configureSdkIfNeeded(); ! configResult.succeeded) {
        return configResult;
    }

#if ! DIDICOMPENSATE_CRYPTLEX_SDK_AVAILABLE
    juce::ignoreUnused(licenseKey);
    return makeSimpleResult(getSnapshot(), false, "Cryptlex SDK unavailable.");
#else
    std::scoped_lock lock {mutex};

    if(const auto status = SetLicenseKey(licenseKey.toRawUTF8()); status != LA_OK) {
        snapshot = createSnapshotFromStatus(status, build_config::enforceLicenses, snapshot);
        return makeSimpleResult(snapshot, false, "Cryptlex rejected the beta key format.");
    }

    snapshot = createSnapshotFromStatus(ActivateLicense(), build_config::enforceLicenses, snapshot);
    return makeSimpleResult(snapshot, snapshot.allowsProcessing, snapshot.detail);
#endif
}

auto CryptlexLicenseService::deactivateCurrentLicense() -> LicenseOperationResult
{
    if(const auto configResult = configureSdkIfNeeded(); ! configResult.succeeded) {
        return configResult;
    }

#if ! DIDICOMPENSATE_CRYPTLEX_SDK_AVAILABLE
    return makeSimpleResult(getSnapshot(), false, "Cryptlex SDK unavailable.");
#else
    std::scoped_lock lock {mutex};
    const auto status = DeactivateLicense();
    if(status == LA_OK) {
        snapshot.state = LicenseState::notActivated;
        snapshot.headline = "License deactivated";
        snapshot.detail = "The current machine activation was removed.";
        snapshot.statusCode = status;
        snapshot.activated = false;
        snapshot.offlineActivation = false;
        snapshot.allowsProcessing = ! build_config::enforceLicenses;
        snapshot.licenseType = {};
        snapshot.activationMode = {};
        snapshot.expiryDate = {};
        snapshot.maintenanceExpiryDate = {};
        snapshot.serverSyncGracePeriodExpiryDate = {};
        return makeSimpleResult(snapshot, true, snapshot.detail);
    }

    snapshot = createSnapshotFromStatus(status, build_config::enforceLicenses, snapshot);
    return makeSimpleResult(snapshot, false, snapshot.detail);
#endif
}

auto CryptlexLicenseService::generateOfflineActivationRequest(const juce::String& licenseKey,
                                                              const juce::File& outputFile) -> LicenseOperationResult
{
    if(const auto configResult = configureSdkIfNeeded(); ! configResult.succeeded) {
        return configResult;
    }

#if ! DIDICOMPENSATE_CRYPTLEX_SDK_AVAILABLE
    juce::ignoreUnused(licenseKey, outputFile);
    return makeSimpleResult(getSnapshot(), false, "Cryptlex SDK unavailable.");
#else
    std::scoped_lock lock {mutex};

    if(const auto status = SetLicenseKey(licenseKey.toRawUTF8()); status != LA_OK) {
        snapshot = createSnapshotFromStatus(status, build_config::enforceLicenses, snapshot);
        return makeSimpleResult(snapshot, false, "Cryptlex rejected the beta key format.");
    }

    const auto status = GenerateOfflineActivationRequest(outputFile.getFullPathName().toRawUTF8());
    if(status == LA_OK) {
        snapshot.statusCode = status;
        snapshot.state = LicenseState::notActivated;
        snapshot.headline = "Offline request created";
        snapshot.detail = "Offline activation request written.";
        snapshot.activated = false;
        snapshot.allowsProcessing = ! build_config::enforceLicenses;
        return makeSimpleResult(snapshot, true, snapshot.detail);
    }

    snapshot = createSnapshotFromStatus(status, build_config::enforceLicenses, snapshot);
    return makeSimpleResult(snapshot, false, snapshot.detail);
#endif
}

auto CryptlexLicenseService::applyOfflineActivationResponse(const juce::File& responseFile) -> LicenseOperationResult
{
    if(const auto configResult = configureSdkIfNeeded(); ! configResult.succeeded) {
        return configResult;
    }

#if ! DIDICOMPENSATE_CRYPTLEX_SDK_AVAILABLE
    juce::ignoreUnused(responseFile);
    return makeSimpleResult(getSnapshot(), false, "Cryptlex SDK unavailable.");
#else
    std::scoped_lock lock {mutex};
    snapshot = createSnapshotFromStatus(
        ActivateLicenseOffline(responseFile.getFullPathName().toRawUTF8()), build_config::enforceLicenses, snapshot);
    return makeSimpleResult(snapshot, snapshot.allowsProcessing, snapshot.detail);
#endif
}

} // namespace didi_compensate::licensing
