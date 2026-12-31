# Optional Toon 2 wifi firmware

This package makes Infineon BCM43430/1 firmware 7.45.98.125 available
without replacing the Toon's original radio files. The original profile
is the default. The download is pinned to commit
`4334275b5801bcf5256c3101395e7bc983ce640d` of `Infineon/ifx-linux-firmware`
(release-v5.10.9-2022_0909), with its matching CLM data and Cypress licence.

Select it over SSH after installing an image with this package:

```sh
toon-wifi-firmware select infineon125
toon-wifi-firmware status
reboot
```

The choice is saved on the data partition and takes effect at boot. To
go back:

```sh
toon-wifi-firmware select original
reboot
```

The selected profile links to the device's existing NVRAM and Bluetooth
files. Only the wifi binary and CLM data come from the image. Never copy
another board's NVRAM: calibration, oscillator settings and device data
must stay with the Toon. The existing sleep-clock correction still acts
on the original NVRAM, which the profile references.

If the package is missing or its checksums/links do not match, boot uses
the original profile. This is a file-integrity fallback, not an automatic
connection test. If the selected firmware loads but cannot join a network,
the existing ReToon boot recovery still applies. Select the original
profile from a working SSH/recovery session before trying another boot.

This variant has different offload capabilities. In testing, PSK/SAE
offload was no longer advertised, although the existing secured connection
worked. WPA3, roaming and Bluetooth under load need separate testing.
A higher version number alone does not establish a performance or security
improvement. The package is for Toon 2; Toon 1 is unchanged.

The firmware binaries are fetched at build time, rather than committed to
this repository. `LICENCE` and `SHA256SUMS` are installed alongside them
and carried into the Toon 2 initrd. Buildroot also records the licence
for `make legal-info`.

Run the sandbox tests from this package directory:

```sh
sh tests/profile.test.sh
```

They use temporary fake board data and mount commands, so they do not
change the running Toon's profile or radio files. A real boot is still
needed to verify firmware loading and network access.
