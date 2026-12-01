# Source provenance

Baseline: laobamac/itlwm d695c971420cc8af0daa286dcd3297e8236c0a63.
BE201 transport and command layout work used Linux iwlwifi source at
09bc889a111715e4509b3819b628c9b9d9d09a0b as a reference, including
mld/sta.c, firmware command API definitions, and PCIe transport initialization.
Linux-derived definitions remain subject to GPL-2.0 as covered by LICENSE.

BE201 native transport lives under itlwm/hal_iwx/be201_native/ and is selected
by ItlBE201.hpp / ItlBE201Impl.hpp. The generated native engine was frozen from
the working stage50 implementation; private earlier laboratory input sources
and extraction tooling are intentionally excluded. The checked-in engine is
buildable without those historical sources.

Firmware106.inc contains the unchanged zlib-compressed Intel firmware image.
Its binary licensing is in iwlwifi-firmware-license. Existing upstream firmware
and third-party files retain their notices. Configuration scripts and startup
helper are distributed with the driver under GPL-2.0.

No OpenCore config.plist, SMBIOS identities, EFI backups, SSIDs, Wi-Fi keys,
private keys, or machine diagnostic captures are included. Test MAC addresses
are synthetic. Native startup reads the permanent MAC from firmware; the placeholder stays zero.

Stage78 window-admission work also references the retained Iwx reorder path and
Linux iwlwifi mvm/rxmq.c (GPL-2.0 OR BSD-3-Clause notices retained upstream).
