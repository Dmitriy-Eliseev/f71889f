# f71889f — FreeBSD driver for the Fintek F71889F Super I/O

[English](README.md) | [Русский](README.ru.md)

`f71889f` is a FreeBSD kernel module for the **Fintek F71889F** Super I/O
chip found on many desktop and server motherboards. It provides:

* **Hardware monitor**: 9 voltage inputs, 3 temperature sensors and
  3 fan tachometers, exported through `sysctl(8)`.
* **Alarms** for temperature (warn / critical), fan speed and voltages,
  delivered to `devd(8)` as events, so you decide what happens
  (log, mail, power off).
* **Watchdog**: the chip's watchdog timer registered with `watchdog(4)`, usable
  with `watchdogd(8)`; a timeout gives a clean 125 ms reset pulse.
* **Board profiles**: per-board voltage dividers and sensor names selected
  from SMBIOS. The reference board is the **MSI G41M-P33 Combo (MS-7592)**.

Developed and tested on FreeBSD 15.1 / amd64. Licensed under the
[BSD 2-Clause license](LICENSE).

> **Read this first.** The sample devd rules in `devd/f71889f.conf` power the
> machine off on a critical temperature and when the CPU fan stops. A wrong
> threshold or a CPU fan without a tach wire can make the machine power off
> after every boot. See
> [Troubleshooting](docs/en/troubleshooting.md#the-machine-powers-itself-off-right-after-boot)
> for the recovery procedure *before* you install them.

## Quick start

```sh
# build (kernel sources for the running release must be in /usr/src)
make
# try it
kldload ./f71889f.ko
sysctl dev.f71889f.0
```

Example output on the reference board:

```
dev.f71889f.0.temp0: 33.0C        # CPU (D1+ diode)
dev.f71889f.0.in0: 3360           # +3.3V rail, mV
dev.f71889f.0.fan0: 1566          # CPU FAN, RPM
```

Install permanently, set limits and enable the watchdog: see
[docs/en/installation.md](docs/en/installation.md).

## Documentation

| Topic | English | Русский |
|-------|---------|---------|
| Installation | [installation](docs/en/installation.md) | [установка](docs/ru/installation.md) |
| Usage: sysctl, tunables, alarms, devd events | [usage](docs/en/usage.md) | [использование](docs/ru/usage.md) |
| Watchdog | [watchdog](docs/en/watchdog.md) | [watchdog](docs/ru/watchdog.md) |
| Monitoring (node_exporter, Prometheus, Grafana) | [monitoring](docs/en/monitoring.md) | [мониторинг](docs/ru/monitoring.md) |
| Supported boards, adding a profile | [boards](docs/en/boards.md) | [платы](docs/ru/boards.md) |
| What was verified and how | [verification](docs/en/verification.md) | [проверка](docs/ru/verification.md) |
| Troubleshooting and recovery | [troubleshooting](docs/en/troubleshooting.md) | [неполадки](docs/ru/troubleshooting.md) |
| Manual page | `man ./f71889f.4` | |
| Diagnostic tools | [tools/README.md](tools/README.md) | [tools/README.ru.md](tools/README.ru.md) |

## Repository layout

```
f71889f.c            the driver
f71889f.4            manual page (mdoc)
Makefile             kernel module build (bsd.kmod.mk)
devd/f71889f.conf    sample devd rules (log + power off on critical events)
examples/            loader.conf / rc.conf snippets, node_exporter script, Prometheus and Grafana configs
tools/               diagnostic scripts and register tools
tests/               host-side tests of the driver logic (simulator)
docs/en, docs/ru     documentation
```

## Supported hardware

| Board | Status |
|-------|--------|
| MSI G41M-P33 Combo (MS-7592) | Fully verified, profile built in |
| Any other board with an F71889F | Sensors work with raw values; voltages need calibration (`inN_mult`); watchdog needs `wdt_enable=2` and a test. See [boards](docs/en/boards.md) |

The F71889F is detected by chip ID `0x0723` and vendor ID `0x1934`; other
Fintek chips (F71889ED, F71889A, ...) are **not** supported.

## Limitations

* The driver is not in the FreeBSD tree and finds the chip by probing the
  Super I/O configuration ports `0x4e` / `0x2e`. FreeBSD announces that non-PNP
  ISA devices will go away from `GENERIC` in FreeBSD 16; the module has not been
  checked there.
* Only the S1 sleep state was tested (the reference board has no S3).
* Absolute voltage accuracy was compared with the BIOS, AIDA64 and CPUID
  HWMonitor, not with a multimeter. Details:
  [verification](docs/en/verification.md).

## Contributing

Bug reports and new board profiles are welcome, see
[CONTRIBUTING.md](CONTRIBUTING.md).

## License

Copyright (C) 2026 Dmitriy Eliseev. Distributed under the BSD 2-Clause
license, see [LICENSE](LICENSE).
