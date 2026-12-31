#!/bin/sh
set -eu
HERE=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
export TOON_FW_ROOT=$T
mkdir -p "$T/mnt/data/toon-os/firmware/brcm" "$T/mnt/data/toon-os/config" \
	"$T/lib/firmware/retoon-wifi/infineon125" "$T/proc/device-tree" "$T/bin"
F=$T/mnt/data/toon-os/firmware
B=$T/lib/firmware/retoon-wifi/infineon125
C=$T/mnt/data/toon-os/config/wifi-firmware
printf 'quby,nxt-display\000' > "$T/proc/device-tree/compatible"
printf 'tmpfs %s tmpfs ro,relatime 0 0\n' "$T/mnt/data" > "$T/proc/mounts"
printf 'board calibration\n' > "$F/brcm/brcmfmac43430-sdio.txt"
printf 'original wifi\n' > "$F/brcm/brcmfmac43430-sdio.bin"
printf 'original clm\n' > "$F/brcm/brcmfmac43430-sdio.clm_blob"
printf 'original bluetooth\n' > "$F/brcm/BCM43430A1.hcd"
sha256sum "$F"/brcm/* > "$T/factory.sha"
printf 'candidate wifi\n' > "$B/brcmfmac43430-sdio.bin"
printf 'matching clm\n' > "$B/brcmfmac43430-sdio.clm_blob"
(cd "$B" && sha256sum brcmfmac43430-sdio.bin brcmfmac43430-sdio.clm_blob) > "$B/SHA256SUMS"
cat > "$T/bin/mount" <<'SH'
#!/bin/sh
echo "$*" >> "$TOON_FW_ROOT/mount.log"
test ! -e "$TOON_FW_ROOT/fail-mount"
SH
printf '#!/bin/sh\necho 0\n' > "$T/bin/id"
printf '#!/bin/sh\nexit 0\n' > "$T/bin/logger"
chmod +x "$T/bin/"*
export PATH="$T/bin:$PATH"
tool() { sh "$HERE/toon-wifi-firmware" "$@"; }
test "$(tool path)" = "$F"
tool select infineon125 >/dev/null
test "$(tool path)" = "$F/profiles/infineon125"
test "$(cat "$C")" = infineon125
test "$(cat "$F/profiles/infineon125/brcm/brcmfmac43430-sdio.txt")" = 'board calibration'
sha256sum -c "$T/factory.sha" >/dev/null
inode=$(ls -i "$C" | awk '{print $1}')
mounts=$(wc -l < "$T/mount.log")
tool select infineon125 >/dev/null
test "$(ls -i "$C" | awk '{print $1}')" = "$inode"
test "$(wc -l < "$T/mount.log")" = "$mounts"
printf 'corrupt\n' >> "$B/brcmfmac43430-sdio.bin"
test "$(tool path 2>/dev/null)" = "$F"
if tool select infineon125 >/dev/null 2>&1; then exit 1; fi
test "$(cat "$C")" = infineon125
tool select original >/dev/null
test "$(tool path)" = "$F"
mkdir -p "$T/run/toon/update.lock"
if tool select infineon125 >/dev/null 2>&1; then exit 1; fi
rmdir "$T/run/toon/update.lock"
# Invalid choices and failed writes must retain the previous selection.
if tool select invalid >/dev/null 2>&1; then exit 1; fi
(cd "$B" && sha256sum brcmfmac43430-sdio.bin brcmfmac43430-sdio.clm_blob) > "$B/SHA256SUMS"
touch "$T/fail-mount"
if tool select infineon125 >/dev/null 2>&1; then exit 1; fi
test "$(cat "$C")" = original
rm "$T/fail-mount"
tool select infineon125 >/dev/null
mv "$B" "$B.absent"
test "$(tool path 2>/dev/null)" = "$F"
tool select original >/dev/null
sha256sum -c "$T/factory.sha" >/dev/null
test ! -d "$T/run/toon/wifi-firmware.lock"
echo 'PASS: selection/restore, unchanged save, checksum/missing-bundle fallback, update guard, failed mount and unchanged factory files'
