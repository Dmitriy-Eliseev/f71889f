# Installation

[English](installation.md) | [Русский](../ru/installation.md) | [Back to README](../../README.md)

## Requirements

* FreeBSD 15.x on amd64 (developed and tested on 15.1). The driver uses the
  five-argument `DRIVER_MODULE()` form of FreeBSD 14 and later.
* Kernel sources for the **running** kernel in `/usr/src` (`/usr/src/sys` is
  enough) and the base compiler.
* A motherboard with the Fintek F71889F Super I/O (chip ID `0x0723`).
  `sioregs` in [tools](../../tools/README.md) shows whether your board has it.
* root access. `kern.securelevel` must be `-1` for the tools that use
  `/dev/io`; the driver itself does not need it.

## Build and try

```sh
cd f71889f
make
kldload ./f71889f.ko
dmesg | tail
sysctl dev.f71889f.0
```

A successful attach looks like this (reference board):

```
f71889f0: <Fintek F71889F hardware monitor> at port 0xa00-0xa07 on isa0
f71889f0: board profile: MSI G41M-P33 Combo (MS-7592)
f71889f0: watchdog registered (125 ms pulse on WDTRST#)
```

(The exact profile name is the `name` of the profile in `f71889f.c`.) On a
board without a profile the driver says `unknown board, voltage inputs are
raw`. Unload with `kldunload f71889f`.

The kernel build prints no warnings with `-Werror` on the reference system.
If your compiler is stricter, please open an issue.

## Install permanently

```sh
make install                      # installs f71889f.ko into /boot/modules
```

Add to `/boot/loader.conf` (see `examples/loader.conf`):

```
f71889f_load="YES"
```

Limits and watchdog options are described in [usage](usage.md) and
[watchdog](watchdog.md). Then reboot, or run `kldload f71889f`.

### Manual page

```sh
install -m 444 f71889f.4 /usr/local/share/man/man4/
man f71889f
```

(`man ./f71889f.4` reads it straight from the source tree.)

### devd rules (optional, read the warning)

```sh
cp devd/f71889f.conf /usr/local/etc/devd/f71889f.conf
service devd restart
```

The sample rules log every alarm. Two of them also **power the machine
off**: `TEMP_CRIT` and `FAN_LOW` of a *required* fan (the CPU fan on the MSI
G41M-P33). To avoid surprises:

1. Set thresholds with `sysctl` first. They act at once and are forgotten at
   reboot, so a wrong value cannot hurt you at the next boot.
2. Test with the shutdown lines removed (see the header of the conf file).
3. Only then write the values to `loader.conf`.
4. Know the recovery procedure:
   [troubleshooting](troubleshooting.md#the-machine-powers-itself-off-right-after-boot).

## Uninstall

```sh
kldunload f71889f
rm /boot/modules/f71889f.ko /usr/local/etc/devd/f71889f.conf
# remove the f71889f_load and hw.f71889f.* lines from /boot/loader.conf
service devd restart
```

The watchdog timer is stopped when the module is unloaded.
