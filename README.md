# AirportItlwm BE201

Experimental Intel BE201 Wi-Fi support for macOS Ventura, integrated into
AirportItlwm. This development branch contains **stage99**, including opt-in
VHT/80 MHz support. It builds on the original stage77 public import and is not
an upstream release from OpenIntelWireless.

## Tested configuration

- Dell XPS 13 9350, Intel Core Ultra 7 256V.
- BE201 Wi-Fi PCI ID `8086:a840`, subsystem `8086:40e0`.
- macOS Ventura 13.7.8, OpenCore, native firmware initialization.
- Native Wi-Fi menu, 2.4/5 GHz discovery, WPA2-Personal/CCMP, saved-network
  reconnection and switching between access points.
- HT20 receive aggregation, normal-ACK TID0 QoS transmit, 32-entry TX window.
- Stage99: opt-in 5 GHz VHT20/40/80, up to two streams and MCS0–7.

Stage99 completed 664 MiB of verified traffic with a direct-download median of
256.11 Mbit/s (32.01 MB/s) and no disconnect or crypto-error increments; see
[validation](docs/VALIDATION.md). An earlier baseline held a connection overnight;
stage99 still needs a longer soak and roaming tests. This is not yet
Linux-equivalent support.

## Build

Requires macOS, Xcode command-line tools with `xcodebuild`, Python 3 and Git.
The tested toolchain is Xcode 26.6; the target is x86_64 Ventura.

```sh
git clone --branch fix/stage99-vht80 https://github.com/jkbuha/AirportItlwm-BE201.git
cd AirportItlwm-BE201
./scripts/fetch-deps.sh
./scripts/test-host.sh
./scripts/build.sh
```

Output: `build/Release/Ventura/AirportItlwm.kext`.
MacKernelSDK is pinned in `scripts/fetch-deps.sh`. No firmware extraction,
private laboratory source or machine credentials are required.

Stage99 keeps VHT disabled by default. To opt in, set `BE201VHT80Enabled` to
`true` in the BE201 personality of `AirportItlwm-Monterey-Info.plist` before
building. Read the [VHT scope, fallback and validation](docs/stage99-vht80.md)
before replacing a working kext. Hardware and current regulatory permission
checks still apply; enabling the property does not guarantee 80 MHz operation.

The default profile initializes firmware during normal driver startup and reads
the permanent MAC from the device. Leave `BE201BootstrapMAC` at its zero
placeholder. The `startup/` service and `configure-device.py` are retained for
older, explicitly deferred experiments; they are **not required for this profile**.

## Experimental Tahoe adapter

The Tahoe target includes BE201-specific PCI matching and selects the native
CNVio3 backend without the legacy MSI-X reconfiguration. It uses the native
Tahoe Wi-Fi interfaces instead of the Ventura legacy Wi-Fi dependencies.
Hardware validation of this adapter is pending; Ventura remains the tested
release configuration.

The Tahoe BE201 diagnostic records bounded WCL scan/join return values as
`BE201WCL*` properties on the controller. It records at most eight scan and
scan-finish results, eight join-decode failures and 32 join outcomes. Each
join result is preserved separately. The observer runs inside existing gated
paths, preserves operation results and never records credentials, SSIDs or
BSSIDs. These properties distinguish a rejected join request from firmware
authentication failure; they do not change scanning or association behavior.

BE201 on Tahoe currently supports the hardware MAC address only. Requests to
change that address return unsupported before BSD or firmware changes; the
backend does not yet implement WCL private-MAC reconfiguration. Replays of the
current address still synchronize BSD without restarting firmware. Set Private
Wi-Fi Address to Off for a connection test if macOS requires an address change.
Other backends and Ventura's BE201 path are unchanged.

Build it after fetching dependencies and passing host tests:

```sh
xcodebuild -project itlwm.xcodeproj -target AirportItlwm-Tahoe -configuration Release
```

Output: `build/Release/Tahoe/AirportItlwm.kext`. Restrict its OpenCore entry to
`MinKernel=25.0.0`, `MaxKernel=25.99.99`. Keep a separate working EFI recovery
configuration. Do not load the Ventura and Tahoe bundles on the same kernel.
The per-device `BE201VHT80Enabled` option is in `AirportItlwm/WCL/Info.plist`,
under `itlwm-BE201`, and defaults to false.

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
- VHT is opt-in and limited to 5 GHz, at most 80 MHz/two streams/MCS0–7.
  No HE/EHT, 160/80+80 MHz, TX aggregation or validated 6 GHz support.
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

### Upstream association corrections under test

This branch includes laobamac commits `0ec45d4c6b` (Fast Lane updates),
`71f42de938` and `5a4e57a844` (WPA2/WPA3 transition-mode scan export and
AKM selection). Conversion requires an AP offering ordinary WPA2 PSK and
optional PMF; it does not enable SAE-only or mandatory-PMF networks. RSNXE is
removed only from the exported copy of an eligible transition-mode scan
result. Native BE201 firmware/DMA handling, CPU settings and USB mapping are
unchanged. Hardware association validation is still pending.
