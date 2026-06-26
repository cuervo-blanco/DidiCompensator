#pragma once

#include <juce_core/juce_core.h>

namespace didi_compensate::licensing {

enum class LicenseState {
    unavailable = 0,
    notActivated,
    active,
    expired,
    suspended,
    revoked,
    gracePeriodOver,
    invalidConfiguration,
    connectionError,
    error
};

struct LicenseSnapshot {
    LicenseState state {LicenseState::unavailable};
    juce::String headline {"Licensing unavailable"};
    juce::String detail {"This build is not linked against the licensing SDK."};
    juce::String licenseType;
    juce::String activationMode;
    juce::Time expiryDate;
    juce::Time maintenanceExpiryDate;
    juce::Time serverSyncGracePeriodExpiryDate;
    int statusCode {0};
    bool configured {false};
    bool enforcementEnabled {false};
    bool allowsProcessing {true};
    bool activated {false};
    bool trial {false};
    bool offlineActivation {false};
};

struct LicenseOperationResult {
    bool succeeded {false};
    LicenseSnapshot snapshot;
    juce::String message;
};

} // namespace didi_compensate::licensing
