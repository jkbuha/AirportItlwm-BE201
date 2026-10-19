# AirportItlwm BE201

Experimental Intel BE201 Wi-Fi support for macOS Ventura, integrated into
AirportItlwm. This repository contains the working **stage77** source baseline.
It is a clean public import of the development tree, not an upstream release
from OpenIntelWireless.

## Tested configuration

- Dell XPS 13 9350, Intel Core Ultra 7 256V.
- BE201 Wi-Fi PCI ID `8086:a840`, subsystem `8086:40e0`.
- macOS Ventura 13.7.8, OpenCore, native firmware initialization.
- Native Wi-Fi menu, 2.4/5 GHz discovery, WPA2-Personal/CCMP, saved-network
  reconnection and switching between access points.
- HT20 receive aggregation, normal-ACK TID0 QoS transmit, 32-entry TX window.

An earlier driver baseline held a connection overnight. Stage77 testing includes
repeated downloads and an HT/QoS/RX-aggregation trial; see [validation](docs/VALIDATION.md).
Performance and roaming still need work. This is not yet Linux-equivalent support.

## Build

Requires macOS, Xcode command-line tools with `xcodebuild`, Python 3 and Git.
The tested toolchain is Xcode 26.6; the target is x86_64 Ventura.

```sh
git clone https://github.com/jkbuha/AirportItlwm-BE201.git
cd AirportItlwm-BE201
./scripts/fetch-deps.sh
./scripts/test-host.sh
./scripts/build.sh
```

Output: `build/Release/Ventura/AirportItlwm.kext`.
MacKernelSDK is pinned in `scripts/fetch-deps.sh`. No firmware extraction,
private laboratory source or machine credentials are required.

The default profile initializes firmware during normal driver startup and reads
the permanent MAC from the device. Leave `BE201BootstrapMAC` at its zero
placeholder. The `startup/` service and `configure-device.py` are retained for
older, explicitly deferred experiments; they are **not required for this profile**.

## Install with OpenCore

1. Preserve a verified working EFI backup outside the EFI partition.
2. Remove or disable the previous Wi-Fi driver entry, including an older
   AirportItlwm/itlwm or BE201 laboratory kext. Do not load two Wi-Fi drivers
   against the same device.
3. Copy the built `AirportItlwm.kext` into `EFI/OC/Kexts` and add it to
   `Kernel -> Add` in `config.plist`: executable
   `Contents/MacOS/AirportItlwm`, plist `Contents/Info.plist`, enabled.
   Use `MinKernel=22.0.0`, `MaxKernel=22.99.99` to restrict this Ventura build.
   The bundle may be renamed if its BundlePath entry matches.
4. Validate the OpenCore configuration and reboot. Select your WPA2 network
   using the native Wi-Fi menu. No delayed startup daemon is needed.

Do not replace your complete EFI with another machine's configuration. Bluetooth
uses the separate [BE201Bluetooth](https://github.com/jkbuha/BE201Bluetooth) project.

## Current limits

- Only the listed BE201/Lunar Lake configuration and Ventura target have been
  validated. Other upstream build targets do not imply BE201 support there.
- HT20 only: no VHT/HE/EHT, wider channels, or TX aggregation. 6 GHz is unvalidated.
- WPA3, mandatory PMF, enterprise authentication, AWDL/AirDrop and sleep/wake
  are unvalidated. Do not infer support from upstream AirportItlwm features.
- The menu's security classification and roaming behavior are still experimental.
- Use a recovery boot option when testing changes.

## Source and licensing

Fork baseline: [laobamac/itlwm](https://github.com/laobamac/itlwm), originally
[OpenIntelWireless/itlwm](https://github.com/OpenIntelWireless/itlwm), with OpenBSD
and Linux-derived components. See [provenance](docs/PROVENANCE.md),
[upstream documentation](docs/UPSTREAM-README.md), `LICENSE`, and the retained
per-file notices. Intel firmware is redistributed unchanged under
`iwlwifi-firmware-license`; it is not covered by the source-code GPL.
