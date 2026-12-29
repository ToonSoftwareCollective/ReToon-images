# SPDX-License-Identifier: GPL-2.0-or-later
"""BusyBox fixtures; --shell emits the same isolated tests for a Toon."""
from pathlib import Path
import subprocess,sys
api=(Path(__file__).parent/'../api.sh').read_text(encoding='utf-8')
prefix=api[api.index('reply()'):api.index('# esc and val')]
helpers=api[api.index('atomic_save()'):api.index('if [ "$REQUEST_METHOD" = POST ]')]
route=api[api.index('"POST /settings/ntp")'):api.index('"POST /settings/hostname")')]
route=route.replace('/etc/init.d/S49ntpd restart', 'restart_stub')
s=r"""set -eu
T=$(mktemp -d /tmp/toon-noop-XXXXXX)
trap 'rm -rf "$T"' EXIT
export DIR=$T
"""+helpers+r"""
rw(){ echo rw >> "$DIR/mounts"; [ "${FAIL_RW:-0}" = 0 ]; }
ro(){ echo ro >> "$DIR/mounts"; }
printf 'same\n' > "$T/input"; cp "$T/input" "$T/destination"
# Equal contents must not even call rw, and must preserve the inode.
ino=$(ls -i "$T/destination" | awk '{print $1}')
put_file "$T/input" "$T/destination"
[ ! -e "$T/mounts" ]; [ "$ino" = "$(ls -i "$T/destination" | awk '{print $1}')" ]
printf 'changed\n' > "$T/input"; put_file "$T/input" "$T/destination"
cmp "$T/input" "$T/destination"; [ "$(wc -l < "$T/mounts")" -eq 2 ]
printf 'next\n' > "$T/input"
FAIL_RW=1; if put_file "$T/input" "$T/destination";then exit 1;fi; FAIL_RW=0
grep -qx changed "$T/destination"
cp(){ return 1; }
if put_file "$T/input" "$T/destination";then exit 1;fi
grep -qx changed "$T/destination"
unset -f cp
[ -z "$(find "$T" -name '*.new.*')" ]
put_file "$T/input" "$T/nested/newfile";cmp "$T/input" "$T/nested/newfile"
# Another program keeps the partition open: it cannot be closed, but it is saved.
ro(){ return 32; }
printf 'busy\n' > "$T/input"; put_file "$T/input" "$T/destination"; cmp "$T/input" "$T/destination"
ro(){ echo ro >> "$DIR/mounts"; }
"""
handler=prefix+helpers+r"""
restart_stub(){ printf restart >> "$DIR/restarts"; }
body(){ printf 'server=ntp.example.org\n'; }
rw(){ echo rw >> "$DIR/route-mounts"; }
ro(){ echo ro >> "$DIR/route-mounts"; }
case 'POST /settings/ntp' in
"""+route+'\nesac\n'
s+="cat > \"$T/route\" <<'ROUTE'\n"+handler+'ROUTE\n'
s+=r"""
sh "$T/route" > "$T/reply";grep -q '200 OK' "$T/reply"
# Restart remains explicit even when the file is unchanged.
sh "$T/route" > "$T/reply";grep -q '200 OK' "$T/reply"
for i in 1 2 3 4 5; do [ "$(cat "$T/restarts" 2>/dev/null)" = restartrestart ] && break;sleep 1;done
[ "$(cat "$T/restarts")" = restartrestart ];[ "$(wc -l < "$T/route-mounts")" -eq 2 ]
echo 'ok: equal settings preserve inode/no mount, changed/missing settings commit, mount/copy failures preserve old data, identical NTP save still restarts'
"""
if '--shell' in sys.argv:print(s)
else:subprocess.run(['busybox','sh'],input=s,text=True,check=True)
