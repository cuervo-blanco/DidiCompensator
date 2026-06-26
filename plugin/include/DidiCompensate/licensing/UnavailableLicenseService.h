#pragma once

#include "DidiCompensate/licensing/LicenseService.h"

namespace didi_compensate::licensing {

class UnavailableLicenseService final : public LicenseService
{
public:
    explicit UnavailableLicenseService(juce::String reason, bool enforcementEnabled = false);

    [[nodiscard]] auto getSnapshot() const -> LicenseSnapshot override;
    [[nodiscard]] auto isEnforcementEnabled() const noexcept -> bool override;

    auto refresh() -> LicenseOperationResult override;
    auto activateOnline(const juce::String& licenseKey) -> LicenseOperationResult override;
    auto deactivateCurrentLicense() -> LicenseOperationResult override;
    auto generateOfflineActivationRequest(const juce::String& licenseKey, const juce::File& outputFile)
        -> LicenseOperationResult override;
    auto applyOfflineActivationResponse(const juce::File& responseFile) -> LicenseOperationResult override;

private:
    LicenseSnapshot snapshot;
};

} // namespace didi_compensate::licensing
