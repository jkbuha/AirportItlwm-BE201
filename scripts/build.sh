#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
python3 - <<'CHECK'
import plistlib
with open('AirportItlwm/AirportItlwm-Monterey-Info.plist','rb') as f:
    profile=plistlib.load(f)['IOKitPersonalities']['AirportItlwm-BE201']
    mac=profile['BE201BootstrapMAC']
if profile.get('BE201DeferFirmware',False):
    assert len(mac)==6 and any(mac) and not mac[0]&1, 'Deferred profile: configure your permanent BE201 MAC first'
CHECK
xcodebuild -project itlwm.xcodeproj -target AirportItlwm-Ventura -configuration Release -jobs 4
mkdir -p build/Release/Ventura/AirportItlwm.kext/Contents/Resources
cp LICENSE iwlwifi-firmware-license build/Release/Ventura/AirportItlwm.kext/Contents/Resources/
