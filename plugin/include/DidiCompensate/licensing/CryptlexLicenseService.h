#pragma once

#include "DidiCompensate/licensing/LicenseService.h"

#include <mutex>

namespace didi_compensate::licensing {

class CryptlexLicenseService final : public LicenseService
{
public:
    CryptlexLicenseService();

    [[nodiscard]] auto getSnapshot() const -> LicenseSnapshot override;
    [[nodiscard]] auto isEnforcementEnabled() const noexcept -> bool override;

    auto refresh() -> LicenseOperationResult override;
    auto activateOnline(const juce::String& licenseKey) -> LicenseOperationResult override;
    auto deactivateCurrentLicense() -> LicenseOperationResult override;
    auto generateOfflineActivationRequest(const juce::String& licenseKey, const juce::File& outputFile)
        -> LicenseOperationResult override;
    auto applyOfflineActivationResponse(const juce::File& responseFile) -> LicenseOperationResult override;

private:
    auto configureSdkIfNeeded() -> LicenseOperationResult;

    LicenseSnapshot snapshot;
    bool sdkConfigured {false};
    mutable std::mutex mutex;
};

} // namespace didi_compensate::licensing
