#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-or-later
# Shell fixtures only: does not modify passwd/shadow or restart a real service.
set -eu
HERE=$(CDPATH= cd -- "$(dirname "$0")" && pwd)
POLICY=${1:-$HERE/../../toon-hub/dropbear.default}
API=${2:-$HERE/../api.sh}
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
mkdir -p "$W/config" "$W/keys"
printf 'fixture only\n' > "$W/keys/dropbear_ed25519_host_key"
sed "s|/mnt/data/toon-os/config|$W/config|g; s|/etc/dropbear|$W/keys|g" "$POLICY" > "$W/policy"
check() {
 . "$W/policy"
 case " $DROPBEAR_ARGS " in *" -r "*) ;; *) exit 1 ;; esac
 case " $DROPBEAR_ARGS " in *" -s "*) actual=1 ;; *) actual=0 ;; esac
 [ "$actual" = "$1" ]
}
check 1
: > "$W/config/root.hash";check 1
printf 'invalid\n' > "$W/config/root.hash";check 1
printf '$6$salt$fixture\n' > "$W/config/root.hash";check 0
printf '$5$salt$fixture\n' > "$W/config/root.hash";check 0
printf '$6$bad hash\n' > "$W/config/root.hash";check 1
rm "$W/config/root.hash"
printf '#!/bin/sh\ntouch "%s/applied"\n' "$W" > "$W/apply"
printf '#!/bin/sh\ntouch "%s/restarted"\n' "$W" > "$W/restart"
chmod 700 "$W/apply" "$W/restart"
# Run only the existing root-password route with isolated files/services.
sed -n '/^"POST \/settings\/rootpw")/,/^"POST \/settings\/factory")/p' "$API" | sed '$d' |
 sed "s|/etc/init.d/S39toon-rootpw|$W/apply|g;s|/etc/init.d/S50dropbear|$W/restart|g" > "$W/route"
(
 DIR=$W/config
 body(){ printf 'password=fixture-only\n'; }
 mkpasswd(){ printf '$6$salt$fixture\n'; }
 rw(){ return 0; };ro(){ return 0; };ok(){ printf 'ok\n'; };fail(){ exit 1; }
 { printf 'case "POST /settings/rootpw" in\n';cat "$W/route";printf '\nesac\n'; } > "$W/case"
 . "$W/case"
)
for i in 1 2 3 4 5 6 7 8 9 10; do [ -f "$W/restarted" ] && break;sleep 0.1;done
[ -f "$W/applied" ] && [ -f "$W/restarted" ]
check 0
printf 'ok: key-only default, saved/invalid hashes, host keys kept, isolated web password route\n'
