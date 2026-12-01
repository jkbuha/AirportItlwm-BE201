from pathlib import Path
import os,subprocess,tempfile
r=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as folder:
 p=Path(folder)
 def script(name,text):
  f=p/name;f.write_text('#!/bin/sh\n'+text);f.chmod(0o755);return str(f)
 ioreg=script('ioreg','''case "$SCENARIO" in
 native) echo '"BE201DeferFirmware" = No';echo '"BE201Ready" = Yes';;
 deferred-ready) echo '"BE201DeferFirmware" = Yes';echo '"BE201Ready" = Yes';;
 deferred-wait) echo '"BE201DeferFirmware" = Yes';echo '"BE201Ready" = No';;
 esac
''')
 helper=script('helper','echo requested >> "$TEST_MARKER"\n')
 sleep=script('sleep','echo "$1" >> "$TEST_SLEEPS"\n')
 pgrep=script('pgrep','exit 0\n')
 text=(r/'startup/start.sh').read_text().replace('/usr/sbin/ioreg',ioreg).replace('/bin/sleep',sleep).replace('/usr/bin/pgrep',pgrep).replace('/Library/Application Support/BE201Airport/be201-airport-start',helper)
 test=p/'start.sh';test.write_text(text)
 for scenario in ['native','deferred-ready','deferred-wait','missing']:
  marker=p/'marker';sleeps=p/'sleeps';marker.unlink(missing_ok=True);sleeps.unlink(missing_ok=True)
  result=subprocess.run(['/bin/sh',str(test)],env={**os.environ,'SCENARIO':scenario,'TEST_MARKER':str(marker),'TEST_SLEEPS':str(sleeps)},capture_output=True,text=True,timeout=30)
  assert result.returncode==(75 if scenario=='missing' else 0),(scenario,result.stderr)
  assert marker.exists()==scenario.startswith('deferred'),scenario
  if scenario in ['native','deferred-ready']:assert not sleeps.exists(),scenario
  if scenario=='deferred-wait':assert sleeps.read_text().splitlines()==['45']
 print('PASS actual startup script: native skips helper and delay; deferred ready/wait retains fallback; missing profile sends no firmware request')
