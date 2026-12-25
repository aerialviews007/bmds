# Bench test plan — layer 6 (shell, program loader, console) on the OSPTek ESP32-P4C5

Bench image: `bmds_layer4_flash.bin` (sha `1680163d…`) — layer 6 changed no
firmware code. Card image: `~/port-devboard/l6-sdcard.img` (rebuild recipe:
`dist/README.md` + `build-dist` + `sd0/p0/{bin/busybox,etc/dist/links.sh}` +
a `links.sh` run on the board once; compat corpus in `sd0/p0/compat/`).
Power the panel display for the console gates (MIPI adapter on J10 or the
HDMI path).

## Gate A — shell language on silicon (expect: all like the emulator, 18/18)

Run the `guide6-espepu.py` gate-A transcript verbatim on the uartConsole:
variables/expansion, `$(…)`/`$((…))`, if/while/for/case, functions,
multi-stage pipes, redirections, globs, `set -x`, `sh /sd0/p0/…` scripts,
`term size 80x24` → COLUMNS/LINES.

## Gate B/C — program loader on silicon (the emulator-partial rows)

- `rz` the compat corpus (`hello.elf cat.elf progtest.elf` + `data.txt`),
  run each with args, `>`/`|` combinations, exit codes (`status 7` → 7),
  Ctrl-C mid-run, `/tmp` variants. Expect: clean runs — THIS is where the
  emulators fault static-pie ELF at the PSRAM identity-mapped entry fetch,
  so the bench result is the gate for PIE-at-heap (upstream ships this
  corpus under tests/compat and gates programs on Olimex silicon, so green
  there is the expectation).
- BusyBox from the card: `busybox --list`, applets via `bin/` links
  (`seq|grep|wc`, awk, sed, tr, sort, expr) — already emulator-green,
  confirm on silicon.
- `push-and-run`: `bmdsboard.py send hello.elf` then execute; time it
  (YMODEM ~115 kbps on the bench UART is the real number).

## Gate D — consoles

- Serial console: gates A–C transcripts (done on both emulators; confirm).
- Panel text console: `display start; win start; win term` (or autoexec),
  then type ON the panel with a USB keyboard into the terminal window:
  `echo hi`, `date`, `ls /`. Expect: keystrokes → pty → shell, output drawn
  through the compositor. Keyboard-on-panel is emulator-untestable (no USB
  host model); the serial-driven `win type` variant already proved the
  panel→screen half on the fork.

## Notes

- If static-pie ELF faults on silicon too (`Segmentation fault at +0x0` at
  the entry, pc in 0x48xxxxxx), that is a NEW defect for this port — capture
  the register dump; upstream's same corpus runs on Olimex, so suspect
  boarddef/PSRAM config first.
- ESPFlash recovery only on this bench when the card slot is NOT in use
  (shared signals).
