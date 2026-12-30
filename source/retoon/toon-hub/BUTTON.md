# Toon 2 reset button

The physical button uses GPIO1_IO13, active low, as read by the vendor
reset-button handler. The device tree exposes it through `gpio-keys`;
`toon-buttond` listens to that device, independently of the screen and MQTT.

A short press does nothing. Hold the button for three seconds to request
a normal system reboot. This uses `/sbin/reboot`, including the usual
service shutdown and saved state. It does not erase settings or select
the original firmware. A firmware update blocks the request: release
the button and try again after the update has finished.

Release the button when shutdown starts. This is a userspace reboot
function; it cannot recover a completely hung kernel. During testing,
a longer physical hold also caused a reboot in dry-run mode, without a
software request. That path is still unexplained and is not covered by
the software update guard.

A button already held when the service starts must be released first.
Repeated key events do not retrigger a reboot. Lost input cancels the
hold; device removal makes the daemon look for the input device again.
The daemon sleeps while idle and does not save configuration or button
state to flash. Its messages follow the system's logging settings.

For diagnosis, stop the service, then run the handler in dry-run mode:

```sh
/etc/init.d/S47toon-buttond stop
toon-buttond --dry-run
```

It logs presses, releases and a three-second hold without requesting a
software reboot. It does not prevent the unexplained longer-hold reboot
described above. Stop it with Ctrl+C before starting the service again:

```sh
/etc/init.d/S47toon-buttond start
```

Dry-run mode lasts only for that process. After a system reboot, the
normal service starts again.

From this package directory, the timing and reboot-policy test can run
on a host or be cross-compiled for a Toon. It intercepts process creation
and logging, so the test cannot reboot the machine or send fake errors
to the system log:

```sh
cc -Wall -Wextra -Werror tests/button-hold.c -o /tmp/button-hold
/tmp/button-hold
```

Physical short-press and long-press checks still need the real hardware.
Toon 1 button wiring has not been established; the service is only started
on a Toon 2.
