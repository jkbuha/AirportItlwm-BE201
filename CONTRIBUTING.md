# Reporting and contributing

Include the macOS version/build, CPU model, controller PCI/subsystem IDs, kext
versions, startup mode and a minimal reproduction. State whether the issue occurs
with this driver alone or alongside another driver for the same controller.

Redact SSIDs, BSSIDs, permanent MACs, IP addresses, passwords, serial numbers and
OpenCore identities before sharing logs. Never attach complete EFI archives or
Keychain data. For code changes, preserve source/firmware licenses and run the
host suite and release build. Hardware results should identify their exact build
and limitations. Do not relax OS compatibility guards without validating the
corresponding binaries and rollback behavior.
