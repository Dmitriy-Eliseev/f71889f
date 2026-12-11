# Usage

[English](usage.md) | [Русский](../ru/usage.md) | [Back to README](../../README.md)

All variables live under `dev.f71889f.0`. Loader tunables are under
`hw.f71889f`. See also `f71889f(4)`.

## Reading sensors

```sh
sysctl dev.f71889f.0 | grep -E 'temp[0-9]:|in[0-8]:|fan[0-9]:'
```

| Variable | Meaning |
|----------|---------|
| `tempN` (N = 0..2) | Temperature, printed in °C (the value is `IK`, deci-Kelvin). Reading returns `EIO` if the value is outside -40..125 °C (open or broken sensor). |
| `inN` (N = 0..8) | Voltage in mV after multiplying by `inN_mult`. 8-bit ADC, 8 mV per step before the multiplier. |
| `inN_mult` | Scale factor in 1/1000 (1000 = x1). 1..100000. Writable; use it to calibrate an unknown board. |
| `fanN` (N = 0..2) | Speed in RPM, `0` = stopped or not connected. The chip counter overflows below about 366 RPM, slower fans read 0. |
| `wdt_active` | `1` while the watchdog timer runs. |
| `reg_index`, `reg_value` | Raw access to a hardware monitor register, for diagnostics. |

The names and meanings depend on the board profile
(`sysctl -d dev.f71889f.0.in3`). On the MSI G41M-P33 Combo:

| Sensor | Meaning |
|--------|---------|
| temp0 | T1: CPU, D1+ diode, fast response to CPU load |
| temp1 | T2: follows CPU load slowly |
| temp2 | T3: System |
| in0 / in1 / in2 / in3 | +3.3V / Vcore / +12V / +5V |
| in7 / in8 | 3VSB / VBAT |
| in4..in6 | role unknown |
| fan0 / fan1 / fan2 | CPU FAN (required) / SYS FAN 2 / SYS FAN 1 |

## Alarms

The driver polls every 5 seconds. It logs to the console / `dmesg` and sends
a `devd` event. It **never powers the machine off itself**; that is a devd
rule you install (see [installation](installation.md)).

To avoid false alarms from a single bad sample:

* A temperature, fan or voltage must be out of range for **two polls in a
  row (10 s)** before an alarm starts. A temperature going *down* in level
  is reported at once.
* After resume from sleep nothing is judged for 3 polls (15 s).

### Temperatures

```sh
sysctl dev.f71889f.0.temp0_warn=60C
sysctl dev.f71889f.0.temp0_crit=75C
sysctl dev.f71889f.0.temp0_warn=0C      # switch a limit off
```

* `sysctl` needs the unit for `IK` values, so type `60C`; plain `0` is not
  accepted. A disabled limit prints as `-273.1C`.
* `warn` must be below `crit`, otherwise the write fails with `EINVAL`.
* Hysteresis is 3 °C on the way down. `TEMP_CRIT` repeats every 30 s.
* If a sensor with a limit set returns an invalid value, one `TEMP_FAIL`
  event is sent and that sensor is not enforced until it recovers.

Loader tunables use whole degrees: `hw.f71889f.temp0_warn="60"`.

### Fans

```sh
sysctl dev.f71889f.0.fan1_min=800       # alarm below 800 RPM, 0 = off
sysctl dev.f71889f.0.fan0_required=1    # the fan must always run
```

* A *required* fan alarms when it stops even with `fanN_min=0`
  (the board profile marks the CPU fan on the MSI G41M-P33).
* Any other fan is watched only if `fanN_min` is set **and** only after it has
  been seen spinning, so an empty connector never alarms.
* The alarm ends when the speed is 10 % + 50 RPM above the limit.
  `FAN_LOW` repeats every 30 s.
* A limit below 366 RPM is meaningless (see above).

### Voltages

```sh
sysctl dev.f71889f.0.in3_min=4500
sysctl dev.f71889f.0.in3_max=5500
```

* Limits are in mV **after** `inN_mult`. If you change the multiplier, set the
  limits again. `min` must be below `max`. `0` = off.
* The MSI G41M-P33 profile enables ±10 % on +3.3V, +12V and +5V by default.
  Vcore depends on load, the other inputs are unknown, so they have no
  defaults.
* ADC resolution limits precision: 16 mV on in0, 42 mV on in3, 88 mV on in2.
* The alarm ends when the value is inside by 1 % (at least one ADC step).
  `VOLT_LOW` / `VOLT_HIGH` repeat every 30 s.
* Quick test without touching the power supply: raise `in0_min` above the
  present reading, wait 10 s, look into `/var/log/messages`, restore the limit.

### Loader tunables

```
hw.f71889f.wdt_enable="0|1|2"
hw.f71889f.tempN_warn / tempN_crit    whole degrees C
hw.f71889f.fanN_min / fanN_required
hw.f71889f.inN_min / inN_max          mV
```

Out-of-range values are reported on the console and ignored. A tunable
`inN_min` / `inN_max` of `0` also switches off a limit set by the board
profile.

## devd events

System `HW`, subsystem `f71889f`; the event type and its data:

| Type | Data | Repeats |
|------|------|---------|
| `TEMP_WARN`, `TEMP_CRIT`, `TEMP_OK` | `unit sensor temp warn crit` | CRIT every 30 s |
| `TEMP_FAIL` | `unit sensor` | once per episode |
| `FAN_LOW`, `FAN_OK` | `unit sensor rpm min required` | LOW every 30 s |
| `VOLT_LOW`, `VOLT_HIGH`, `VOLT_OK` | `unit sensor mv min max` | LOW/HIGH every 30 s |
| `MONITOR_FAIL` | `unit` | once |

`MONITOR_FAIL` means the monitor did not answer after resume from sleep;
nothing is monitored any more until `kldunload` / `kldload`.

Watch events live: `service devd stop; devd -d` (or tail `/var/log/messages`
with the sample rules installed). Writing your own rules:

```
notify 10 {
	match "system"    "HW";
	match "subsystem" "f71889f";
	match "type"      "TEMP_CRIT";
	action "logger -p daemon.crit -t f71889f $sensor is $temp C";
};
```

Rules of `devd.conf(5)` you will run into:

* When several statements match one event, **only the one with the highest
  priority runs**. The CPU-fan shutdown rule (priority 20) therefore writes
  its own log line.
* Do not put `$variables` inside single quotes in `action`, and avoid
  parentheses; the expanded values are already quoted for `sh`.
