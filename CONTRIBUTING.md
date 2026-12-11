# Contributing / Участие в разработке

[English](#english) | [Русский](#русский)

## English

Thanks for helping. The most useful contributions are **bug reports with
data**, **verified board profiles** and **documentation fixes**.

### Bug reports

Open an issue and include:

* FreeBSD version and architecture (`uname -a`), the board maker and
  product (`kenv smbios.planar.maker smbios.planar.product`);
* the report from `sh tools/collect.sh`. **Remove serial numbers, UUIDs and
  MAC addresses** from it first;
* what you did, what you expected and what happened (`dmesg` lines,
  sysctl output).

### New board profile

Please send a pull request containing:

1. the profile in `f71889f.c` (see [docs/en/boards.md](docs/en/boards.md));
2. the `collect.sh` report and the `sioregs.sh` dump;
3. a comparison of every voltage you put in the profile with the BIOS or a
   multimeter, and of the fans and temperatures with something you trust;
4. for `wdt_verified = 1`: the `wdttest.sh pin` log showing a clean reset and
   a normal boot afterwards.

### Code

* Follow FreeBSD `style(9)`: tabs of 8, lines up to 80 columns, `#define`
  followed by a tab, braces on their own line only for functions, function
  type on its own line, `return (x);`, comments in `/* */`.
* Every source file starts with the license header: SPDX tag, `Program:`,
  `File:`, `Created:` and `Copyright (C) <year> <name>`.
* The driver must build on FreeBSD with the kernel flags and `-Werror`:
  `make` in the source directory.
* Run `make -C tests test` and `make -C tests sanitize`; add a test group for
  every new behaviour. The simulator does not replace a build and a run on
  FreeBSD, say in the pull request what you ran it on.
* Anything that can power a machine off or reset it needs a hardware test or
  an explicit note that it was only simulated.
* Documentation exists in English and Russian (`docs/en`, `docs/ru`,
  `README.md`, `README.ru.md`); update both, or ask for help with one of
  them in the pull request.

By contributing you agree that your contribution is licensed under the
BSD 2-Clause license of this project.

## Русский

Лучше всего помогают **отчёты об ошибках с данными**, **проверенные профили
плат** и **исправления документации**.

### Отчёты об ошибках

Создайте issue и приложите:

* версию и архитектуру FreeBSD (`uname -a`), производителя и модель платы
  (`kenv smbios.planar.maker smbios.planar.product`);
* отчёт `sh tools/collect.sh`. Сначала **удалите из него серийные номера,
  UUID и MAC-адреса**;
* что вы делали, что ожидали и что получилось (строки `dmesg`, вывод sysctl).

### Профиль новой платы

Отправьте pull request, в котором будут:

1. профиль в `f71889f.c` (см. [docs/ru/boards.md](docs/ru/boards.md));
2. отчёт `collect.sh` и дамп `sioregs.sh`;
3. сверка каждого напряжения из профиля с BIOS или мультиметром, а также
   вентиляторов и температур с чем-то, чему вы доверяете;
4. для `wdt_verified = 1`: лог `wdttest.sh pin` с чистым сбросом и нормальной
   загрузкой после него.

### Код

* Следуйте FreeBSD `style(9)`: табуляция 8, строки до 80 колонок, после
  `#define` табуляция, фигурная скобка на отдельной строке только у функций,
  тип функции на отдельной строке, `return (x);`, комментарии `/* */`.
* Каждый файл начинается с лицензионного заголовка: тег SPDX, `Program:`,
  `File:`, `Created:` и `Copyright (C) <год> <имя>`.
* Драйвер должен собираться на FreeBSD с флагами ядра и `-Werror`: `make` в
  каталоге с исходниками.
* Запустите `make -C tests test` и `make -C tests sanitize`; для нового
  поведения добавляйте группу тестов. Симулятор не заменяет сборку и запуск
  на FreeBSD: укажите в pull request, где вы это запускали.
* Всё, что может выключить или сбросить машину, требует проверки на железе
  либо явной пометки, что проверено только в симуляторе.
* Документация ведётся на английском и русском (`docs/en`, `docs/ru`,
  `README.md`, `README.ru.md`); обновляйте обе версии или попросите помощи с
  одной из них в pull request.

Отправляя изменения, вы соглашаетесь, что они распространяются по лицензии
BSD 2-Clause этого проекта.
