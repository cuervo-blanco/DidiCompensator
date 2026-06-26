#include "DidiCompensate/licensing/LicenseServiceFactory.h"

#include "DidiCompensate/licensing/CryptlexLicenseService.h"
#include "DidiCompensate/licensing/UnavailableLicenseService.h"

#include "DidiCompensateLicensingConfig.h"

#include <memory>

namespace didi_compensate::licensing {

auto createDefaultLicenseService() -> std::unique_ptr<LicenseService>
{
    if constexpr(build_config::cryptlexSdkAvailable) {
        if constexpr(build_config::cryptlexConfigurationAvailable) {
            return std::make_unique<CryptlexLicenseService>();
        }

        return std::make_unique<UnavailableLicenseService>(
            "Cryptlex SDK is linked, but the product configuration is missing. Set DIDICOMPENSATE_CRYPTLEX_PRODUCT_ID"
            " and DIDICOMPENSATE_CRYPTLEX_PRODUCT_DAT_FILE before building a licensed beta.",
            build_config::enforceLicenses);
    }

    return std::make_unique<UnavailableLicenseService>(
        "Cryptlex SDK not linked. Set DIDICOMPENSATE_LEXACTIVATOR_DIR before configuring the project if you want"
        " licensing enabled.",
        build_config::enforceLicenses);
}

} // namespace didi_compensate::licensing
