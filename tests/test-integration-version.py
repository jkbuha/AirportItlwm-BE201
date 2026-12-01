"""Keep build identity consistent across Info.plist, runtime publication and helper."""
from pathlib import Path
import plistlib,re
r=Path(__file__).resolve().parents[1]
info=plistlib.loads((r/'AirportItlwm/AirportItlwm-Monterey-Info.plist').read_bytes())
expected=info['BE201IntegrationVersion']
s=(r/'itlwm/hal_iwx/ItlBE201Impl.hpp').read_text()
actual=re.findall(r'setProperty\("BE201IntegrationVersion","([^"]+)"\)',s)
assert actual==[expected],f'Runtime version {actual} differs from build identity {expected}'
helper=(r/'tools/phy-control.c').read_text()
assert 'CFSTR("'+expected+'")' in helper,'Current build is not recognized by the control helper'
print('PASS deployment/runtime/control-helper version identity:',expected)
