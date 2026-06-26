# Licensing

This project can build with Cryptlex / LexActivator for beta keys and timed activations.

The audio path does not talk to the SDK directly. Licensing is routed through `didi_compensate::licensing::LicenseService`, and the processor only reads an atomic "allowed to process" gate from the latest snapshot.

## What is implemented

- Online activation with a beta key
- Offline activation request file generation
- Offline activation response import
- License deactivation
- Shared per-user activation storage for standalone and plugin builds
- Optional enforcement
  When enforcement is on and the activation is inactive, the processor falls back to pass-through instead of muting
- Test seam for injecting a fake licensing service

## Build options

Configure these before running CMake if you want a licensed beta build:

```bash
-DDIDICOMPENSATE_LEXACTIVATOR_DIR=/absolute/path/to/LexActivator \
-DDIDICOMPENSATE_CRYPTLEX_PRODUCT_ID=xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx \
-DDIDICOMPENSATE_CRYPTLEX_PRODUCT_DAT_FILE=/absolute/path/to/Product.dat \
-DDIDICOMPENSATE_CRYPTLEX_RELEASE_CHANNEL=beta \
-DDIDICOMPENSATE_ENFORCE_LICENSES=ON
```

Notes:

- `DIDICOMPENSATE_ENFORCE_LICENSES=OFF` keeps development builds usable even if the SDK is present.
- `DIDICOMPENSATE_ENFORCE_LICENSES=ON` turns licensing into a hard gate.
- If the local machine has `~/Documents/AudioDev/MConvolve/LexActivator`, CMake will use it automatically as the SDK path unless another path is provided.

## Current limits

- No activation UI has been added yet.
- No periodic background sync has been added yet.
- The build still needs a real DidiCompensate Cryptlex product ID and Product.dat before keys can be issued for this app.

## Main files

- `plugin/include/DidiCompensate/licensing/LicenseTypes.h`
- `plugin/include/DidiCompensate/licensing/LicenseService.h`
- `plugin/include/DidiCompensate/licensing/LicenseServiceFactory.h`
- `plugin/include/DidiCompensate/licensing/CryptlexLicenseService.h`
- `plugin/include/DidiCompensate/licensing/UnavailableLicenseService.h`
- `plugin/src/licensing/CryptlexLicenseService.cpp`
- `plugin/src/licensing/LicenseServiceFactory.cpp`
- `plugin/src/licensing/UnavailableLicenseService.cpp`
- `test/LicensingTests/src/LicensingTest.cpp`
