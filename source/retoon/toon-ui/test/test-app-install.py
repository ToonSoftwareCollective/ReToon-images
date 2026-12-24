# SPDX-License-Identifier: GPL-2.0-or-later
# --shell emits isolated fixtures for BusyBox on a Toon.
from pathlib import Path
import subprocess,sys
source=(Path(__file__).parent/'../bin/toon-apps').read_text()
source=source.replace('APPS=/mnt/data/toon-os/apps','APPS=$T/apps').replace('CONF=/mnt/data/toon-os/config/apps','CONF=$T/config')
source=source.replace('API=$(cat /usr/share/toon/apps-api 2>/dev/null || echo 1)','API=19')
source=source.replace('TMP=/tmp/toon-apps.$$','TMP=$T/download.$$').replace('/run/toon/apps.lock','$T/apps.lock')
source=source.replace('FETCH="curl -fsSL --connect-timeout 20 --max-time 120 --max-filesize 2000000"',r'''
fixture_fetch(){ case "$3" in */index.txt) command cp "$T/index.txt" "$2";; *) command cp "$T/app.tar.gz" "$2";; esac; }
FETCH=fixture_fetch
mv(){
 if [ "${FAIL_MOVE:-}" = first ] && [ "$1" = "$APPS/demo" ]; then return 1;fi
 if [ "${FAIL_MOVE:-}" = second ] && [ "$1" = "$APPS/.demo.new" ]; then return 1;fi
 command mv "$@"
}
''')
a=source.index('rw() {');b=source.index('check_id() {')
lock=source[source.index('lock_apps() {'):b]
source=source[:a]+'rw(){ return 0; }\nro(){ return 0; }\n'+lock+source[b:]
script=r'''set -eu
T=$(mktemp -d /tmp/app-install-test.XXXXXX);export T
trap 'rm -rf "$T"' EXIT
mkdir -p "$T/payload" "$T/apps/demo" "$T/config"
printf '{"id":"demo","version":"2.0.0"}\n' > "$T/payload/manifest.json"
printf new > "$T/payload/main.js"
tar -czf "$T/app.tar.gz" -C "$T/payload" manifest.json main.js
sum=$(sha256sum "$T/app.tar.gz" | cut -d ' ' -f1)
printf 'demo 2.0.0 1 %s demo.tar.gz\n' "$sum" > "$T/index.txt"
'''
script+="cat > \"$T/install\" <<'SCRIPT'\n"+source+'\nSCRIPT\n'
script+=r'''
for failure in first second;do
 printf old > "$T/apps/demo/main.js"
 if FAIL_MOVE=$failure sh "$T/install" install demo > "$T/result" 2>&1;then echo 'expected failed install';exit 1;fi
 [ "$(cat "$T/apps/demo/main.js")" = old ]
done
sh "$T/install" install demo > "$T/result"
[ "$(cat "$T/apps/demo/main.js")" = new ]
[ ! -d "$T/apps/.demo.old" ]
mv "$T/apps/demo" "$T/apps/.demo.old"
FAIL_MOVE=second sh "$T/install" install demo > "$T/result" 2>&1 && exit 1
[ "$(cat "$T/apps/demo/main.js")" = new ]
exec 8>"$T/apps.lock";flock -n 8
if sh "$T/install" install demo > "$T/result" 2>&1;then exit 1;fi
[ "$(cat "$T/apps/demo/main.js")" = new ]
flock -u 8
printf 'ok: both rename failures, rollback, recovery, success and concurrent lock\n'
'''
if '--shell' in sys.argv:print(script)
else:subprocess.run(['busybox','sh'],input=script.encode(),check=True)
