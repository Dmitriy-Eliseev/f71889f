# Установка

[English](../en/installation.md) | [Русский](installation.md) | [К README](../../README.ru.md)

## Требования

* FreeBSD 15.x, amd64 (разрабатывалось и проверено на 15.1). Драйвер
  использует пятиаргументную форму `DRIVER_MODULE()` из FreeBSD 14 и новее.
* Исходники **работающего** ядра в `/usr/src` (достаточно `/usr/src/sys`) и
  компилятор из базовой системы.
* Материнская плата с Super I/O Fintek F71889F (ID чипа `0x0723`). Проверить
  можно утилитой `sioregs` из [tools](../../tools/README.ru.md).
* Права root. Для утилит, которые используют `/dev/io`, нужен
  `kern.securelevel = -1`; самому драйверу это не требуется.

## Сборка и проверка

```sh
cd f71889f
make
kldload ./f71889f.ko
dmesg | tail
sysctl dev.f71889f.0
```

Успешное подключение на эталонной плате:

```
f71889f0: <Fintek F71889F hardware monitor> at port 0xa00-0xa07 on isa0
f71889f0: board profile: MSI G41M-P33 Combo (MS-7592)
f71889f0: watchdog registered (125 ms pulse on WDTRST#)
```

На плате без профиля драйвер напишет `unknown board, voltage inputs are raw`.
Выгрузка: `kldunload f71889f`.

На эталонной системе сборка идёт без предупреждений с `-Werror`. Если ваш
компилятор строже, пожалуйста, создайте issue.

## Постоянная установка

```sh
make install                      # f71889f.ko в /boot/modules
```

Добавьте в `/boot/loader.conf` (см. `examples/loader.conf`):

```
f71889f_load="YES"
```

Пороги и параметры watchdog описаны в [использовании](usage.md) и
[watchdog](watchdog.md). Затем перезагрузитесь или выполните
`kldload f71889f`.

### Man-страница

```sh
install -m 444 f71889f.4 /usr/local/share/man/man4/
man f71889f
```

(`man ./f71889f.4` читает страницу прямо из каталога с исходниками.)

### Правила devd (по желанию, прочитайте предупреждение)

```sh
cp devd/f71889f.conf /usr/local/etc/devd/f71889f.conf
service devd restart
```

Пример правил пишет в лог все тревоги. Два правила ещё и **выключают
машину**: `TEMP_CRIT` и `FAN_LOW` у *обязательного* вентилятора (на MSI
G41M-P33 это CPU FAN). Чтобы не получить сюрпризов:

1. Сначала задавайте пороги через `sysctl`. Они действуют сразу и
   сбрасываются при перезагрузке, поэтому неверное значение не помешает
   следующей загрузке.
2. Проверьте правила без строк выключения (см. заголовок файла conf).
3. Только потом записывайте значения в `loader.conf`.
4. Заранее прочитайте, как восстановиться:
   [неполадки](troubleshooting.md#машина-выключается-сама-сразу-после-загрузки).

## Удаление

```sh
kldunload f71889f
rm /boot/modules/f71889f.ko /usr/local/etc/devd/f71889f.conf
# удалите строки f71889f_load и hw.f71889f.* из /boot/loader.conf
service devd restart
```

При выгрузке модуля таймер watchdog останавливается.
