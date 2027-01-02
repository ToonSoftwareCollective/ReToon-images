# SPDX-License-Identifier: GPL-2.0-or-later
"""Exercise the actual save routes; --shell emits fixtures for BusyBox on a Toon."""
from pathlib import Path
import subprocess
import sys

api = (Path(__file__).parent / '../api.sh').read_text(encoding='utf-8')
helpers = api[api.index('reply()'):api.index('# esc and val')]
helpers += api[api.index('atomic_save()'):api.index('if [ "$REQUEST_METHOD" = POST ]')]
routes = api[api.index('"POST /settings/password")'):api.index('"POST /settings/update")')]
routes += api[api.index('"POST /settings/web")'):api.index('"POST /ha/token")')]
routes = routes.replace('/run/toon/web-users', '$DIR/web-users').replace('toon-bus', 'bus_stub')
routes = routes.replace('(sleep 1; /etc/init.d/S51toon-web restart)', ':')
handler = helpers + r'''
body() { printf '%s' "$INPUT"; }
val() { sed -n "s/^$2=//p" "$1" | tail -n 1; }
rw() { return 0; }
ro() { return 0; }
bus_stub() { printf '%s\n' "$*" >> "$DIR/bus"; }
[ "${FAIL_WRITE:-0}" = 0 ] || cp() { return 1; }
case "$ROUTE" in
''' + routes + '\nesac\n'
script = r'''set -eu
T=$(mktemp -d /tmp/web-login-test.XXXXXX)
trap 'rm -rf "$T"' EXIT
export DIR=$T
'''
script += "cat > \"$T/api\" <<'API'\n" + handler + 'API\n'
script += r'''
printf 'password=example-only\nhttp=redirect\n' > "$T/web.conf"
export ROUTE='POST /settings/web'
for setting in 1 0 1; do
 INPUT="$(printf 'http=redirect\nhide_login=%s\n' "$setting")" sh "$T/api" > "$T/result"
 grep -q '200 OK' "$T/result"
 grep -Fxq "hide_login=$setting" "$T/web.conf"
 grep -Fxq 'password=example-only' "$T/web.conf"
 ls -l "$T/web.conf" | grep -q '^-rw-------'
done
grep -Fxq 'send retoon/ui/set close' "$T/bus"
# An older browser changing HTTP must not silently show the password again.
INPUT='http=on' sh "$T/api" > "$T/result"
grep -Fxq 'hide_login=1' "$T/web.conf"
cp "$T/web.conf" "$T/before"
for invalid in 2 yes; do
 INPUT="$(printf 'http=redirect\nhide_login=%s\n' "$invalid")" sh "$T/api" > "$T/result"
 grep -q '400 Bad Request' "$T/result"
 cmp "$T/before" "$T/web.conf"
done
INPUT='http=redirect' FAIL_WRITE=1 sh "$T/api" > "$T/result"
grep -q '500 Internal Server Error' "$T/result"
cmp "$T/before" "$T/web.conf"
# Changing the web password must preserve both visibility and HTTP preferences.
ROUTE='POST /settings/password' INPUT='password=another-example' sh "$T/api" > "$T/result"
grep -q '200 OK' "$T/result"
grep -Fxq 'hide_login=1' "$T/web.conf"
grep -Fxq 'http=on' "$T/web.conf"
grep -Fxq 'password=another-example' "$T/web.conf"
echo 'ok: hide/show, old clients, changed password, invalid settings, failed write and private file permissions'
'''
if '--shell' in sys.argv:
    print(script)
else:
    subprocess.run(['busybox', 'sh'], input=script.encode(), check=True)
