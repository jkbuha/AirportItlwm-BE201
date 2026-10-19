#!/bin/sh
# Normal initialization owns firmware startup. Retain the desktop path only
# for deferred configurations, including a rollback to the working baseline.
profile_attempt=0
while [ "$profile_attempt" -lt 24 ]; do
 profile=$(/usr/sbin/ioreg -r -l -w0 -c AirportItlwm | /usr/bin/grep '"BE201DeferFirmware"')
 case "$profile" in
  *'"BE201DeferFirmware" = No'*) echo 'Native firmware initialization selected; delayed helper skipped.'; exit 0 ;;
  *'"BE201DeferFirmware" = Yes'*) break ;;
 esac
 profile_attempt=$((profile_attempt+1))
 /bin/sleep 1
done
if [ "$profile_attempt" -ge 24 ]; then echo 'No BE201 startup profile found; no firmware request sent.'; exit 75; fi
helper='/Library/Application Support/BE201Airport/be201-airport-start'
if /usr/sbin/ioreg -r -l -w0 -c AirportItlwm | /usr/bin/grep -q '"BE201Ready" = Yes'; then
 exec "$helper"
fi
# Keep firmware startup out of early driver matching and wait for graphics services.
i=0
while ! /usr/bin/pgrep -x WindowServer >/dev/null; do
 i=$((i+1)); if [ "$i" -ge 24 ]; then echo 'WindowServer not ready; radio start deferred.'; exit 75; fi
 /bin/sleep 5
done
/bin/sleep 45
i=0
while [ "$i" -lt 12 ]; do
 "$helper" && exit 0
 i=$((i+1)); /bin/sleep 5
done
echo 'BE201 firmware start did not succeed; use the diagnostic capture.'
exit 75
