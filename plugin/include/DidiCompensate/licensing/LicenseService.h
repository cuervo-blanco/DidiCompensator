#pragma once

#include "DidiCompensate/licensing/LicenseTypes.h"

#include <juce_core/juce_core.h>

namespace didi_compensate::licensing {

class LicenseService
{
public:
    virtual ~LicenseService() = default;

    [[nodiscard]] virtual auto getSnapshot() const -> LicenseSnapshot = 0;
    [[nodiscard]] virtual auto isEnforcementEnabled() const noexcept -> bool = 0;

    virtual auto refresh() -> LicenseOperationResult = 0;
    virtual auto activateOnline(const juce::String& licenseKey) -> LicenseOperationResult = 0;
    virtual auto deactivateCurrentLicense() -> LicenseOperationResult = 0;
    virtual auto generateOfflineActivationRequest(const juce::String& licenseKey, const juce::File& outputFile)
        -> LicenseOperationResult = 0;
    virtual auto applyOfflineActivationResponse(const juce::File& responseFile) -> LicenseOperationResult = 0;
};

} // namespace didi_compensate::licensing
