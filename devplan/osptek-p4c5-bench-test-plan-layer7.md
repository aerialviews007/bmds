# Userspace ABI bench runbook — layer 7 (build 7) on the OSPTek ESP32-P4C5

Gate rule for this layer: the emulator half is green for these bytes (see
`osptek-p4c5-userspace-abi-test-plan-layer7.md`); this document is the bench
half. Layer 7 is the userspace ABI: the syscall table (C, append-only,
`docs/ABI.md`), the ELF loader, program execution (heap-identity **and**
exec-window), faults that end a program and not the system, `programs/protect`
modes, and the BusyBox/scripts surface on top. It also carries a regression
sweep of every headline gate from builds 1-6 (§8).

## 0. Identity — check before you start

| Item | Value |
|---|---|
| Branch / commit | `port/osptek-p4c5-bmds-abi` @ `2ff889ad` lineage (later commits on that branch are `devplan/`-only) |
| Firmware version | `BMDS 0.4.0+2ff889ad` (printed by `version`) |
| Image file | `bmds_layer7_flash.bin` (complete 16 MB image, flashed at `0x0`) |
| sha256 | `bd92630099942e27a57985104f4d47c1e9ff11c334f905da7f21edc8fb323d46` |
| Emulator variant (NEVER flash) | `l7-qemu16.bin`, sha `4ac9ab39446924749977dc5480d3918a180d48f646956ab6e67a9da5c004d734` (PIE 0, `portCount 0`, glyph PIE 0) |

```
sha256sum bmds_layer7_flash.bin   # must match the value above
```

Flash like builds 3-5 (L4 plan §4): J7 USB-C, S1 towards P4:

```
esptool --chip esp32p4 -p /dev/ttyUSB0 -b 460800 \
  --before default-reset --after hard-reset write-flash 0x0 bmds_layer7_flash.bin
```

Card: the layer-6 kit card (`sd0/p0/{bin/busybox, etc/dist/links.sh, compat/}`).
Re-copy `tests/compat/v1/*.elf` into `sd0/p0/compat/` fresh before starting —
the corpus is kept exactly as built and must not have been rebuilt or edited.
For Gate 3 (recommended full ladder) also install the dist set (dropbear,
sftp-server) with `tools/bmds-dist` per `devplan/distribution.md`.

## 1. Gate order

```
G1  Boot + ABI identity                 (console only)
G2  Compatibility corpus, full          (SD card — THE layer gate)
G3  progtest suites + faults, both modes(ssh — THE layer gate)
G4  Fault containment                   (console only)
G5  Push-and-run over serial            (no reflash)
G6  Programs, scripts, applet links     (card)
G7  Jobs & processes on silicon         (carry-down, L6)
G8  Regression sweep builds 1-6         (§8)
G9  Optional long soak                  (§9)
```

## 2. G1 — boot + ABI identity

`version` → `BMDS 0.4.0+2ff889ad … ABI 1 riscv32`. The ABI lock
(`components/bmds_loader/src/abilock.c`) is compile-time `_Static_assert`s:
it is enforced by the build itself; any firmware that links has passed it.
`log show` clean; no `Stage` failures except none (USB host included on silicon).

## 3. G2 — the compatibility corpus on the card (THE gate)

From the host, board console on J7 serial (`/dev/ttyUSB0`, or the same port
you flashed with):

```
tools/bmds-compat -p /dev/ttyUSB0
```

Expected: **`all passed`** — 20 cases (hello argv/argv-quoting, `status 7`,
`exit 9`, env pass, float, files, posix incl. the FAT case-fold path, posix
through a pipe to `cat.elf`, abort 134, sleep, `random | wc -c` = 33,
`cwd /sd0; pwd` = `/sd0/p0/compat` + back, `leak 100`). Every one of these
runs from the PSRAM heap identity on silicon — the exact path esp-emu still
fails (upstream issue #110). Any diff here is an ABI regression per
`docs/ABI.md`, not a test to update.

## 4. G3 — every progtest suite + fault, both protect modes (THE gate)

Wi-Fi joined (L4 plan), `sysconf set net/ssh/server true`, a password set
(`system/password`), then from the host:

```
tools/bmds-suites root@bmds0
```

Expected: all 36 suites in the modes they run (`hostile`/`freerace` U-only),
all 20 fault kinds main-thread **and** thread variants, statuses per
`tools/bmds-suites` (`recurse`/`null`/`nullw`/`reserved`/`jump`/`dramexec`/
`iramwrite`/`textwrite`/`rodatawrite`/`top` = 139 U/M; `ill` 132; `ebreak`
133; `kernelram`/`periph` 139 U → 1 M; `csr`/`wfi` 132 U → 1 M; `kernelcall`
139 U → 3 M; `misaligned` 0; `bigframe`/`syscall`/`badsp` U-only) — and no
mode-difference lines, no resets (the tool reads uptime between suites), free
internal RAM/PSRAM within noise before/after each mode. `net`, `netfs`,
`rtnet` and `speech`/`decode` (Wi-Fi + codec on the bench) are exactly the
gates the fork QEMU could not cover — this is where they close.

No-network fallback: run at least `float mem umem files spawn signals threads
poll timers exec system sched` plus the fault kinds of §5 over the serial
console (same `progtest.elf` commands, `/tmp` work dir).

## 5. G4 — fault containment (quick, console)

```
/sd0/p0/compat/progtest.elf faults null
/sd0/p0/compat/progtest.elf faults ill        # and ebreak, top
```

Each: one `Segmentation fault` / `Illegal instruction` log line, the shell
survives, exit status 139/132/133 via `echo $?`, `uptime` keeps counting.
Then `sysconf set programs/protect false` and repeat — same containment in
M-mode (statuses per table above). Put `programs/protect true` back after.

## 6. G5 — push-and-run over serial (no reflash)

```
tools/bmds-run -p /dev/ttyUSB0 tests/compat/v1/hello.elf pushed-over-serial
```

Expected: prints the hello lines with those argv and returns 0; the program
went to `/tmp` and ran from there.

## 7. G6 — programs, scripts, applet links (card)

- `hello` found by name on `$PATH` (`bin/` links), and as `hello.elf`.
- `#!` script and plain `.sh` run by content.
- `busybox --list` = the 128-applet contract (L6), applet pipelines
  (`seq 1 10 | grep -v [2468] | wc -l` = 5; `awk` sum; `expr 6 '*' 7` = 42)
  — exec-window programs, the path the emulators proved end-to-end.

## 8. G7/G8 — carry-down regression sweep (one line each; full text in the named plan)

| Gate (layer) | Command | Expected | Plan |
|---|---|---|---|
| boot stages | boot log | all stages green incl. `usb` on silicon | L4 |
| Wi-Fi | `wifi` join + `ping 10.0.2.1`-equivalent on your AP | answers | L4 |
| SD | automount at boot | `/sd0/p0` there without `mount` | L4 |
| audio | `audio test`/`audio tone 440 3` | audible at the jack | L4 |
| display | `display compare` | passes on the panel | L5 |
| memory | `memtest` | 0 errors | L5 |
| IPC | `kill %+` trap demo | trap fires | L5 |
| export | `sz` + `bm-ymodem-get.py` | byte-exact | L5 |
| shell | L6's 18-item checklist | 18/18 | L6 |
| panel terminal | `win term` + real USB keyboard typing | echoed on panel | L6 |
| USB HID | keyboard + mouse on USB-A | typing + pointer, `usb` stats clean | L6 |

## 9. G9 — optional long soak on silicon

`tools/bmds-suites root@bmds0` twice back-to-back plus `bench run`
(kernel.syscall, programs.launch numbers within ±4 % of the values recorded
for the board) — no panic lines in `log show`, no reset, free memory stable.
The emulator soak (3.2 h, patched fork) already covers the long-loop path
virtually; this is the silicon confirmation.

## 10. What this run closes that emulators cannot

- heap-identity program execution + full corpus (esp-emu issue #110; our fork
  works around it with a machine-gated PMA quirk — silicon is the real gate),
- `net`/`netfs`/`rtnet` suites (fork has no Wi-Fi model),
- `speech`/`decode` on the bench codec,
- USB HID input into the panel terminal (no emulator model).

## 11. Evidence log + exit criteria

Per gate: exact command, full console output (paste or `log show` export),
timestamps. The layer closes when G1-G8 are all green on these bytes
(sha `bd926300…`), G9 optional. Anything red: keep the module state, capture
`log show` + `mem` + `version` + the failing gate verbatim, and file it
against this plan.
