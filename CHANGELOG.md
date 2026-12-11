# Changelog

All notable changes. The version is the `MODULE_VERSION` of the module.
Entries before 8 are summarised from development notes.

## 8 — 2026-12 (first public release)

* Voltage alarms: `inN_min` / `inN_max`, events `VOLT_LOW`, `VOLT_HIGH`,
  `VOLT_OK`, default ±10 % limits in the MSI G41M-P33 profile.
* Debounce of two polls for temperatures, fans and voltages; hysteresis.
* Quiet period of 3 polls after resume; `MONITOR_FAIL` if the monitor does
  not answer after resume; the watchdog logical device is re-checked.
* The watchdog stop is read back and a failure is reported.
* Fixes from an independent code review, verified on hardware.
* devd: the CPU-fan shutdown rule has priority 20 and its own log line.
* Monitoring examples (not part of the module): `node_exporter` textfile
  script, Prometheus configuration and alert rules, Grafana provisioning and
  dashboard; see `docs/*/monitoring.md`.

## 7

* Fan alarms: `fanN_min`, `fanN_required`, events `FAN_LOW`, `FAN_OK`.

## 6

* Temperature limits `tempN_warn` / `tempN_crit`, events `TEMP_WARN`,
  `TEMP_CRIT`, `TEMP_OK`, `TEMP_FAIL`; devd sample rules.
* Watchdog stopped on shutdown, suspend, detach (also `reboot -n`).

## 5

* Watchdog output switched to the 125 ms pulse mode (level mode could hold
  the board in reset).

## 1–4

* Hardware monitor through sysctl, board profile for the MSI G41M-P33 Combo,
  first watchdog implementation.
