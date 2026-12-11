# Diagnostic tools

[English](README.md) | [Русский](README.ru.md) | [Back to README](../README.md)

Run everything as root, from the source directory, after
`kldload ./f71889f.ko`. Results go to files in the current directory. The
only things written to the chip are the logical-device selection (`sioregs`)
and the register index inside the driver (`regdump`); `wdttest` writes
watchdog registers and is **dangerous**, see below.

| Tool | Purpose |
|------|---------|
| `collect.sh` | One report: system versions, SMBIOS, modules, `dmesg`, sysctls, watchdog support, `superiotool -d` (if installed), monitor registers 0x00-0xFF |
| `sioregs.sh` / `sioregs.c` | Dump of the Super I/O configuration space (global registers, LDN 04, 06, 07, 0A, 0B), including the watchdog registers that `superiotool` does not show |
| `regdump.sh` | Dump of the hardware monitor registers (part of `collect.sh`) |
| `cputemp_test.sh` + `cputemp_summary.awk` | Which sensor is the CPU one |
| `hwlog.sh` + `hwsummary.awk` | Long-term logging to CSV, with a summary of glitches |
| `wdttest.sh` / `wdttest.c` | Arms the watchdog once and sees whether it resets the machine. **Dangerous** |

## collect.sh (about 5 s)

```sh
sh tools/collect.sh
```

Writes `f71889f-report_<host>_<time>.txt`. **Review it before sharing:** it
contains the host name and `kenv smbios.*`, which may include serial
numbers and the system UUID, and `dmesg` may contain MAC addresses.

## sioregs.sh (about 2 s)

```sh
sh tools/sioregs.sh > sioregs.txt
```

Builds `sioregs.c` (needs `cc` from the base system) and reads the global
registers and LDN 04, 06, 07, 0A, 0B. The index values 0x87 and 0xAA are
printed as `xx`: writing them to the index port enters or leaves
configuration mode, so they cannot be read. If the chip stops answering in
the middle of a dump, the program stops with a message instead of printing
empty values. Needs `/dev/io` (`kern.securelevel` = -1, the default). Do not
run it while the module loads or the machine suspends.

## cputemp_test.sh (about 3.5 min)

```sh
sh tools/cputemp_test.sh [idle_s load_s cool_s]
```

30 s idle, 90 s full load on all cores, 90 s cooling (defaults). Once a
second it records temp0..2 and the core temperatures and prints, for each
sensor, each core and the core average: the rise after 3, 10 and 30 s, the
time to 50 % and 90 % of the rise, the time to cool by half and the
correlation with the core average. Output: `cputemp_<host>_<time>.csv`.
Increase the last argument if the room is warm and the sensors do not cool
down in time.

## hwlog.sh (soak test)

```sh
nohup sh tools/hwlog.sh 5 21600 &       # every 5 s for 6 hours
awk -f tools/hwsummary.awk hwlog_<host>_<time>.csv
```

Writes all values to CSV; at the end prints a summary: empty reads, minimum,
maximum and sudden jumps between consecutive samples. Isolated jumps in an
otherwise smooth series point to glitchy reads (for example a race on a
shared port).

## wdttest.sh (DANGEROUS: may reset the machine)

```sh
sh tools/wdttest.sh pin            # ball 40 as WDTRST#, what the driver uses
sh tools/wdttest.sh pwrok          # only if pin did not reset the machine
sh tools/wdttest.sh clear          # put the chip back to a clean state
```

Arms the hardware watchdog for 20 s (second argument 5..120) and does **not**
refresh it. Modes: `pin` (ball 40 switched from GPIO12 to WDTRST#, as the
Linux `f71808e_wdt` driver does), `pwrok` (reset through PWROK, the
datasheet path Linux does not use), `both`.

Before running: stop everything that must not be interrupted and `sync`. The
script prints a warning and asks you to type `YES` (the `wdttest` binary
itself needs `--i-understand`).

Outcomes:

1. The machine reset: this watchdog output is connected to the reset logic.
   After boot check the disks (`fsck`, `zpool status`) and keep
   `wdttest_<mode>_<time>.log`; it is written with `fsync`, so it has
   everything up to the last second before the reset.
2. No reset and the tool says `the chip timed out but the machine did not
   reset`: the chip counted down, but this output is not wired on the board.
   Try the next mode.
3. `the chip never reported a timeout`: the timer did not count. Send the log.

Notes:

* The tool uses the 125 ms **pulse** mode, like the Linux driver. Level mode
  can hold the board in reset until power is removed.
* Every register the tool changes is put back; Ctrl-C, SIGTERM and SIGHUP
  disarm the timer and restore the chip. **Do not use `kill -9`**: the timer
  stays armed and the machine resets when it expires.
* It refuses to run if someone else already armed the watchdog, if LDN 07
  is disabled or if the chip is not recognised. A timeout flag left from an
  earlier reset (F5 bit 6) is reported and cleared on the next run.
* `sioregs` and `wdttest` enter the Super I/O configuration mode; while
  `watchdogd` runs, the driver also touches the chip once a second. A rare
  collision can corrupt a dump: repeat the run, preferably with `watchdogd`
  stopped.
