#!/bin/bash
set -euo pipefail
[[ $(/usr/bin/id -u) == 0 ]] || { echo 'Run this installer with sudo.'; exit 1; }
stage=$(cd "$(dirname "$0")" && pwd)
helper="$stage/be201-airport-start"
[[ -x "$helper" ]] || { echo 'Build startup/be201-airport-start first using scripts/build.sh.'; exit 1; }
label=com.jkbuha.be201-airport-start
plist="/Library/LaunchDaemons/$label.plist"
dest='/Library/Application Support/BE201Airport'
/usr/bin/plutil -lint "$stage/$label.plist"
/bin/sh -n "$stage/start.sh"
backup="$stage/backup-$(/bin/date +%Y%m%d-%H%M%S)"
/bin/mkdir -m 700 "$backup"
if [[ -e "$plist" ]]; then
 /bin/cp -p "$plist" "$backup/"
 /bin/launchctl bootout "system/$label" 2>/dev/null || true
fi
if [[ -d "$dest" ]]; then /bin/cp -Rp "$dest" "$backup/"; fi
/usr/bin/install -d -o root -g wheel -m 755 "$dest"
/usr/bin/install -o root -g wheel -m 755 "$helper" "$dest/be201-airport-start"
/usr/bin/install -o root -g wheel -m 755 "$stage/start.sh" "$dest/start.sh"
/usr/bin/install -o root -g wheel -m 644 "$stage/$label.plist" "$plist"
/bin/launchctl bootstrap system "$plist"
echo "Automatic delayed radio startup installed. Backup: $backup"
