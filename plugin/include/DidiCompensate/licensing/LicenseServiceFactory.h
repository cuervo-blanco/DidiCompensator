#pragma once

#include "DidiCompensate/licensing/LicenseService.h"

#include <memory>

namespace didi_compensate::licensing {

[[nodiscard]] auto createDefaultLicenseService() -> std::unique_ptr<LicenseService>;

} // namespace didi_compensate::licensing
