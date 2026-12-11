# Системы мониторинга (node_exporter, Prometheus, Grafana)

[English](../en/monitoring.md) | [Русский](monitoring.md) | [К README](../../README.ru.md)

В FreeBSD нет общего интерфейса аппаратного мониторинга, поэтому программа
мониторинга сама драйвер не найдёт. Использовать его может любая программа,
которая умеет читать `sysctl` или запускать команду. Здесь показана настройка
для **Prometheus node_exporter**: его *textfile collector* подхватывает
небольшой файл, который пишет скрипт. Другие агенты (Zabbix `UserParameter`,
`exec` в collectd или Telegraf, `snmpd extend`) могут использовать ту же идею
с `sysctl dev.f71889f.0`.

**Статус.** Проверено на эталонной системе (FreeBSD 15.1, node_exporter
1.11, Prometheus 3.15, Grafana 13.1): драйвер -> `sysctl` -> скрипт ->
node_exporter -> `/metrics`, включая реакцию на нагрузку процессора;
конфигурация и правила Prometheus (`promtool check` без замечаний, загружены
все 8 правил); сбор метрик; источник данных и дашборд Grafana из
provisioning-файлов; одна тревога от начала до конца (`F71889fFanTooSlow`
сработала, когда `fan1_min` подняли выше реальных оборотов, и погасла после
возврата значения). Остальные семь правил синтаксически верны и загружены, но
их условия не провоцировались. Не используйте её одновременно с программами,
которые сами обращаются к портам Super I/O (например, `mbmon`).

## Настройка

```sh
pkg install node_exporter
install -m 755 examples/node_exporter/f71889f_prom.sh /usr/local/bin/
/usr/local/bin/f71889f_prom.sh && cat /var/tmp/node_exporter/f71889f.prom

sysrc node_exporter_enable=YES
sysrc node_exporter_listen_address="127.0.0.1:9100"
service node_exporter start
curl -s http://127.0.0.1:9100/metrics | grep -E 'f71889f|textfile'
```

rc-скрипт пакета уже сам передаёт
`--collector.textfile.directory=/var/tmp/node_exporter` (переменная
`node_exporter_textfile_dir`) и адрес (`node_exporter_listen_address`).
**Не повторяйте эти флаги в `node_exporter_args`**: если каталог указан
дважды, каждая метрика собирается дважды, а `/var/log/messages` заполняется
сообщениями `collected before with the same name and label values`.
Проверка: `ps -auxww | grep '[n]ode_exporter'`, каждый флаг должен встречаться
один раз.

Оставьте `127.0.0.1`, если серверу, который собирает метрики, не нужен доступ
к экспортёру по сети (иначе ограничьте доступ файрволом). Другие флаги
добавляйте в `node_exporter_args`; он проходит через `eval` в rc-скрипте,
поэтому экранируйте `(`, `)`, `$` и `|`.

При фильтрации вывода через `grep` помните, что метки выводятся по алфавиту:
`name` идёт раньше `sensor`, например
`f71889f_fan_rpm{name="CPU FAN speed",sensor="fan0"}`.

Файл обновляется из cron, отсчёт раз в 10 секунд:

```
* * * * * root /usr/local/bin/f71889f_prom.sh -c 6 -i 10
```

Параметры: `-d каталог` (каталог textfile), `-c число` (отсчётов за запуск,
по умолчанию 1), `-i секунды` (пауза между отсчётами, по умолчанию 10).
`число * пауза` должно быть меньше 60 с, чтобы запуски не пересекались.

## Метрики

| Метрика | Метки | Смысл |
|---------|-------|-------|
| `f71889f_up` | | 1, если драйвер ответил, иначе 0 (тогда остальное не пишется) |
| `f71889f_watchdog_active` | | 1, пока работает таймер watchdog |
| `f71889f_temperature_celsius` | `sensor`, `name` | температура |
| `f71889f_temperature_warn_celsius`, `..._crit_celsius` | `sensor` | пороги, только если заданы |
| `f71889f_voltage_volts` | `sensor`, `name` | напряжение после множителя платы |
| `f71889f_voltage_min_volts`, `..._max_volts` | `sensor` | пределы, только если заданы |
| `f71889f_fan_rpm` | `sensor`, `name` | обороты, 0 = остановлен или не подключён |
| `f71889f_fan_min_rpm` | `sensor` | порог тревоги, только если задан |
| `f71889f_fan_required` | `sensor` | 1, если вентилятор обязан крутиться |

`sensor` — имя в sysctl (`temp0`, `in0`, `fan0`), `name` — текст из профиля
платы (`sysctl -d dev.f71889f.0.in0`), например `+3.3V rail` или `CPU FAN
speed`. Входы с неизвестным назначением (`in4`..`in6` на MSI G41M-P33) не
экспортируются. Пустой разъём вентилятора всё время показывает 0 об/мин,
поэтому не делайте тревогу на любое `f71889f_fan_rpm == 0`: используйте
`f71889f_fan_required`.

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

Пример опрашивает node_exporter каждые 10 с (файл переписывается каждые 10 с).
Проверка: `curl -s 'http://127.0.0.1:9090/api/v1/query?query=f71889f_up'`
возвращает 1, `curl -s http://127.0.0.1:9090/api/v1/rules` показывает
правила. На FreeBSD 15 пакет называется `prometheus3` (остальные покажет
`pkg search -x '^prometheus'`); в его rc-скрипте нет переменной для адреса,
поэтому используется `prometheus_args`.

Чтобы проверить тревогу, не мешая машине, поднимите предел вентилятора,
который **не** обязателен, выше его реальных оборотов, подождите около 90 с и
верните значение:

```sh
sysctl dev.f71889f.0.fan1_min=4000
sleep 90; curl -s http://127.0.0.1:9090/api/v1/alerts     # F71889fFanTooSlow, firing
sysctl dev.f71889f.0.fan1_min=1500                         # прежнее значение
```

Не делайте этого с обязательным вентилятором процессора.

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

Пример `grafana.ini` слушает только `127.0.0.1:3000`; с другого компьютера
открывайте через SSH-туннель
(`ssh -L 3000:127.0.0.1:3000 user@host`, затем `http://localhost:3000`).
Вход по умолчанию `admin` / `admin`, пароль смените при первом входе.
Источник данных (`Prometheus`, uid `prometheus-local`) и дашборд `f71889f
hardware monitor` создаются из provisioning-файлов. На дашборде: состояние
драйвера и watchdog, температура и вентилятор процессора, запас до критической
температуры, температуры с порогами, вентиляторы с пределами и напряжения.

Заметки про Grafana 13 на FreeBSD (из сообщения пакета): у части встроенных
плагинов нет сборки для FreeBSD, поэтому в примере отключены `elasticsearch` и
`zipkin`. `preinstall_disabled = true` и `public_key_retrieval_disabled = true`
не дают Grafana при запуске пытаться скачать приложения и ключи подписей
плагинов с grafana.com (такие попытки заканчиваются `403` и строками
`level=error` в логе). В первую минуту остаются две безвредные строки
`level=error`: `Could not get process start time, stat /proc/<pid>` (не
смонтирована procfs) и одна `403` от проверки устаревших плагинов.

Перезапускайте Grafana в два шага: ей нужно несколько секунд на остановку, и
`service grafana restart` может её потом не запустить:
`service grafana stop; sleep 10; service grafana start`.

## Устаревшие данные

Если cron остановится, node_exporter продолжит отдавать последний файл.
Возраст файла показывает метрика
`node_textfile_mtime_seconds{file=~".*/f71889f.prom"}`; в
`examples/prometheus/alerts.yml` есть тревога на `time() - mtime > 180`.

## Правила тревог

`examples/prometheus/alerts.yml` содержит примеры правил Prometheus:
устаревшие данные, драйвер не отвечает, температура, вентиляторы, напряжения.
Они повторяют тревоги `devd` самого драйвера, но работают на сервере
мониторинга. Можно использовать вместе: `devd` действует на самой машине (лог,
выключение), Prometheus сообщает вам. Проверьте правила через `promtool check
rules` и подстройте под себя.

## Удаление

```sh
service node_exporter stop
sysrc -x node_exporter_enable node_exporter_listen_address
sed -i '' '/f71889f_prom.sh/d' /etc/crontab
rm /usr/local/bin/f71889f_prom.sh /var/tmp/node_exporter/f71889f.prom
```
