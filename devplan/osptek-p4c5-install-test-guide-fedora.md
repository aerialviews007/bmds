<!-- Install & test guide: BMDS on the OSPTek ESP32-P4C5, Fedora Linux host, blank board.
     Companion to osptek-p4c5-bench-test-plan-layer*.md (gate ladders per build). -->

# BMDS on the OSPTek ESP32-P4C5 — install & test guide

**Host:** Fedora Linux (tested against Fedora's current kernel; commands are dnf-based).
**Board:** OSPTek ESP32-P4C5 dev board (module + carrier), assumed **completely blank — no firmware on the P4**.
**Firmware source:** `board/osptek-esp32p4c5` branch of `aerialviews007/bmds` (the upstream-facing board port; tip `8cedcd8` at time of writing). No official release build exists for this board yet — you build it yourself.
**Everything marked (captured) below is a real transcript from the bench/emulator runbooks in `devplan/osptek-p4c5-bench-test-plan-layer*.md`; (bench-only) marks steps no emulator covers; (unverified) marks steps not yet done on our bench.**

---

## 0. Kit

| Item | Notes |
|---|---|
| OSPTek ESP32-P4C5 board | 16 MB flash, 32 MB PSRAM, ESP32-C5 coprocessor on the module |
| USB-C cable, **data** cable | connector **J7** — console AND flashing go through it (CH343P bridge) |
| IPEX antenna on the module's `LAN_OUT` socket | no antenna = weak/no Wi-Fi scan results |
| microSD card, FAT32, ≤32 GB | slot **P1**; put a `hello.txt` on it as a probe |
| Small speaker, MX1.25 (JST) plug | connector **J9** |
| USB keyboard + mouse | the carrier's USB-A port |
| Optional display gate: Raspberry Pi 7" Touch Display (TC358762) + 15P FPC + 2 jumper wires | rear **J6**; 5V from **J4 pin 2 (VIN_5V)**, GND from **J4 pin 6** |
| (No extra hardware for the C5 step) | §4 puts BMDS's own esp-hosted 3.1.0 on the C5 with the same J7 cable; OSPTek's factory image is only needed for recovery (§10.1) |

---

## 1. Fedora host setup (nothing installed yet)

### 1.1 Base packages

```bash
sudo dnf install git git-lfs python3 which cmake ninja-build patch
sudo dnf groupinstall "@Development Tools"     # optional: host unit tests only
```

`git-lfs` is required — repo assets (PNGs etc.) are LFS-tracked and a build fails with
"isn't a PNG (an LFS pointer?)" without it. `cmake`/`ninja-build` are needed explicitly:
if they're missing, `idf.py` dies at step one with `"cmake" must be available on the
PATH` — don't rely on IDF's `install.sh` to have pulled them. `patch` too: the ROM dist
step (`bmds-dist`, devplan/distribution.md) runs `patch -p1` mid-build and dies with
`FileNotFoundError: ... 'patch'` without it.

### 1.2 Serial port access (CH343P on J7)

The CH343P is a **CDC-ACM** device — the kernel's stock `cdc-acm` driver binds it and it
shows up as **`/dev/ttyACM0`** (NOT `/dev/ttyUSB*`; there is no in-tree `ch343` driver,
the vendor `ch343ser_linux` module is optional and only for GPIO/extra features). No
driver install needed on Fedora.

Give your user access to the port:

```bash
sudo usermod -aG dialout $USER    # then log out and back in
```

Plug J7 in and find the port:

```bash
ls /dev/ttyACM*                   # a new ACM entry appears
ls /dev/serial/by-id/             # stable name: usb-1a86_USB_Single_Serial_...-if00
lsusb | grep 1a86                 # "QinHeng Electronics USB Single Serial" (1a86:55d3)
```

Plug/unplug and diff `ls /dev/ttyACM*` if unsure which ACM number it is. Kernel log lines
(if any) come from `cdc_acm`, not `ch343`: `journalctl -k | grep -i acm`. If the port
works erratically, ModemManager may be probing it — ignore it:
`echo -e 'SUBSYSTEM=="tty", ATTRS{idVendor}=="1a86", ATTRS{idProduct}=="55d3", ENV{ID_MM_DEVICE_IGNORE}="1"' | sudo tee /etc/udev/rules.d/99-ch343.rules && sudo udevadm control --reload`.

### 1.3 ESP-IDF (pinned — the repo is developed against this exact commit)

```bash
mkdir -p ~/esp
git clone https://github.com/espressif/esp-idf.git ~/esp/esp-idf
git -C ~/esp/esp-idf checkout 827cc6229fb01c6ecf6362b4840ef27d62d2138e
git -C ~/esp/esp-idf submodule update --init --recursive
~/esp/esp-idf/install.sh esp32p4          # pulls toolchain (GCC 16.1) + python venv, uses dnf deps
```

In **every** shell you build or flash from:

```bash
. ~/esp/esp-idf/export.sh
```

(`esptool`, `idf.py`, `miniterm` all live in that venv — nothing else to install.)

---

## 2. Get BMDS

```bash
git clone https://github.com/aerialviews007/bmds.git
cd bmds
git checkout board/osptek-esp32p4c5
git lfs install
git lfs pull
```

---

## 3. Build (recovery FIRST — the main image embeds its path)

From the repo root, with IDF exported:

```bash
# 1) recovery firmware (its own IDF project) — must exist before the main build/flash
idf.py -B build-recovery-osptek_esp32p4c5 -C recovery -DBMDS_BOARD=osptek_esp32p4c5 set-target esp32p4
idf.py -B build-recovery-osptek_esp32p4c5 -C recovery build     # keep -C recovery on the build too

# 2) main firmware
idf.py -B build-osptek_esp32p4c5 -DBMDS_BOARD=osptek_esp32p4c5 set-target esp32p4
idf.py -B build-osptek_esp32p4c5 build

# optional: signed update package for later OTA updates (a <board>-named .bmup in the build dir)
idf.py -B build-osptek_esp32p4c5 update
```

The board's own `sdkconfig.defaults` now pins `CONFIG_ESP32P4_SELECTS_REV_LESS_V3=n`
(the bench module is v3.2 silicon — see §8's watchdog-loop row). If a checkout predates
that commit, layer that line in via a defaults file and reconfigure; never `--force`
the pre-v3 bootloader onto v3 silicon.

Pitfalls worth knowing (all cost someone a build cycle):
- A build dir remembers its project — never reuse one across root/`recovery/`; `rm -rf` and reconfigure.
- Never hand-edit the generated `sdkconfig`; board config lives in layered `sdkconfig.defaults` files and manual edits get re-applied over.
- If a `bmds-dist` configure failed earlier: `rm -rf build-osptek_esp32p4c5/rom/dist` and retry.

---

## 4. Flash the ESP32-C5 coprocessor FIRST — BMDS's own esp-hosted 3.1.0 (required)

Do this **before** touching the P4. A stock module ships factory esp-hosted **2.12.9**;
BMDS is built against **3.1.0** and posts a once-per-boot `Wi-Fi firmware 2.12.9 isn't
the 3.1.0 this BMDS expects` notice on the old one. Installing BMDS's own slave image up
front makes the first boot clean. The C5 has its own 4 MB flash — the P4's images never
touch it, and vice versa.

From the repo root, IDF exported (§1.3):

```bash
idf.py -B build-c5 -C coprocessor/esp32c5 set-target esp32c5 build
```

(If that dies with `Called idf_component_register from a non-component directory`, your
checkout predates fix `820b101` — pull the branch. The coprocessor project is only built
by `update`, so plain builds never hit it.)

Merge the project's pieces (offsets from `build-c5/flash_args`) into one image:

```bash
cd build-c5
python -m esptool --chip esp32c5 merge_bin --output c5_esp-hosted_3.1.0_merged_0x0.bin \
  --flash-mode dio --flash-size 4MB --flash-freq 80m \
  0x2000 bootloader/bootloader.bin 0x8000 partition_table/partition-table.bin \
  0xd000 ota_data_initial.bin 0x10000 coprocessor.bin --fill-flash-size 4MB
cd ..
```

Flash it (same J7 cable, but the board's slide switch **S1 down = C5**, up = P4):

```bash
esptool --chip esp32c5 -p /dev/ttyACM0 -b 460800 \
  --before default-reset --after hard-reset \
  write_flash 0x0 build-c5/c5_esp-hosted_3.1.0_merged_0x0.bin
```

Then set **S1 back up to P4** and continue to §5. `--chip esp32c5` is your safety catch:
esptool refuses if the P4 answers instead — the merged image goes at `0x0`, never
`0x10000`, and this image must **never** go on the P4.

Evidence (bench, 2026-12-27): the image builds against the pinned IDF and this exact
procedure was run on a real module — `chip_id` answered as ESP32-C5 with 4 MB flash, the
four `@flash_args` regions wrote and verified, and BMDS's Wi-Fi gate passed on the new
slave image afterward. (Reference merged-image sha256 from our build:
`30be238ec975ab844fdc8624e57355240fc83d98fa77e801af502b6ae4ad05d9` — rebuilds may differ
byte-wise; hash what you flash.) If this step ever goes wrong, §10.1 restores the factory
image.

**Multi-OS compatibility (this image is not BMDS-only):** the C5 hangs off the P4's
SDMMC slot 1 inside the module, so "another OS" means another host driver on the P4.
esp-hosted 3.x coprocessors advertise their SDIO datapath at boot (per-direction mode +
buffer caps, TLV `EH_PRIV_SDIO_BUF_CONFIG`) and 3.x hosts adapt to what the CP declares —
this build pins **packet mode** (one frame per transfer, the mode legacy hosts also
require), which adaptive hosts handle. Protocol generation is the real gate: this is an
RPC v2 coprocessor, so ESP-IDF `esp_wifi_remote` + esp_hosted 2.12.x–3.x hosts can use it
as-is; RPC v1 (fg 1.x) hosts need a different CP personality. One feature caveat: this
image is **Wi-Fi-only** (BT and the Ethernet bridge are compiled out) — an OS wanting
those builds its own coprocessor image from `coprocessor/esp32c5` with those options on.
Optional acceptance gate **(bench-only, unverified here)**: run an ESP-IDF
`esp_wifi_remote` scan example on the P4 against this C5 image and expect normal scan
results — that proves the multi-OS claim end-to-end.

## 5. Flash the ESP32-P4 (blank board)

### 5.1 Board setup

- Cable on **J7** (the Type-C next to the DBG labels) to the Fedora PC.
- Switch **S1 towards P4**.
- A blank flash just sits in the ROM download loop — that's the state you *want*; no BOOT button needed unless auto-reset fails (§8).

Confirm the link:

```bash
esptool --chip esp32p4 -p /dev/ttyACM0 chip_id
```

Expected: `Connecting....` then ESP32-P4 revision + a MAC-based chip id.

### 5.2 Flash everything (bootloader + partitions + app + recovery + rom)

From the build dir — `@flash_args` (generated next to it) places all six regions
(0x2000 bootloader, 0x8000 partition table, 0x10000 bmds.bin, 0x410000 recovery, 0x570000 ota_data, 0x600000 rom)
at the pinned speed:

```bash
cd build-osptek_esp32p4c5
esptool --chip esp32p4 -p /dev/ttyACM0 -b 460800 \
  --before default-reset --after hard-reset write-flash @flash_args
cd ..
```

(Don't use `idf.py flash` for this board: its defaults hung at "Uploading stub flasher..."
on the bench; the explicit esptool command is what works.)

Single-image alternative (useful to keep a `read_flash 0x0 0x1000000` backup later):

```bash
cd build-osptek_esp32p4c5
python -m esptool --chip esp32p4 merge_bin --output merged_flash.bin \
  --flash-mode dio --flash-size 16MB --flash-freq 80m \
  0x2000 bootloader/bootloader.bin 0x8000 partition_table/partition-table.bin \
  0x10000 bmds.bin 0x410000 ../build-recovery-osptek_esp32p4c5/bmds_recovery.bin \
  0x570000 ota_data_initial.bin 0x600000 rom/rom.bin --fill-flash-size 16MB
cd ..
esptool --chip esp32p4 -p /dev/ttyACM0 -b 460800 \
  --before default-reset --after hard-reset write_flash 0x0 build-osptek_esp32p4c5/merged_flash.bin
```

**Integrity habit:** `sha256sum` the file you flash and record it. Never flash a `.bin`
that was ever *booted in an emulator* — the guest writes boot records back into the file.

### 5.3 First boot / console

Same CH343 link, 115200 8N1:

```bash
idf.py -B build-osptek_esp32p4c5 -p /dev/ttyACM0 monitor    # exit Ctrl-]
# or, plain:  python -m serial.tools.miniterm /dev/ttyACM0 115200
```

Expected: two-stage bootloader banner (16MB flash, 32MB PSRAM lines), then BMDS stage
lines, then the prompt:

```
bmds-…:/>
```

There is **no USB-Serial/JTAG console on this board** — J8's Type-C is the OTG port, not
the console. The console is always J7's UART.

---

## 6. Test gates (cheapest failure first)

Run them in this order; each is independent. Expected outputs marked (captured) are real
transcripts — your SSIDs, IPs, MACs and the commit hash in `version` will differ.

### Gate 0 — identity & log hygiene (console only)

```
version
log show
```

Expected (captured, hash follows your build): `BMDS 0.4.0+<commit> … ABI 1 riscv32`.
`log show` clean; no failing stage lines (on silicon every stage should pass).

### Gate 1 — Wi-Fi through the built-in C5 (antenna on!)

The C5 firmware was installed in **§4** (BMDS's esp-hosted 3.1.0) — the Wi-Fi chain should
come up with nothing further to flash. (It also runs the stock factory 2.12.9 — BMDS
speaks that protocol too, bench-verified — but that leaves the mismatch notice.)

```
wifi scan
```

Expected (captured): a `network / access point / ch / dBm / security` table.

```
wifi connect YourSSID YourPassword
```

Then **wait** — WPA3 joins take tens of seconds and the coprocessor retries visibly
(`… not back after 3 tries: looking for a saved network` then `joined …`) — that jitter is normal. Poll with:

```
wifi
```

Expected: `wlan0: enabled, coprocessor up, firmware 3.1.0 … joined <ssid> … signal … dBm` —
3.1.0 because §4 already put BMDS's own image on the C5. (The original emulator capture
shows `firmware 2.12.9` — the factory image; every other line is identical, and the board
behaves the same on it, with the once-per-boot mismatch notice.) Then:

```
ping -c 3 <your-router-ip>
clock
```

Expected (captured): 3/3 replies, 0% loss; `clock` shows real UTC (NTP ran on link-up).

### Gate 2 — audio (ES8311 → NS4150B amp → J9) — PARKED on this bench

No MX1.25 speaker available; also planned mod: an external I2S DAC with a headphone jack
tapped off the same I2S0 bus (MCLK 13 / BCLK 12 / WS 10 / DOUT 9 — a config-free PCM5102A
listens to the same stream, no BMDS change; the built-in ES8311 chain has no headphone
output). A truly independent second audio device would need new BMDS work: one output
device is modelled (I2S0), and I2S1 is already the capture controller. Until then:

```
audio start
audio tone 440 3
```

Expected: an audible 440 Hz tone **(bench-only** — but the same command was recorded at
the codec's I2S pads at 440.0 Hz on the emulator, captured). Codec ID over I2C (captured):

```
audio reg 0xfd     ->  0xfd: 0x83
audio reg 0xfe     ->  0xfe: 0x11
audio status       ->  Device: dsp0, ES8311 on i2c0 at 0x18, id 0x8311, version 0x10
                       State: running at 48000 Hz … (full block clean)
```

### Gate 3 — microSD

FAT32 card with `hello.txt` in slot P1. BMDS **auto-mounts** the first partition at `/sd0/p0` — never mount by hand.

```
df                       # /dev/sd0p0 row present (captured)
ls /sd0/p0               # your hello.txt (+ cfg/ home/ logs/ var/ after first use)
cat /sd0/p0/hello.txt    # content prints (captured)
```

No `/sd0/p0`? FAT32 only, ≤32 GB safest, reseat the card.

### Gate 4 — USB host (keyboard, then mouse) — bench-only

Plug a keyboard into the USB-A port at runtime: within ~2 s a `USB: 1: vvvv:pppp, full speed`
line prints and typing works at the shell. Mouse → `mouse, N buttons, a wheel` line.

```
usb stats                # hid_reports ticks; rearm_failures/unhandled_halts/unhandled_hcint stay 0
```

### Gate 5 — display + touch (Raspberry Pi 7" on rear J6)

**Warning first:** OSPTek doesn't document J6's exact FPC pin order (flagged unconfirmed
in `docs/boards/osptek-esp32p4c5.md`). Before powering with the panel attached, do a
multimeter continuity check from J6 to the cable — a reversed cable kills panels.
Jumper display 5V → J4 pin 2, GND → J4 pin 6, then power up.

```
display scan
```

Expected (captured on the modelled bus — expect at least these three on real hardware):
`i2c0: 0x18 0x38 0x45` — codec, panel touch, panel's power-sequencer MCU.
Missing `0x45` = cable/jumper problem.

```
display
```

Expected (captured): `Panel: TC358762, 800x480 … Mode: 800x480 at 45.023 Hz, 20.000 MHz … Backlight: 80% … on`.

```
display test             # bench-only: test pattern visible on the panel
win start                # bench-only: desktop; touch follows finger (poll — no INT line on this FPC)
display compare          # bench-only: the single most important line — full frame integrity, all pixels match
```

Desktop at boot comes from `/cfg/autoexec.sh` (`display start; win start; panel &`);
a card's `autoexec.sh` overrides it.

### Pass summary

| Gate | Pass = |
|---|---|
| 0 version/log | version prints, `log show` clean |
| 1 Wi-Fi | `wifi` joined, ping 0% loss, `clock` real time |
| 2 Audio (parked: no speaker; external-DAC mod planned) | codec ID 0x83/0x11, status running (audible tone deferred) |
| 3 SD | listed, `hello.txt` prints |
| 4 USB | keyboard types, mouse enumerates, stats clean |
| 5 Display | identifies, pattern visible, desktop+touch live, `display compare` passes |

---

## 7. Updating later (no re-flashing)

Build produces a signed `.bmup` (dev key). Over Wi-Fi:

```bash
tools/bmds-update root@bmds0 build-osptek_esp32p4c5/<board>.bmup          # install
tools/bmds-update --check root@bmds0 build-osptek_esp32p4c5/<board>.bmup  # check only
```

`reboot recovery` at the shell runs the recovery firmware from `ota_1`; plain `reboot` returns.

---

## 8. Troubleshooting

| Symptom | Cause / fix |
|---|---|
| No new `/dev/ttyACM*` on plug | data-less cable; check `lsusb \| grep 1a86` — should list `1a86:55d3 USB Single Serial` (cdc-acm binds it; there is no ch343 kernel driver) |
| Permission denied on port | not re-logged-in after `usermod -aG dialout` |
| `esptool` can't connect / `Connecting....` forever | S1 not towards P4; force download: hold **BOOT** (GPIO35) while power-cycling, release after banner |
| Boot loops, partial writes | USB link flaky — drop `-b 460800` to default; reflash full image |
| Flash refuses: `bootloader.bin` "requires chip revision v0.1–v1.0, connected chip v3.x" — or — it flashes but only a `CHIP_WDT_RESET` loop follows, with silence after `entry` (no 2nd-stage banner) | the module is v3 silicon and the checkout predates the board-default fix (`SELECTS_REV_LESS_V3=n` in the board defaults). `rm -rf build-recovery-osptek_esp32p4c5 build-osptek_esp32p4c5`, reconfigure from the updated branch, gate with `grep SELECTS_REV build-*/sdkconfig` (must say "is not set"), reflash. Don't `--force` |
| Wi-Fi scan empty | antenna (IPEX on `LAN_OUT`) missing; move closer to AP; WPA3 join is slow — re-check `wifi` before declaring failure |
| Wi-Fi never comes up at all | C5 slave image blank/foreign — see §10.1; if you skipped §4 the C5 still runs factory 2.12.9 (works, with the notice) |
| `display compare` fails / no pixels | FPC orientation, 5V/GND jumpers, one DSI connector at a time (front FPC shares the lanes) |
| `display off` says "in use by the desktop" | the desktop is running; expected, don't fight it |
| Card never mounts | FAT32 only, ≤32 GB; emulator-built SD images need `BPB_RootClus=2` and ≥65525 clusters |
| Need factory OSPTek firmware back | `github.com/osptek/devboard-esp32p4c5_module` → `firmware/` + user guide |

## 9. Evidence honesty (what's proven where)

- **Emulator-captured (esp-emu 1.6.0, modelled C5/SD/panel/touch/codec) for these bytes:** boot to shell, Wi-Fi chain through DHCP+NTP+ping, SD mount/read, codec ID + 440 Hz tone at the I2S pads, panel+touch identification, shell language 18/18, BusyBox, YMODEM, jobs.
- **Bench-only (the emulator ceiling):** visible pixels / DSI frame delivery (`display test`, `display compare`), touch coordinates, audible sound, USB device enumeration, PIE-at-PSRAM ELF runs (silicon-only rows).
- **Bench-verified earlier for this board:** C5 SDIO link (CLK18/CMD19/D0-3 14-17, chip 0x17) against factory esp-hosted 2.12.9.
- **Bench-verified 2026-12-27 (user board):** §4 end-to-end on real hardware — C5 serial-flashed to BMDS's esp-hosted 3.1.0 (`@flash_args`, all regions verified) and **Wi-Fi came up under BMDS on it**. The earlier emulator gates ran the factory 2.12.9; the 3.1.0 path no longer needs an asterisk.

## 10. C5 firmware: recovery and re-install

§4 already put BMDS's esp-hosted **3.1.0** on the C5; this section is the fallback and
re-install path. A stock module ships factory **v2.12.9**, which BMDS's host also speaks
(bench-verified) — skipping §4 is possible but posts a once-per-boot mismatch notice.
The C5 has its own flash (~4 MB, in-package) — the P4's 16 MB image (§5) never touches it.

The board's slide switch **S1** selects which SoC the J7 debug port (CH343P, DTR/RTS
auto-mux through U10/Q1) flashes: **up = ESP32-P4, down = ESP32-C5** (OSPTek README_EN).

### 10.1 Recovery: restore the factory C5 image over serial

From OSPTek's hardware repo (this is their official procedure, quoted):

```bash
git clone https://github.com/osptek/devboard-esp32p4c5_module
cd devboard-esp32p4c5_module
```

Factory image (`ESP32-C5_ESP-Hosted_v2.12.9_merged_0x0.bin`,
sha256 `a9b2eaec9428ba37fc4aec23f16908462215eecef230e61ffab8b44f81c39a73`):

1. Set the slide switch **down to C5**.
2. Keep J7 (the debug Type-C, CH343P) connected to the PC.
3. Flash the merged image at `0x0`:

   ```bash
   esptool --chip esp32c5 -p /dev/ttyACM0 -b 460800 \
     write_flash 0x0 firmware/ESP32-C5_ESP-Hosted_v2.12.9_merged_0x0.bin
   ```

4. Set the switch **back up to P4**.

OSPTek's own warnings, verbatim: flash it **to the C5 only — never to the P4**; the merged
image goes at **`0x0`**, not the app offset `0x10000`. `--chip esp32c5` also guards this:
esptool refuses if the chip on the other side of the switch answers.
**(unverified on our bench — we never had to re-flash the C5; commands are OSPTek's.)**

### 10.2 Re-install BMDS's C5 firmware over SDIO (after §10.1, or from an update)

After a §10.1 factory restore (or any future BMDS update that bumps the slave), BMDS
re-installs its own image **over SDIO — no serial, no switch**. The signed `.bmup`
(`idf.py -B build-osptek_esp32p4c5 update`, §3) carries the coprocessor image as a
section (devplan/update.md §22). Install it from the board:

- Automatic: a normal `tools/bmds-update` install writes it on the first boot after the
  update ("Updating the Wi-Fi firmware" stage), over SDIO — the coprocessor switches OTA
  slots only after checking the image, so a failure leaves the old firmware running.
- Manual: copy `coprocessor.bin` (or the `.bmup`) onto the SD card, then at the shell:

  ```
  wifi update /sd0/p0/coprocessor.bin      # bare image or .bmup
  update coprocessor /sd0/p0/<board>.bmup  # from a package section
  ```

  Wi-Fi is down ~20 s while it writes.

**The "mismatch" notice:** BMDS is built against esp-hosted **3.1.0**, so any board left
on factory 2.12.9 posts one notification a boot like `Wi-Fi firmware 2.12.9 isn't the
3.1.0 this BMDS expects`. Working-as-designed (Tab5-verified); §4 removes it up front.
Do **not** serial-flash the bare `coprocessor.bin` — it is an app image without
bootloader/partitions; serial paths use merged images only. The SDIO-OTA write on this
board's C5 is **(unverified on our bench — pattern verified on the Tab5's C6)**.

## 11. Not driven by BMDS yet (don't test these)

Front YDP400BT001 4.3" panel (J5 FPC), CSI camera, PoE Ethernet adapter, J2/J4 header
peripherals, USB-C device/OTG role, status LED (there is none). The USB-A host *is*
driven (Gate 4); the mux direction control is strapped (unconfirmed) — a bench item.