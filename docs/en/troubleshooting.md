# Troubleshooting

[English](troubleshooting.md) | [Русский](../ru/troubleshooting.md) | [Back to README](../../README.md)

## The machine powers itself off right after boot

The sample devd rules power the machine off on `TEMP_CRIT` and when a
required fan stops. This is the protection, but it also fires when:

* a `tempN_crit` is set below room temperature;
* a fan without a tach signal is plugged into the CPU FAN header (the driver
  sees 0 RPM while the fan spins).

Recovery:

1. In the boot menu choose **Boot Single user** (devd does not run there).
2. `mount -u /` and `mount -a -t ufs`.
3. Remove the cause: `mv /usr/local/etc/devd/f71889f.conf /root/`, or edit
   `/boot/loader.conf` (`hw.f71889f.fan0_required="0"`,
   `hw.f71889f.tempN_crit="0"`, or remove `f71889f_load="YES"`).
4. `exit`.

Prevention: always try thresholds with `sysctl` first. They act at once and
reset at reboot.

(At the loader prompt, `set hw.f71889f.tempN_crit=0` before `boot` also
overrides `loader.conf` for one boot.)

## The module does not attach

* `chip not found or hardware monitor reset (expected base 0x...)`: no
  F71889F at ports `0x4e` / `0x2e`, or the firmware left the hardware monitor
  logical device disabled or at another address. Check with
  `sh tools/sioregs.sh`; it prints chip and vendor IDs. Note that another
  Fintek chip (F71889ED, F71889A, ...) has a different ID and is not
  supported.
* `I/O range 0xa00-0xa07 is reserved by another driver (ACPI?)`: this is
  informational; the driver then uses raw port access.

## Values look wrong

* Voltages differ from the BIOS by a constant factor: your board has other
  dividers. Calibrate with `inN_mult` ([boards](boards.md)).
* A fan reads 0 RPM while it spins: it has no tach wire, or it runs below
  about 366 RPM.
* A temperature reading fails with `Input/output error`: the sensor is
  open or broken (value outside -40..125 °C).

## `sysctl` refuses a limit

* A bare `0` is rejected for `tempN_warn` / `tempN_crit`: type `0C`;
  `IK` values need a unit.
* `Invalid argument` also means warn >= crit or min >= max.

## No alarm arrives

1. Is the limit set? A disabled limit prints `-273.1C` (temperatures) or `0`.
2. Does the event arrive? `devd -d` in the foreground (stop the service).
3. Another rule with a higher priority matched the same event and
   overrides yours (devd runs only the highest-priority match).
4. After suspend / resume nothing is judged for 15 s. If `MONITOR_FAIL`
   arrived, reload the module.

## Network does not come back after S1 resume

Seen on the reference board (`re0: watchdog timeout`). It is a problem of
`re(4)` on that hardware, not of this driver. `service netif restart` or
`kldunload if_re; kldload if_re` may help.

## Garbled register dump from the tools

`tools/sioregs.sh` and `tools/wdttest.sh` enter the Super I/O configuration
mode, while a running `watchdogd` makes the driver touch the chip once a
second. A rare collision can corrupt one dump; repeat the run, preferably
with `watchdogd` stopped.

## Reporting a bug

Run `sh tools/collect.sh` and attach the report (it contains the host name,
`kenv smbios.*` (which may include serial numbers and the system UUID),
`dmesg`, sysctls and a register dump). **Read the report and remove serial
numbers, UUIDs and MAC addresses before posting it.** See [CONTRIBUTING](../../CONTRIBUTING.md).
