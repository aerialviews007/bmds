# Shell/loader/console test guide — layer 6 (shell language, program loader + BusyBox, panel text console) on the OSPTek ESP32-P4C5

Layer gate rule: a layer closes when the emulator ladders are green for the
exact bytes being carried to the bench. Layer 6 rides the **same firmware
bytes as build 5** (`port/osptek-p4c5-bmds-kernel` @ 77af87c lineage): no
firmware code changed for these gates, so the bench image stays
`bmds_layer4_flash.bin` (sha `1680163d…`) until a real defect demands a
build 6. What layer 6 exercises is everything above the kernel services: the
shell language, running real programs, and the console on the panel.

Two emulator variants carry the ladder (never at the same time — the runners
pkill each other's emulator):

| Variant | Image | Why |
|---|---|---|
| esp-emu, serial-only | `~/port-devboard/bmds/build-l6-emu/merged_flash_l6.bin` (sha `f8193bce…`) | scratch build: PIE 0, `portCount 0`, `.display` block compiled out (the esp-emu DSI model's underrun storm starves the serial console once scanout runs) |
| fork QEMU, desktop | `build-l6-forkemu/merged_flash_l6fork.bin` (sha `b4ea5a76…`) | PIE 0 + `portCount 0` + the **glyph** PIE macro (`BMDS_GLYPHS_PIE`, glyphrenderer.cpp) off — without that the fork panics MCAUSE=2 on `esp.vld.128.ip` the first time a terminal window draws |

Both are scratch images, never flash them. The scratch source patches
(simd.h, glyphrenderer.cpp, boarddef.h, and in the fork variant one
`add_compile_options` line) are reverted after each merge.

## 1. esp-emu ladder — `run-guide6-espepu.sh` + `guide6-espepu.py`

Single P4 instance (no hosted slave: layer 6 needs no Wi-Fi): `--sd
sdcard.img,slot=0`, bridge/codec I2C models, `--uart-tcp 5555 --control-tcp
5557`. The client is `bmdssock.py` — the repo's own `tools/bmdsboard.py`
(marker-bracketed commands + YMODEM) over the UART socket: the OSPTek
uartConsole prints bare LF, so marker matching must not require CRLF.

Results (f8193bce bytes, 2026-12-25):

- **Gate A — shell language: 18/18.** variables/expansion, `$(…)`/`$((…))`,
  if/while/for/case, functions, multi-stage pipelines, `>`/`>>`/`<`/`2>`,
  globbing, `~`, `set -x` trace, `sh file` scripts, `term size 80x24` →
  `COLUMNS`/`LINES`.
- **Gate B/C — ELF loader: see the emulator gap section** (programs fault at
  the entry jump on esp-emu).
- **Gate D — BusyBox distribution: green over serial.** `build-dist` recipe
  (1.37.0-r4): 1.2 MB `bin/busybox` YMODEM'd to `/sd0/p0/bin`,
  `etc/dist/links.sh` re-created 127 applet links on the card; `busybox
  --list` counts 128; applet runs through their links: `seq|grep -v|wc` = 5,
  `awk` sum 15, `sed`, `tr`, `sort|tr`, `expr 6 '*' 7` = 42; `uname -a`
  reports `BMDS … ABI 1 riscv32`.

## 2. Fork QEMU panel text console — `run-guide6-forkterm.sh` + `guide6-forkterm.py`

BMDS boots minimal by design (`windows.md` §6): the ladder runs `display
start`, `win start`, `win term` — the same trio a card's `autoexec.sh`
carries. The on-panel terminal is `/bin/terminal` (its own pty + `/bin/sh
-i`); input is driven from the serial console with `win type 1 '…\n'`.
Bridge captures (`BMDS_BRG_DUMP`, every third vsync) before/after:

```
Win 1: Terminal (focus), 800x472   (+ the auto-raised Keyboard window)
win stats: 9 rounds, 393 DMA calls, 90 2D-DMA jobs, 0 errors
```

captured 800x480 PPM after typing shows, vision-checked:

```
:/> echo PANEL-L6-9481
PANEL-L6-9481
:/> date
date: the clock is not set
Sat Nov  5 06:15:16 UTC 1955
:/> ls /
apps/  bin/  cfg/  dev/  etc/  flash/  rom/  share/  tmp/  trash/
```

Artifacts: `~/port-devboard/l6_pre.ppm`, `l6_post.ppm`,
`l6_term_full.png` (pixel diff bbox + crop, 90,740 sampled px changed).

**Panel console: emulator-GREEN** (serial → pty → shell → screen model →
compositor/DMA2D → DSI → TC358762 model → PPM). Keyboard input on the panel
itself (a real HID keyboard typing into the focused window) stays bench:
esp-emu/fork model no USB host.

## 3. Program execution on emulators — the finding

Both emulators agree, byte for byte: a static-pie ET_DYN program mapped
identity-style into the PSRAM heap (`/tmp/*.elf`, entry pc = 0x48xxxxxx)
faults on the **instruction fetch at the entry** — `jalr s2` in
`programMain` (loader.cpp ~613), fault address == pc, SIGSEGV class.
`programs/protect off` does not change it (M-mode direct entry faults the
same), and the program binaries contain no PIE instructions. Meanwhile ELF
programs linked into the dedicated 0x5xxxxxxx exec window (BusyBox) run
**green** on both emulators — so the loader, relocations, syscall ABI, and
applet runs are emulator-proven; only PSRAM-identity execute is missing.
Upstream gates the same corpus on Olimex silicon, where PSRAM fetch is
allowed (`ext_mem_layout.c`: IBUS1|DBUS1|MMU_MEM_CAP_EXEC). Verdict: loader
gate **emulator-partial / silicon-for-PIE-at-heap**; filed upstream at
espressif/esp-emulator issue #110 (https://github.com/espressif/esp-emulator/issues/110).

## 4. What remains for this layer

- Bench (silicon): shell language spot checks, ELF programs from the card +
  push-and-run, BusyBox applets, and the panel terminal with a real USB
  keyboard — the bench runbook `osptek-p4c5-bench-test-plan-layer6.md`.
- Upstream: esp-emu PSRAM-execute finding (issue link filled above when
  filed).
