# What was verified and how

[English](verification.md) | [Русский](../ru/verification.md) | [Back to README](../../README.md)

Reference system: MSI G41M-P33 Combo (MS-7592), Core 2 Quad Q9550, FreeBSD
15.1 amd64, UFS root. Everything below was done on that machine unless
stated otherwise.

## Verified on hardware

* Sensor reading and the board profile.
* Watchdog: 125 ms pulse, reset, stop on `shutdown` / `reboot` /
  `reboot -n` / `kldunload`, report of a watchdog reset, re-arm by `watchdogd`
  after module reload.
* Temperature limits and devd: warning, back to normal, critical shutdown
  (with the debounce of two polls), limits from `loader.conf`.
* Fan alarms: required CPU fan, optional SYS FANs.
* Voltage alarms.
* 6 hours of continuous logging without glitches (`hwlog.sh`).
* Permanent installation (`loader.conf`, `rc.conf`, devd).
* Suspend / resume in the S1 state: timer stopped, driver works after
  resume, `watchdogd` re-arms the timer.

## Verified only in the simulator

The simulator is a software model of the chip (`tests/`). It covers the
paths that are dangerous or impossible to trigger on real hardware:

* the quiet period after resume and `MONITOR_FAIL`;
* re-check of the watchdog logical device after resume;
* reporting of a watchdog stop that did not take effect;
* minutes mode (timeouts above 255 s).

## Not verified

* Suspend states other than S1 (the board has no S3). After S1 the network
  card (re0) of the reference machine did not recover; this comes from
  `re(4)`, not from the driver.
* A real CPU fan stop (the shutdown rule was tested through a temporary rule
  with the same condition, and through the critical-temperature path).
* Behaviour on FreeBSD 16, where non-PNP ISA devices are to leave `GENERIC`.
* Absolute accuracy against a multimeter and a calibrated thermometer; a
  multi-day soak test.

## Comparison with the BIOS, AIDA64 and CPUID HWMonitor (2026-12-08)

Windows PE booted from a USB stick, AIDA64 6.88, HWMonitor 1.55 and the
BIOS hardware monitor page, idle and under a 5-minute load.

* **Voltages**: in0 (+3.3V), in1 (Vcore), in2 (+12V), in3 (+5V), in7
  (3VSB), in8 (VBAT) agree with the BIOS and AIDA64 to within one ADC step
  (16 mV on in0, 42 mV on in3, 88 mV on in2). Example: BIOS 3.344 / 5.171 /
  12.232 V, AIDA64 3.344 / 5.171 / 12.320 V, driver within one step of these.
  The raw registers 0x20..0x28 from the HWMonitor report give the driver's
  numbers.
* **in4..in6** are not shown by the BIOS or AIDA64. The generic HWMonitor
  table labels them "+5V" and "+12V" but gets 3.83 V and 6.51 V, i.e. the
  labels do not fit this board. Their role is unknown.
* **Fans** agree within 1 % (fan0 about 1560 RPM, fan1 about 2980, fan2
  empty). The formula `1500000 / count` is confirmed.
* **Temperatures**: TMPIN0 is "CPU" in AIDA64 (driver temp0), TMPIN2 is
  "Motherboard" (temp2) and matches "System Temperature" in the BIOS. TMPIN1
  (temp1) is not shown by AIDA64. The BIOS "CPU Temperature" is most likely
  temp0: a minute after the load the BIOS showed 36 °C, T1 was 35 °C and T2
  46 °C (T2 cools slowly). This is derived from the cooling curve; the exact
  moment of the BIOS reading is approximate.

This is a comparison with other software that reads the same chip, not with
a reference instrument. Absolute ADC accuracy can only be proven with a
multimeter at the PSU connector.

## How the driver is tested without hardware

`tests/` builds the driver source against stubs of the kernel API and a model
of the Super I/O. 20 test groups check the voltage and temperature
conversion, debouncing and hysteresis, events, watchdog arming and stopping,
suspend / resume, and error paths.

```sh
make -C tests test        # expect: ALL OK (0 failures)
make -C tests sanitize    # the same under AddressSanitizer + UBSan
```

The driver was also checked with `clang --analyze`, `gcc -fanalyzer`, and a
strict set of warnings (`-Wall -Wextra -Wshadow -Wstrict-prototypes ...`),
and reviewed by an independent reviewer; all valid findings were fixed and
re-tested on the hardware. The simulator cannot replace a build on FreeBSD:
**build with the FreeBSD kernel flags (`-Werror`) before every release.**
