# Kernel-services test guide — layer 5 (VFS, device model, input, logging, memory spaces, tasks/IPC, network, audio; display frame path) on the OSPTek ESP32-P4C5

Layer gate rule: a layer closes when the emulator ladders are green for the
exact bytes being carried to the bench. This layer runs on **both** emulators:
esp-emu 1.6.0 owns every service except the DSI frame path; the patched fork
QEMU (`qemu-src-bmds-p4`, branch `bmds-p4`) owns the display frame path.

Firmware under test: `~/port-devboard/firmware/bmds_layer5_emu.bin`
(BMDS 0.4.0+b33b0184, emulator variant: BMDS_HAS_PIE 0, usbHost.portCount 0).

## 1. esp-emu ladder — `run-guide5-espepu.sh` + `guide5-espepu.py`

Two instances (slave first): C5 v2.12.9 `--hosted bridge:slave` + `--net
user,net=10.0.2.0/24`; P4 host with `--sd sdcard.img,slot=0`, I2C models
(`0:0x45` bridge, `0:0x38` FT5x06 with a static-finger preset, `0:0x18` ES8311
chip-ID presets), `--i2s-wav tone5.wav`, `--uart-tcp 5555 --control-tcp 5557`.

Gates and results (this build's bytes, 2026-12-25):

- **VFS/device model**: `ls /`, `ls /dev` (clip0 dsp i2c-0 midi1 mixer0 …),
  `mount`, `df`, mkdir/echo/cat on /tmp, cp/cat across /sd0/p0, mv, **symlink +
  cat link**, `grep` in a file, `head -c 16 /dev/urandom`, rm — all echoed.
- **Logging**: `logger 5 l5gate layer-five-marker` round-trips through
  `log show`; boot log complete (FlashDisk format+mount, RomDisk 81 files,
  SD HC 67 MB fat32, /cfg -> /sd0/p0/cfg).
- **Memory spaces**: `mem`, `mem mark`, `mem new`, `memtest` (32 MB PSRAM
  window at 0x4a000000).
- **Tasks/IPC**: `tasks`, `ps`, `sleep 30 &`, `jobs -l`, `kill %+`.
  Trap found: the shell's job %1 is the auto-started **panel** app — `kill %1`
  takes WindowManager down and the shell goes silent mid-ladder; and a bare
  `wait` never returns (panel/welcome are permanent jobs). Kill the gate's own
  job only (`kill %+`).
- **Device model / input**: `i2c scan 0` answers `0x18 0x38 0x45` (UU where a
  driver holds the bus); FT5x06 modelled with a static finger.
- **Network**: `wifi connect myssid mypassword` -> `joined myssid … WPA3,
  signal -30 dBm`; `ping -c 3 10.0.2.1` 3/3; `ntp poll` -> `synced to
  pool.ntp.org`; `clock` -> `Source: ntp`.
- **Audio**: `audio start`, `audio tone 440 3`, `audio reg 0xfd` -> `83`
  (I2C round trip), `audio status` -> ES8311 `id 0x8311`, 48000 Hz, 603
  periods **0 late**. Tone on the I2S pads: `l5-audio-verify.py tone5.wav 440 3`
  -> non-silent 3.0 s (real), **440.0 Hz** = `AUDIO-GATE-OK`. Calibration:
  the model's LRCLK runs at MCLK/512 (BMDS shows `Measured: 24003.8 Hz`), so
  the WAV is stamped 24000 and file-time frequencies are HALF real; the WAV
  header is finalised only on a clean emulator exit (SIGTERM, ~15 s flush).
- **Display**: SKIPPED here by default (`BMDS_L5_DISPLAY=1` forces it). The
  model faults at `display test` and the resync flood then drowns every later
  gate's serial output — the fork ladder below is the display gate.
- **Counters**: `stats > /tmp/l5/stats.txt` writes and the `sz` YMODEM
  transfer now completes byte-exact (23,131/23,131 bytes; client facts: buffer-
  scan parser against interleaved console spam, ACK then 'C' after block 0,
  ACK **and 'C'** after EOT, batch end = empty-name block 0 — not a 0x00
  frame; the header packs 'size mtime mode' space-separated in one field).
  Host tool ported for the bench: `~/port-devboard/bm-ymodem-get.py`.

Known emulator noise (NOT firmware faults): `Scanout: underrun: resynced`,
`WindowManager: drawing the present failed` — the esp-emu DSI model can't
deliver frames for this scanout shape.

## 2. Fork QEMU display ladder — `run-guide5-gdb.sh` (authoritative display gate)

`-machine esp32p4` fork with BMDS_P4_RPI7=1 (0x45 sequencer + 0x38 FT5x06,
panel-id withheld), bridge capture via `BMDS_BRG_DUMP=frame.ppm
BMDS_BRG_W=800 BMDS_BRG_H=480 BMDS_BRG_BPP=2`. gdb attaches, the driver script
types `display start` … `display fill 0 0 800 480 FF0000`.

Result (fork commit fc810ee, 2026-12-25): `display fill` returns;
`display stats` shows 1 presents, block-interrupt worst 81K cycles (was
10.4M before the DMA2D stream-semantics fix), 0 underruns/stalls in the final
window, link 1 lane 480 Mbps frame-ack 0 errors; the capture PPM is 800x480
with **384000/384000 pixels exactly (248,0,0)** — full-frame red through
canvas -> DMA2D CSC -> scanout blocks -> DSI -> TC358762 ring. Verified
artifact: `~/port-devboard/fork_frame_red_verified.ppm`.

The two fork model fixes behind this are in `devplan/display.md` §"Emulator
frame path made real": TRM pixel enums, and RX-region stream semantics (one
RX desc consumes many single-row TX descs).

## 3. What remains for this layer

- Bench (silicon) confirmation of the same gates on the OSPTek module — the
  bench half of the gate rule; needs the board. Runbook:
  `osptek-p4c5-bench-test-plan-layer5.md` (same image bytes as build 4 —
  branch head differs from `86e34a9` in docs only).
- Firmware carry-down: flash `bmds_layer4_flash.bin` (pristine merge, sha256
  re-verified; never a copy that booted in an emulator — the guest writes
  back). The emulator variant must never reach silicon (PIE 0, no USB host).
