# Bench test guide — Build 5 (layer 5: kernel services — VFS, device model, input, logging, memory spaces, tasks/IPC, network, audio, display frame path) on the OSPTek ESP32-P4C5

The follow-up to build 4 (`osptek-p4c5-bench-test-plan-layer4.md` — read that
first: flashing, console basics, the display-FPC continuity warning, and the
kit list all live there and are **not repeated here**). Build 4 proved the
drivers exist on silicon. This guide proves the **kernel services on top of
them**: the file system working as a system, memory spaces, tasks, logging,
the network stack end-to-end, the audio mixer, and the full display frame
path — plus a file export over the wire as evidence tooling.

**The firmware bytes are identical to build 4.** Branch
`port/osptek-p4c5-bmds-kernel` head (`d753a62`) differs from the build-4 commit
(`86e34a9`) only in `devplan/`/`docs/` — verified with
`git diff --stat 86e34a9..HEAD` excluding docs: empty. So this bench run uses
the **same image** and re-confirms it under a service-level ladder. If you
never flashed build 4, flash now:

## 0. Identity — check before you start

| Item | Value |
|---|---|
| Branch / commit | `port/osptek-p4c5-bmds-kernel` @ `d753a62` (firmware-identical to `86e34a9`) |
| Image file | `bmds_layer4_flash.bin` (complete 16 MB image, flashed at `0x0`) |
| sha256 | `1680163d094056bd03b40d6dcb02548e9ca698c5972d9a35651731542f67e65d` |

```
sha256sum bmds_layer4_flash.bin   # must match the value above
```

**Never flash `bmds_layer5_emu.bin`** — that is the emulator variant
(`BMDS_HAS_PIE 0`, `usbHost.portCount 0`); on silicon it would lose SIMD
paths and disable the USB host outright. And never flash any `.bin` that has
been booted in an emulator: the guest writes its boot records back into the
file (`boots` history, config). Only the pristine merge above.

Flash exactly like build 3/4 (§4 of that plan): J7 USB-C, S1 towards P4,

```
esptool --chip esp32p4 -p /dev/ttyUSB0 -b 460800 \
  --before default-reset --after hard-reset write-flash 0x0 bmds_layer4_flash.bin
```

---

## 1. What you need beyond build 4's kit

Nothing new on the board side — build 4's kit (display + jumpers, FAT32 SD
with `hello.txt`, speaker, antenna, USB keyboard/mouse) is exactly this
guide's kit. Optional for §9: a host PC running `python3` + `pyserial` for
the YMODEM evidence export (the console cable is already that link).

---

## 2. Gate order

```
Gate 1  Boot + identity + logging     (console only)
Gate 2  VFS + SD file operations      (SD card)
Gate 3  Memory spaces                 (console only)
Gate 4  Tasks / IPC / job control     (console only)
Gate 5  Device model + input          (display connected; touch/USB)
Gate 6  Network end-to-end            (antenna, your Wi-Fi)
Gate 7  Audio mixer path              (speaker)
Gate 8  Display frame path            (the FPC + jumpers — the big one)
Gate 9  Evidence export over YMODEM   (host PC, optional but recommended)
```

Run Gates 1–4 before touching any cable: they need nothing but power and the
console, and they catch a bad flash earliest.

---

## 3. Gate 1 — boot, identity, logging

Power up with the console open. The `bmds-…:/>` prompt must appear within a
few seconds of the boot log finishing. Then:

```
version
```

Expected: `0.4.0+86e34a9…-dirty`-style version naming this build (the emu
ladder captured `0.4.0+b33b0184-dirty`; yours names the merge commit — if it
names the **emu** build or looks older, reflash from §0).

```
logger 5 l5gate layer-five-marker
log show
```

Expected (captured): the marker echoes immediately and comes back from the
log buffer:
```
[    5.504] I root: 5 l5gate layer-five-marker
```
`log show` then replays boot + your line. Also check the boot log itself
contains the mount trio (captured):
```
I FlashDisk: /dev/flash0 mounted on /flash, 512 KB (formatted)
I RomDisk: /dev/rom0 mounted on /rom, 6904 KB, 81 files, tree version 1, …
I Storage: /dev/sd0/p0 mounted on /sd0/p0 (fat32)
```
The `Storage` line only appears with a FAT32 card seated in P1 — that is the
hand-off into Gate 2. No `E ` (error) lines at all in this window.

---

## 4. Gate 2 — VFS + SD file operations

All of this is a single ladder; every command must echo what the parenthetical
says. Captured on the emulator ladder against these bytes:

```
ls /            -> bin cfg dev etc flash home lib rom sd0 tmp var …
df              -> the /sd0/p0 row present (your card's sizes)
mkdir /tmp/l5
echo layer5 gate ok > /tmp/l5/note.txt
cat /tmp/l5/note.txt          -> prints the line back
cp /tmp/l5/note.txt /sd0/p0/l5-note.txt   -> SD WRITE (real media)
cat /sd0/p0/l5-note.txt       -> prints back from the card
mkdir /tmp/l5/sub
mv /tmp/l5/sub /tmp/l5/sub2
ln -s /tmp/l5/note.txt /tmp/l5/link.txt
cat /tmp/l5/link.txt          -> prints through the SYMLINK
grep layer5 /sd0/p0/l5-note.txt   -> matching line from the CARD
head -c 16 /dev/urandom       -> 16 bytes emitted (no error)
rm /sd0/p0/l5-note.txt
ls /sd0/p0                    -> note gone; BMDS's cfg/ home/ logs/ var/ remain
```

Pass = every arrow above holds, including the symlink (`ln -s` + `cat`
through it) and the grep **reading the file off the card** — that combination
is what "VFS over real block device" means at this layer. A FAT32 refusal
("not a block device" / "holds no FAT") = reformat the card ≤ 32 GB FAT32
(build 4 §6).

---

## 5. Gate 3 — memory spaces

```
mem
```

Expected (captured — your numbers differ; the SHAPE is the gate: all five
spaces listed, Psram ≈ 32 MB, `window` line, zero failures):
```
space            total       free   min_free    largest
Internal        482431     217719     155204     208896
InternalDma     482431     217719     155204     208896
Psram         33488608   28966688   28894020   28835840
PsramDma      33488608   28966688   28894020   28835840
Fast              7572       7192       7192       7168
window        33554432  used …; fell back 0/0; grown 0
history       …  failed 0; …
```
`Psram` total under ~30 MB or a `history` line with `failed N` = PSRAM not
healthy on this module — note it and continue; Gate 4's memtest localises it.

```
mem mark
mem new
```
Expected (captured): `mem: 973 blocks in use marked` then `mem: 0 new blocks,
0 bytes` (idle board).

```
memtest
```
Expected (captured — this is the silicon gate for the 32 MB PSRAM window):
```
memtest: 26112 KB of PSRAM in 1 blocks, 1 passes
pass 1:
  address  0 errors
  inverse  0 errors
  checker  0 errors
  random   0 errors
  dma      0 errors
memtest: 1 passes in 4 s, 0 errors
```
Any nonzero error count on real hardware is a real finding (the emulator
always passes — it is a model). Record the pass/block table.

---

## 6. Gate 4 — tasks, IPC, job control

```
tasks
ps
```
Both list the panel/welcome jobs and the shell (captured: `panel`,
`welcome --first-run` run from boot).

```
sleep 30 &
jobs -l
```
Expected (captured — the `[3]+` line naming the started sleep is the gate):
```
[1]  2 Running                 panel &
[2]- 3 Running                 welcome --first-run &
[3]+ 7 Running                 sleep 30 &
```

```
kill %+
jobs -l
```
Expected: the `[3]` sleep disappears; `[1]`/`[2]` **stay running**.

**Trap (learned in emulation, applies verbatim on silicon):** never `kill %1`
— job %1 is the **panel** app; killing it takes WindowManager down and the
shell goes silent mid-ladder (looks like an OS crash; it is you). Always
`kill %+` for the job you just started, and never use bare `wait` (it blocks
forever on the panel/welcome jobs).

---

## 7. Gate 5 — device model + input

With the display connected per build 4 §2/§8:

```
i2c scan 0
```
Expected (captured — note the **UU** entries: addresses held claimed by
drivers, which is the healthy state once the display/audio drivers are up):
```
10: … 18 …
30: … UU …          (0x38 touch — held by the touch driver)
40: … UU …          (0x45 display MCU — held by the panel driver)
```
Missing 0x18 = audio bus problem (build 4 §11); missing 0x38/0x45 = cable or
5 V/GND jumpers (build 4 §2).

Input on silicon (bench-only, both were emulator-capped):
- USB keyboard types at the prompt (build 4 §7 re-confirms enumeration).
- Finger on the panel moves the desktop pointer after `win start`.
- `mouse` events show in `usb stats` ticks.

---

## 8. Gate 6 — network end-to-end

Same commands as build 4 §4 (`wifi scan`, `wifi connect YourSSID YourPass`,
`wifi`, `ping -c 3 <router-ip>`, `clock`), but this layer additionally gates
the NTP/RTC path — after joining, expect from `clock`:
```
Source: ntp
```
with a real current date/time. The WPA3 join jitter (connect → disconnect →
re-join over ~10–60 s) is **normal** — captured on the emulator with the real
slave firmware; poll `wifi` before declaring failure. Ladder captured
`ping -c 3` 3/3 with 1–40 ms times, then `ntp poll` -> `synced to
pool.ntp.org`.

---

## 9. Gate 7 — audio mixer path

Build 4 §5 exactly (`audio start`, `audio tone 440 3` audible from J9,
`audio reg 0xfd` -> `83`, `audio reg 0xfe` -> `11`, `audio status`). Pass
criteria for THIS layer, on silicon:

- tone audible and clearly steady (that is the mixer + DMA running);
- `audio status`: `State: running at 48000 Hz` and a `Periods: …, N late`
  line — small N (>0) after minutes of desktop use is fine, **N growing fast
  while idle is a finding**;
- one silicon difference from the emulator: the `Measured: … Hz` calibration
  line reads ~48000 here. (The emulator's model drives LRCLK at MCLK/512, so
  its `Measured:` shows ~24000 and its WAV is half-rate — emulator-only
  artifact, do NOT expect it on the board.)

---

## 10. Gate 8 — the display frame path (the headline gate)

This is the one the fork-QEMU ladder made green at pixel level — tonight it
proved the whole chain canvas → DMA2D → scanout blocks → DSI → TC358762
produces **384000/384000 exact pixels** in a bridge capture — but the last
mile is your panel. Bench-only from here:

```
display
display test
win start
display compare
```

Expected: panel identifies (build 4 §8 captured block), test pattern visible,
desktop visible, pointer live, and **`display compare` reports a pass** —
that line is the most important output of this whole guide: it means every
pixel the compositor put up actually arrived and stayed on the glass.

Then check the frame-path counters while the desktop runs:

```
display stats
```

Expect presents counting up as the UI animates, and **zero** underruns/
stalls. On the emulator `Scanout: underrun: resynced` and
`WindowManager: drawing the present failed` are known model artifacts;
**on silicon with the display connected those lines must not appear** — if
they do, capture the full `display stats` block, that is a frame-path bug.

---

## 11. Gate 9 — evidence export over YMODEM (recommended)

Pull the live stats table off the board over the console wire itself. On the
host (console closed — this tool takes the port):

```
python3 bringup/osptek_p4c5/tools/bm-ymodem-get.py --serial /dev/ttyUSB0 \
  --get "mkdir /tmp/l5" "stats > /tmp/l5/stats.txt" "sz /tmp/l5/stats.txt" \
  -o bench_stats.txt
```

Expected: `receiving stats.txt (NNNNN bytes)...` then
`saved bench_stats.txt: NNNNN of NNNNN bytes` with the counts equal, and the
file opens as the familiar COUNTER/VALUE/RATE/HEALTH table. (Validated in
emulation against these bytes: 23,131/23,131 bytes byte-exact.)

Do **not** use `rz -y` from lrzsz: BMDS sz packs the header's
`size mtime mode` space-separated in one NUL field, which stock receivers
mis-parse. `bm-ymodem-get.py` implements BMDS sz's exact dialect (ACK+C after
the header, ACK+**C** after EOT — without that C the transfer stalls and sz
retransmits — and the batch end is an empty-name block 0, not a 0x00 frame).
Console log spam (scanout lines etc.) is tolerated by design: the client is a
stream scanner, not a fixed-read reader.

---

## 12. Pass summary

| Gate | Pass = |
|---|---|
| 1 Boot/logging | version names this build; marker round-trips; boot log clean, mounts listed |
| 2 VFS+SD | full ladder echoes, incl. symlink + grep off the card |
| 3 Memory | five spaces + ~32 MB Psram; `memtest` 0 errors |
| 4 Tasks/IPC | jobs list, `kill %+` removes only the started job; panel stays |
| 5 Device model | scan shows 0x18 + UU 0x38/0x45; finger/keyboard drive input |
| 6 Network | joined + ping 3/3 + `clock` Source: ntp with real time |
| 7 Audio | tone audible, chip ID 83/11, status running, Measured ≈ 48000 |
| 8 Display | test pattern, desktop, pointer, **`display compare` passes**, stats 0 underruns |
| 9 Export | YMODEM file lands byte-exact (counts equal) |

All nine green = layer 5 (kernel services) verified on silicon; combined with
build 4's driver gates, the whole software stack of this branch is proven on
the OSPTek module.

---

## 13. What was and was NOT emulated (evidence honesty)

Emulator-green for these exact bytes (2026-12-25): the entire console ladder
of Gates 1–7 ran end-to-end on esp-emu 1.6.0 (modelled C5 2.12.9, SD card,
I2C models, I2S WAV capture — 440.0 Hz verified after rate calibration), the
YMODEM export landed byte-exact (23,131/23,131), and Gate 8's frame path was
proven at pixel level on the patched fork QEMU (full-frame red,
384000/384000 px in a TC358762 bridge capture; artifact
`~/port-devboard/fork_frame_red_verified.ppm`). Bench-only: real media
endurance, PSRAM/flash silicon behavior (`memtest` on real chips), audible
sound, visible pixels, touch coordinates, USB device enumeration,
`display compare` on the actual panel, Wi-Fi against real APs. Transcripts:
`~/port-devboard/guide5_espepu_out.log` (ladder), `guide5_ymodem_probe_out.log`
(transfer). Host tool: `bringup/osptek_p4c5/tools/bm-ymodem-get.py` (this repo; same logic socket-validated on the emulator: 23,129/23,129 bytes byte-exact, 2026-12-25).

Record bench evidence the same way as builds 3–4: `script -c "picocom -b
115200 /dev/ttyUSB0" bench5.log`, plus the `bench_stats.txt` and a photo of
the panel showing the test pattern.

---

## 14. Troubleshooting (layer-5 additions; build 4 §11 still applies)

| Symptom | Likely cause / fix |
|---|---|
| Shell goes silent mid-ladder | You killed job %1 (the panel). Reflash not needed: reboot; use `kill %+` only. |
| `memtest` errors | Real PSRAM fault on this module — record block table, run again warm/cold; try §5's `mem` numbers for which region. |
| `ln -s`/`grep`/`head` "not found" | Wrong image (older merge) — check `version` against §0. |
| `clock` shows epoch-ish date after join | NTP blocked by your network (UDP 123) — `ntp poll` to see the error line. |
| YMODEM stalls mid-file, sz retries then aborts | Client that doesn't ACK+C after EOT (use `bm-ymodem-get.py`); or another program held the port. |
| `display compare` fails pixels but pattern looks right | Frame-path integrity bug — capture `display stats` + full console log; do NOT reseat and re-run first (preserve the failure). |
| Underrun/stall lines with panel connected | Real frame-path problem (emulator excuse doesn't apply) — capture `display stats` immediately. |
