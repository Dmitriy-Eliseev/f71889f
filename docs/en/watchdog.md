# Watchdog

[English](watchdog.md) | [Русский](../ru/watchdog.md) | [Back to README](../../README.md)

The F71889F has a watchdog timer (logical device 7). The driver registers it
with `watchdog(4)`, so `watchdogd(8)` can use it.

## Enable

`/boot/loader.conf`:

```
hw.f71889f.wdt_enable="1"
```

`/etc/rc.conf`:

```
watchdogd_enable="YES"
watchdogd_flags="-t 32"
```

| `wdt_enable` | Meaning |
|--------------|---------|
| 0 (default) | Not registered. |
| 1 | Registered on boards where it was tested (MSI G41M-P33 Combo). |
| 2 | Registered on any board. **At your own risk**: pin 40 may be wired to something else on your board. Test first, see [tools](../../tools/README.md) `wdttest`. |

Check: `sysctl dev.f71889f.0.wdt_active` (1 while the timer runs).

## How it resets the machine

On expiry the chip gives a **125 ms low pulse on WDTRST# (ball 40)**, which is
a clean reset on the reference board (same method as the Linux `f71808e_wdt`
driver). Level mode is deliberately never used: it can hold the board in
reset until the power cord is pulled.

Timeouts: `watchdog(4)` passes powers of two of nanoseconds. Up to 255 s the
chip counts seconds; above that the driver rounds up to minutes (up to 255
minutes). Longer requests are refused.

## When the timer is stopped

The chip's timer survives a reset (it is powered from standby), so the
driver stops it on:

* `shutdown`, `reboot`, `halt`, including `reboot -n` and after a panic,
* suspend,
* module unload,
* `watchdogd` disarming it.

The stop is read back and an error is printed if it did not take effect. If
the timer expired before the system finished booting, you get one extra
reset: use `-t 32` or more, not a few seconds.

After a reset caused by the watchdog, `dmesg` says `the previous reset was
caused by the watchdog` and the driver clears the status flag.

## If the machine hangs and does not power on

Unplug the power cord for a minute. Then run `tools/wdttest.sh clear` or
reload the driver to bring the chip back to a clean state.
