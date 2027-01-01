# For FreeToon: what changes in ReToon

[FreeToon](https://github.com/ToonzDev/freetoon-lvgl) can run on ReToon in
place of ReToon's own screen. This page is for its developers: per ReToon
version, only what can matter to FreeToon. All changes are in the
[releases](https://github.com/ToonSoftwareCollective/ReToon-images/releases).

It is updated with every release, also when there is nothing to report. To
follow it, put
[this feed](https://github.com/ToonSoftwareCollective/ReToon-images/commits/main/docs/freetoon.md.atom)
in a feed reader. It is written from the source of both; a line says so when
it was also tried with FreeToon. Something wrong or missing? Open an
[issue](https://github.com/ToonSoftwareCollective/ReToon-images/issues).

**Labels:** **Action** = look at this, **Notice** = users may see a
difference, **Info** = good to know.

## What FreeToon uses

These we try to keep as they are. A change to one of them is always listed
below.

| Part | Used for |
|---|---|
| `/etc/retoon-version` | recognising ReToon |
| `/mnt/data/toon-os/bootscripts/` | starting FreeToon; updates of ReToon leave it alone, a file that is not executable is skipped |
| `/etc/init.d/S50toon-ui stop` and `start` | taking the screen and giving it back |
| `/etc/init.d/S61toon-zwaved stop` and `start` | taking the Z-Wave chip and giving it back |
| `retoon/boiler`, `retoon/climate`, `retoon/voc` and `retoon/boiler/set` on the local broker | thermostat and sensors |
| `/mnt/data/toon-os/config/thermostat.json` | presets, week program, temperature correction |
| `toon-update check` and `install`, `/run/toon/update` | updating ReToon |
| `/run/toon/update.lock` | there while an update is written: leave `/mnt/data` as it is then |
| `/mnt/data/toon-os/config/update.conf` | `auto=off`: ReToon does not look for updates by itself |
| `toon-sound`, `toon-wifi` | sound and WiFi |

## 1.128

- **Action: `retoon/voc` has a new `state`, `no_reading`:** the gas sensor has
  not reacted to anything for three days. `index` and the quality word are
  left out of the message then, so do not count on them being there; `raw` is
  still sent. Showing "No reading" is enough. The normal message comes back
  when the sensor reacts again.

## 1.127

- **Info: new settings in `thermostat.json`:** `onoff_min` (minutes, standard
  2: the shortest time the on/off contact stays on), `only_switch` (true:
  something else decides how long it heats) and `wizard` (the answers given in
  the web interface). Keep them when you write this file. `retoon/boiler` shows
  `onoff_min` and `only_switch`.
- **Notice: heat can go on after the target is lowered**, with `onoff_min`
  above 2: until that time is over.

## 1.126

- **Info: starting early.** `preheat` in `retoon/boiler` can now be on up to
  6 hours before a step (it was 3), and also while `hold` is a choice by hand
  until the next step. `eff_target` is then the temperature of that step.

## 1.125

- **Notice: the local broker could be down after a restart** when it is open to
  the network (since 1.121), and with it the thermostat and FreeToon's link to
  it. That is solved.
- **Info: the thermostat learns the heating rate better** with OpenTherm, when
  the water warms up slowly. `heat_rate` in `retoon/boiler` can get lower in
  the first week.
- **Info: `/mnt/data`:** the thermostat and the web interface no longer make it
  writable, and read-only again, when nothing changed. When FreeToon keeps it
  writable that is fine: ReToon tries to make it read-only again every 10
  minutes and says nothing about it.

## 1.124

Nothing that matters to FreeToon: changes to ReToon's own screen and its page
editor.

## 1.123

- **Action: `retoon/boiler` can say `heat=1` while the Toon's own room needs no
  heat.** Home Assistant or MQTT can now ask for heat for another room
  (`heat_request` on `retoon/boiler/set`). New in `retoon/boiler`:
  `heat_own` (the boiler heats for the Toon's own room), `heat_request_now`
  (another room asks for heat now), `heat_request` (switched on),
  `heat_request_flow` and `heat_request_from` (`ha` or `mqtt`). ReToon shows
  "Heating" only for `heat_own=1`, and "External heat request" for
  `heat_request_now=1`. The target does not change.
- **Info: `retoon/link`** on the local broker is new: `ha=1` while Home
  Assistant can be reached over MQTT, repeated every 30 seconds.

## 1.122

- **Action: an update can be started from Home Assistant.** There is an update
  entity with an Install button as soon as a newer version was found. With
  `auto=off` that is after a `toon-update check`. After the installation the
  Toon restarts in 30 seconds. The countdown goes to
  `retoon/notify/set` as a popup with the tag `auto-update`, and only ReToon's
  own screen shows it: with FreeToon the Toon restarts without a warning.
- **Action: without `update.conf`, ReToon now looks for an update once a day.**
  It installs nothing by itself. Before, no file meant never. To switch it
  off, write `auto=off` also when the file is not there yet.
- **Info: backup.** The new backup under System has ReToon's settings and
  apps. FreeToon's files and the scripts in `bootscripts/` are not in it.
- **Info: `retoon/update`** on the local broker is new: `installed`, `latest`
  (both with a `v` in front) and `busy`.
- **Info:** `shutdown`, `logread`, `nc` and `flock` are there now.

## 1.121

- **Notice: ReToon's screen starts before the network,** on a Toon 1 after
  about 18 seconds instead of 41. The scripts in `bootscripts/` wait for a
  network address, for at most 30 seconds. So ReToon's own screen can be seen
  for a while before FreeToon takes over.
- **Notice: Toon 2, room temperature:** the correction of 1.120 is a little
  smaller.

## 1.120

- **Action: the screen can come back after a crash.** When a program that took
  the screen is gone without giving it back, ReToon starts its own screen
  again. For that the program writes its process number and its name (as in
  `/proc/<number>/comm`) to `/run/toon/screen-owner` before
  `S50toon-ui stop`, and removes the file before `S50toon-ui start`. Without
  the file nothing changes.
- **Notice: Toon 2, room temperature with a bright screen.** Up to about 2
  degrees is taken off for the warmth of a bright screen. It follows the
  backlight itself, so it works with FreeToon too. Users with a correction of
  their own for this should check it again.
- **Info: USB keyboards, mice and game pads** give extra `/dev/input/event*`
  devices. The touchscreen of a Toon 1 stayed `event0` with a keyboard
  connected; finding it by its name is safest.
- **Info: Toon 1:** the USB port works again after a restart, and playing
  sound takes less of the processor.

## 1.116

- **Info: ReToon's programs are started again when they stop by themselves.**
  One that is stopped with its script in `/etc/init.d` is left alone, so
  always use that, not `kill`.
- **Info: `S50toon-ui stop` waits** until the screen program is really gone, for
  at most about 10 seconds.
- **Info: `/mnt/data`:** the thermostat no longer makes it read-only while an
  update is being written.

Versions 1.109 to 1.115 and 1.117 to 1.119 have nothing that matters to
FreeToon.
