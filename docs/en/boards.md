# Supported boards and board profiles

[English](boards.md) | [Русский](../ru/boards.md) | [Back to README](../../README.md)

The F71889F does not know what its pins are connected to. The voltage
dividers, the meaning of each input, which fan header is which and whether
pin 40 can reset the board are decisions of the board manufacturer. The
driver therefore uses a **board profile** chosen from SMBIOS
(`kenv smbios.planar.maker` and `smbios.planar.product`).

## Built-in profiles

| Profile | Matched by | Status |
|---------|------------|--------|
| MSI G41M-P33 Combo (MS-7592) | maker `MSI` (exact), product starts with `G41M-P33 Combo` | verified, watchdog verified |
| generic | everything else | raw values, no default limits, watchdog needs `wdt_enable=2` |

### MSI G41M-P33 Combo

| Input | Multiplier | Meaning |
|-------|-----------|---------|
| in0 | x2.000 | +3.3V |
| in1 | x1.000 | Vcore |
| in2 | x11.000 | +12V |
| in3 | x5.255 | +5V |
| in7 | x2.000 | 3VSB |
| in8 | x2.000 | VBAT |
| in4..in6 | x1.000 | unknown role |

Fans: fan0 = CPU FAN (required), fan1 = SYS FAN 2, fan2 = SYS FAN 1. All
three-pin, no PWM control. Temperatures: temp0 = T1 (CPU diode), temp1 = T2
(slow), temp2 = System. Default voltage limits ±10 % on in0, in2, in3.

## Using an unsupported board

Everything works, but voltages are raw (8 mV per step, factor 1000), and no
alarms are armed unless you set them.

1. Load the module and run `sh tools/collect.sh`; it saves SMBIOS data, the
   register dump and sensor values in one report.
2. Compare the raw registers with a reference you trust: the BIOS hardware
   monitor page, or a multimeter on the PSU connector (the most reliable
   reference). Compute each multiplier:
   `multiplier = true_mV / raw_mV * 1000`.
3. Apply it: `sysctl dev.f71889f.0.in0_mult=2000`, and make it permanent
   through a profile or a startup script.
4. Find which temperature sensor is the CPU one with
   `sh tools/cputemp_test.sh` (it loads the cores and correlates the
   sensors with `coretemp`).
5. Find which fan header is which by unplugging a fan (briefly) and watching
   `fanN`.
6. The watchdog: leave it off until you tested it with
   `sh tools/wdttest.sh pin` (read its warnings first). Only then use
   `hw.f71889f.wdt_enable="2"`.

## Adding a profile

Profiles are plain data in `f71889f.c` (`struct f71889f_board`). Copy
`board_msi_g41m`, set `maker` and `product` (check
`kenv smbios.planar.maker` and `smbios.planar.product`), the multipliers,
the descriptions, `fan_required` and, when verified, the default limits. Set
`wdt_verified = 1` **only** if you triggered a real watchdog reset on that
board with `wdttest` and it was clean. Add the profile to the board table in
the source and send a pull request with the evidence listed in
[CONTRIBUTING](../../CONTRIBUTING.md): collect report, comparison with the
BIOS or a multimeter, and the `wdttest` result if applicable.
