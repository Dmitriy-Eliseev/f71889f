# Monitoring systems (node_exporter, Prometheus, Grafana)

[English](monitoring.md) | [Русский](../ru/monitoring.md) | [Back to README](../../README.md)

FreeBSD has no common hardware-monitor interface, so a monitoring program
does not find the driver by itself. Any program that can read `sysctl` or run
a command can use it. This page shows the setup with the **Prometheus
node_exporter**, whose *textfile collector* picks up a small file written by
a script. Other agents (Zabbix `UserParameter`, collectd or Telegraf `exec`,
`snmpd extend`) can use the same idea with `sysctl dev.f71889f.0`.

**Status.** Checked on the reference system (FreeBSD 15.1, node_exporter
1.11, Prometheus 3.15, Grafana 13.1): driver -> `sysctl` -> script ->
node_exporter -> `/metrics`, including the response to a CPU load; the
Prometheus configuration and rules (`promtool check` is clean, all 8 rules
load); the scrape; the provisioned Grafana data source and dashboard; one
alert end to end (`F71889fFanTooSlow` fired when `fan1_min` was raised above
the real speed and cleared when it was restored). The other seven rules are
syntactically valid and loaded, but their conditions were not provoked.
Do not run it alongside programs that access the Super I/O ports themselves
(for example `mbmon`).

## Setup

```sh
pkg install node_exporter
install -m 755 examples/node_exporter/f71889f_prom.sh /usr/local/bin/
/usr/local/bin/f71889f_prom.sh && cat /var/tmp/node_exporter/f71889f.prom

sysrc node_exporter_enable=YES
sysrc node_exporter_listen_address="127.0.0.1:9100"
service node_exporter start
curl -s http://127.0.0.1:9100/metrics | grep -E 'f71889f|textfile'
```

The rc script of the package already passes
`--collector.textfile.directory=/var/tmp/node_exporter` (variable
`node_exporter_textfile_dir`) and the listen address
(`node_exporter_listen_address`). **Do not repeat these flags in
`node_exporter_args`**: with the directory given twice every metric is
collected twice and `/var/log/messages` fills with `collected before with
the same name and label values`. Check with
`ps -auxww | grep '[n]ode_exporter'`: each flag must appear once.

Use `127.0.0.1` unless the server that scrapes the metrics must reach the
exporter over the network (then restrict access with a firewall). If you
need other flags, put them in `node_exporter_args`; it goes through `eval`
in the rc script, so escape `(`, `)`, `$` and `|`.

When you filter the output with `grep`, remember that the labels are printed
in alphabetical order: `name` comes before `sensor`, for example
`f71889f_fan_rpm{name="CPU FAN speed",sensor="fan0"}`.

Update the file from cron, a sample every 10 seconds:

```
* * * * * root /usr/local/bin/f71889f_prom.sh -c 6 -i 10
```

Options: `-d dir` (textfile directory), `-c count` (samples per run, default
1), `-i seconds` (pause between samples, default 10). Keep `count * interval`
under 60 s so that runs do not overlap.

## Metrics

| Metric | Labels | Meaning |
|--------|--------|---------|
| `f71889f_up` | | 1 if the driver answered, otherwise 0 (then nothing else is written) |
| `f71889f_watchdog_active` | | 1 while the watchdog timer runs |
| `f71889f_temperature_celsius` | `sensor`, `name` | temperature |
| `f71889f_temperature_warn_celsius`, `..._crit_celsius` | `sensor` | thresholds, only if set |
| `f71889f_voltage_volts` | `sensor`, `name` | voltage after the board multiplier |
| `f71889f_voltage_min_volts`, `..._max_volts` | `sensor` | limits, only if set |
| `f71889f_fan_rpm` | `sensor`, `name` | speed, 0 = stopped or not connected |
| `f71889f_fan_min_rpm` | `sensor` | alarm limit, only if set |
| `f71889f_fan_required` | `sensor` | 1 if the fan must always run |

`sensor` is the sysctl name (`temp0`, `in0`, `fan0`), `name` is the text from
the board profile (`sysctl -d dev.f71889f.0.in0`), for example `+3.3V rail`
or `CPU FAN speed`. Inputs whose role is unknown (`in4`..`in6` on the MSI
G41M-P33) are not exported. An empty fan header reads 0 RPM all the time, so
do not alert on every `f71889f_fan_rpm == 0`: use `f71889f_fan_required`.

## Prometheus

```sh
pkg install prometheus3
mkdir -p /usr/local/etc/prometheus
cp /usr/local/etc/prometheus.yml /usr/local/etc/prometheus.yml.orig
install -m 644 examples/prometheus/prometheus.yml /usr/local/etc/prometheus.yml
install -m 644 examples/prometheus/alerts.yml /usr/local/etc/prometheus/alerts.yml
promtool check config /usr/local/etc/prometheus.yml
sysrc prometheus_enable=YES
sysrc prometheus_args="--web.listen-address=127.0.0.1:9090"
service prometheus start
```

The example scrapes node_exporter every 10 s (the file is rewritten every
10 s). Check: `curl -s 'http://127.0.0.1:9090/api/v1/query?query=f71889f_up'`
returns 1, `curl -s http://127.0.0.1:9090/api/v1/rules` lists the rules.
The package is `prometheus3` on FreeBSD 15 (`pkg search -x '^prometheus'`
shows the others); its rc script has no listen-address variable, hence
`prometheus_args`.

To test an alert without disturbing the machine, raise the limit of a fan that
is **not** required above its real speed, wait about 90 s and restore it:

```sh
sysctl dev.f71889f.0.fan1_min=4000
sleep 90; curl -s http://127.0.0.1:9090/api/v1/alerts     # F71889fFanTooSlow, firing
sysctl dev.f71889f.0.fan1_min=1500                         # your previous value
```

Do not do this with the required CPU fan.

## Grafana

```sh
pkg install grafana
mkdir -p /usr/local/etc/grafana/provisioning/datasources \
    /usr/local/etc/grafana/provisioning/dashboards /usr/local/etc/grafana/dashboards
install -m 644 examples/grafana/grafana.ini /usr/local/etc/grafana/grafana.ini
install -m 644 examples/grafana/provisioning/datasources/f71889f.yml /usr/local/etc/grafana/provisioning/datasources/
install -m 644 examples/grafana/provisioning/dashboards/f71889f.yml /usr/local/etc/grafana/provisioning/dashboards/
install -m 644 examples/grafana/dashboards/f71889f.json /usr/local/etc/grafana/dashboards/
sysrc grafana_enable=YES
service grafana start
```

The example `grafana.ini` listens on `127.0.0.1:3000` only; open it from
another computer through an SSH tunnel
(`ssh -L 3000:127.0.0.1:3000 user@host`, then `http://localhost:3000`). The
default login is `admin` / `admin`, change the password at the first login.
The data source (`Prometheus`, uid `prometheus-local`) and the dashboard
`f71889f hardware monitor` are created from the provisioning files. The
dashboard has the status of the driver and watchdog, the CPU temperature and
fan, the margin to the critical temperature, the temperatures with their
thresholds, the fans with their limits and the voltages.

Grafana 13 on FreeBSD notes (from the package message): some bundled plugins
have no FreeBSD build, so `elasticsearch` and `zipkin` are disabled in the
example. `preinstall_disabled = true` and `public_key_retrieval_disabled = true`
stop Grafana from trying to download apps and plugin signature keys from
grafana.com at start-up (these attempts end with `403` and `level=error` lines
in the log). Two harmless `level=error` lines remain in the first minute:
`Could not get process start time, stat /proc/<pid>` (procfs is not mounted)
and one `403` from the check for outdated plugins.

Restart Grafana in two steps, because it needs several seconds to stop and
`service grafana restart` may then not start it again:
`service grafana stop; sleep 10; service grafana start`.

## Staleness

If cron stops, node_exporter keeps serving the last file. The metric
`node_textfile_mtime_seconds{file=~".*/f71889f.prom"}` shows its age;
`examples/prometheus/alerts.yml` has an alert for `time() - mtime > 180`.

## Alerting rules

`examples/prometheus/alerts.yml` contains example Prometheus rules for
stale data, driver down, temperature, fans and voltages. They mirror the
`devd` alarms of the driver but work on a monitoring server. Both can be used
together: `devd` acts on the machine itself (log, power off), Prometheus
notifies you. Check the rules with `promtool check rules` and adapt them.

## Uninstall

```sh
service node_exporter stop
sysrc -x node_exporter_enable node_exporter_listen_address
sed -i '' '/f71889f_prom.sh/d' /etc/crontab
rm /usr/local/bin/f71889f_prom.sh /var/tmp/node_exporter/f71889f.prom
```
