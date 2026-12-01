#!/usr/bin/env python3
"""Configure the permanent BE201 MAC required by deferred firmware startup."""
import argparse, base64, re
from pathlib import Path
parser=argparse.ArgumentParser()
parser.add_argument('--mac',required=True)
a=parser.parse_args()
if not re.fullmatch(r'(?:[0-9a-fA-F]{2}:){5}[0-9a-fA-F]{2}',a.mac):
    parser.error('Expected six colon-separated hexadecimal octets')
mac=bytes.fromhex(a.mac.replace(':',''))
if not any(mac) or mac[0]&1: parser.error('Expected a nonzero unicast MAC')
p=Path(__file__).resolve().parents[1]/'AirportItlwm/AirportItlwm-Monterey-Info.plist'
t=p.read_text()
t,n=re.subn(r'(<key>BE201BootstrapMAC</key>\s*<data>)\s*[^<]*(</data>)',lambda m:m[1]+base64.b64encode(mac).decode()+m[2],t)
if n!=1: raise SystemExit('Expected exactly one BE201BootstrapMAC property')
p.write_text(t)
print('Configured deferred-start device address; build before installing.')
