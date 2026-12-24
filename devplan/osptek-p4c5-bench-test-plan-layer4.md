# Bench test guide — Build 4 (layer 4: Wi-Fi, display, touch, SD, USB host, audio) on the OSPTek ESP32-P4C5 board

The follow-up to build 3 (`osptek-p4c5-bench-test-plan.md` — read that first for
flashing/console basics; they are not repeated here). Build 4 turns on the
drivers: Wi-Fi through the built-in ESP32-C5, the Raspberry Pi 7" touch display
on the rear 15-pin DSI, SD card, USB keyboard/mouse, and speaker audio.

No prior knowledge assumed. Each gate says exactly what to type and what you
should see. Every emulator-checkable step was dry-run against these bytes on
esp-emu with a modelled C5, SD card, panel, touch and codec — expected outputs
marked (captured) are real transcripts. Steps marked **(bench-only)** cannot be
emulated and are exactly where the emulator evidence runs out.

---

## 0. What build 4 is (identity — check before you start)

| Item | Value |
|---|---|
| Branch / commit | `port/osptek-p4c5-bmds-drivers` @ `86e34a9` (rebuild of `build-osptek_esp32p4c5` + recovery at that commit) |
| Image file | `bmds_layer4_flash.bin` (complete 16 MB image, flashed at `0x0`) |
| sha256 | `1680163d094056bd03b40d6dcb02548e9ca698c5972d9a35651731542f67e65d` |

```
sha256sum bmds_layer4_flash.bin   # must match the value above
```

Flash exactly like build 3 (§4 of that plan): J7 USB-C, S1 towards P4,

```
esptool --chip esp32p4 -p /dev/ttyUSB0 -b 460800 \
  --before default-reset --after hard-reset write-flash 0x0 bmds_layer4_flash.bin
```

**One dependency build 3 didn't have:** Wi-Fi runs on the ESP32-C5 chip on the
core module, and BMDS talks to its factory esp-hosted slave firmware (v2.12.9).
If the Wi-Fi gate fails, §7 shows how to (re)flash the C5 — but only then.

---

## 1. What you need beyond build 3's kit

| Item | Notes |
|---|---|
| Raspberry Pi 7" Touch Display (original, TC358762 bridge) + its 15P FPC cable | goes on the **rear J6** "Raspberry Pi compatible" connector |
| 2 jumper wires | the display's 5 V and GND: carrier **J4 pin 2 = VIN_5V, pin 6 = GND** (same positions as a real Pi header) |
| USB keyboard, then USB mouse | the carrier's **USB-A port** (host, ~1.3 A through the MT9700 chip) |
| microSD card, **FAT32** | slot **P1**; put one small text file `hello.txt` on it as a probe |
| Small speaker with MX1.25 (JST) plug | connector **J9** on the carrier |
| The IPEX antenna screwed onto the core module's `LAN_OUT` socket | Wi-Fi without an antenna = weak/no scan results |

Optional second panel gate: OSPTek's 4.3" ST7102 kit — then you also need two
more jumpers: adapter `LCD_BL`→**GPIO23** and `TP_INT`→**GPIO22** (its J2 row).

---

## 2. Warning before first power-up: check the FPC by continuity

J6's exact pin order versus the Pi-standard 15P FPC is **not documented by
OSPTek** (flagged unconfirmed in the board doc). Before plugging the display in
and powering up, use a multimeter continuity mode between the carrier's J6 pins
and the connector side of the cable and confirm at least: 3V3, GND, the two DSI
data pairs + clock, and SDA/SCL go where the display expects them. A reversed
cable is the classic way to kill a panel. If you have not checked, power the
board **without** the display first and run gates 1 (Wi-Fi) and 3 (SD) — those
do not need it.

---

## 3. Gate order (each one is independent)

Run them in this order; it isolates failures cheapest-first.

```
Gate 1  Wi-Fi + network      (no extra hardware beyond antenna)
Gate 2  Audio                (speaker only)
Gate 3  SD card              (card only)
Gate 4  USB host             (keyboard + mouse)
Gate 5  Display + touch      (the FPC + jumpers)
```

---

## 4. Gate 1 — Wi-Fi through the built-in C5

Type at the `bmds-…:/>` console:

```
wifi scan
```

Expected (captured on the emulator; your SSID list will differ — the emulator's
network is named `myssid` / `mypassword`):

```
network                           access point       ch  dBm  security
myssid                            26:0a:c4:00:00:01   1   -30  WPA2/WPA3
```

```
wifi connect YourSSID YourPassword
```

Then wait — a WPA3 join can take tens of seconds, and the coprocessor may
retry. The emulator captured exactly that jitter, and it is normal:

```
[   31.744] I wlan0: myssid not back after 3 tries: looking for a saved network
…
[   46.735] I wlan0: joined myssid on channel 1
[   46.804] I wlan0: 10.0.2.2/24, gateway 10.0.2.1 (DHCP)
[   47.011] I ntp: synced to pool.ntp.org
```

(On your network the IP/gateway are your router's.) Poll with:

```
wifi
```

Expected (captured):
```
wlan0: enabled, coprocessor up, firmware 2.12.9
  address 24:0a:c4:00:00:01
  power saving off (net/wlan0/powersave)
  joined myssid (26:0a:c4:00:00:01), channel 1, WPA3, signal -30 dBm
  1 joins since boot
```

Then the real proof (ping **your router**, and the emulator's gateway is
`10.0.2.1` — captured replies):

```
ping -c 3 <your-router-ip>
```
```
64 bytes from 10.0.2.1: icmp_seq=1 ttl=64 time=18.536 ms
64 bytes from 10.0.2.1: icmp_seq=2 ttl=64 time=15.590 ms
64 bytes from 10.0.2.1: icmp_seq=3 ttl=64 time=39.585 ms
3 packets transmitted, 3 received, 0% packet loss
```

Finally check the clock — BMDS runs NTP once the network is up:
```
clock
```
Expected: a sane current UTC date (build 3 booted with no time; the emulator
captured `ntp: synced to pool.ntp.org` — if your date is right,
DHCP+NTP worked end to end).

---

## 5. Gate 2 — Audio (ES8311 → NS4150B amp → J9 speaker)

```
audio start
audio tone 440 3
```

Expected: a 3-second 440 Hz tone **from the speaker** (bench-only: you hear
it). Under the emulator the same command was recorded at the codec's I2S pads
at exactly 440 Hz (captured). Check the codec chip ID over I2C:

```
audio reg 0xfd
audio reg 0xfe
```

Expected (captured — codec chip ID registers read back over I2C):
```
0xfd: 0x83
0xfe: 0x11
```

```
audio status
```
Expected (captured — this whole block is the gate):
```
Device:   dsp0, ES8311 on i2c0 at 0x18, id 0x8311, version 0x10
State:    running at 48000 Hz
Output:   speaker
MCLK:     12288000 Hz asked, 12287998 Hz set; APLL 40000000 Hz
Periods:  603, 0 late; fill 111 us, at most 152 us
Period:   240 frames (5.000 ms), 3 buffers
Volume:   -9 dBFS, held running
```

---

## 6. Gate 3 — SD card

With the FAT32 card in slot P1 — BMDS **auto-mounts** the card's first
partition at `/sd0/p0`; you never mount it by hand:

```
df
```

Expected (captured — the SD row is the gate):
```
Filesystem     1K-blocks Used Available Use% Mounted on
/dev/flash0          512   24       488   5% /flash
/dev/rom0           7033 7033         0 100% /rom
/dev/sd0p0          63503  288     63215   1% /sd0/p0
tmpfs              16384    1     16384   1% /tmp
```

```
ls /sd0/p0
cat /sd0/p0/hello.txt
```

Expected (captured — emulator card; your card shows its own files plus the
`hello.txt` you put on it, printed content):
```
cfg/  HELLO.TXT  home/  logs/  var/
hello from emulated SD
```

(Once a card is used, BMDS adds `cfg/`, `home/`, `logs/`, `var/` folders on it
— your card will get those too.) If `/sd0/p0` never appears: only FAT32 is
supported, ≤ ~32 GB cards are safest, and the card must be seated.

---

## 7. Gate 4 — USB host (keyboard, mouse)

Plug the **keyboard** into the USB-A port while the board runs, wait ~2 s.

Expected on console (bench-only; the emulator cannot model USB device
enumeration — esp-emulator issue #104): a line like
`USB: 1: vvvv:pppp, full speed` naming the device, and typing on the keyboard
works at the shell prompt.

Then the **mouse** (the port is ~1.3 A — a mouse and keyboard are trivial):
`mouse, N buttons, a wheel` on the console; with the desktop up (§8 Gate 5),
the pointer moves. Check the counters:

```
usb stats
```

Expected: `hid_reports` ticks as you type/move; `rearm_failures`,
`unhandled_halts`, `unhandled_hcint` stay 0. If nothing enumerates: try the
keyboard alone first (the MT9700 is a fixed 5 V host — a hub-less device), and
note the boot log line for the `usb` stage (this time it must NOT be the
failing one — it now reports the host controller, not the missing Serial/JTAG
console).

---

## 8. Gate 5 — Display + touch (the big one)

Power down, connect the FPC to **J6** (orientation per your §2 continuity
check), jumper the display's 5 V to J4-pin2 and GND to J4-pin6, power up.

```
display scan
```

Expected (captured on the emulator with the modelled bus — it answers
`0x18` codec, `0x38` touch, `0x45` display MCU; the 4th address is the
emulator's own device):
```
i2c0: 0x18 0x38 0x45 0x50
```
On your board expect at least `0x18` (audio codec), `0x38` (panel touch) and
`0x45` (the display's sequencer MCU). Missing 0x45 = cable/jumper problem,
see §11.

```
display
```

Expected (captured — this is the panel identifying itself):
```
Panel:    TC358762, 800x480 (untested: its vendor's setup)
Mode:     800x480 at 45.023 Hz, 20.000 MHz (the panel's)
Timing:   h 800 23 2 46 -, v 480 7 2 21 -
Backlight: 80% (display/brightness), on
```

```
display test
```

Expected **(bench-only)**: the panel lights and shows a test pattern.
Under the emulator this is where the model stops (single-block DMA limitation —
the frames never finish, which is an emulator gap, NOT a firmware failure).

```
win start
```

Expected **(bench-only)**: the desktop comes up on the panel. Touch it — the
pointer follows your finger. (Touch is polled — this connector carries no
interrupt — and the panel's own MCU holds the touch chip in reset until its
power sequence runs, so touch answers only after the panel is up.)

```
display compare
```

Expected **(bench-only)**: every pixel checked against what was drawn → pass.
This is the frame-integrity gate; it is the single most important line in
this guide, because nothing emulated covers it.

---

## 9. Pass summary

| Gate | Pass = |
|---|---|
| 1 Wi-Fi | `wifi` shows joined, `ping` gets replies, `clock` shows real time |
| 2 Audio | tone audible, codec ID `0x83`/`0x11` read back, status running clean |
| 3 SD | card listed, `hello.txt` content printed |
| 4 USB | keyboard types at the shell, mouse enumerates, `usb stats` clean |
| 5 Display | panel identifies, test pattern visible, `win start` desktop visible, touch moves pointer, `display compare` passes |

All five green = layer 4 works on silicon, and the emulator ceiling (§10) is
the only thing left unproven by emulation.

---

## 10. What was and was NOT emulated (evidence honesty)

Emulator-green for these exact bytes (esp-emu 1.6.0 + modelled C5 2.12.9, SD
card, TC358762/FT5x06/ES8311 I2C models, I2S WAV capture): Wi-Fi chain through
DHCP+NTP+ping, SD mount/list/read, codec ID + 440 Hz tone recorded at the I2S
pads, panel+touch identification. Blocked by the emulator, bench-only: actual
DSI frame delivery, touch coordinates, USB device enumeration, audible sound,
visible pixels.

The validation run itself: the two esp-emu instances (factory C5 2.12.9 slave +
this firmware with SD/panel/touch/codec models) and the full command ladder
live in `~/port-devboard/run-guide4.sh` + `guide-ladder*.py`; transcripts in
`guide4_transcript.log` / `guide4b_transcript.log`. The 440 Hz tone was
verified by parsing the emulator's I2S capture directly: a 2.99 s non-silent
run at ~439.8 Hz (zero-cross estimate).

Two warning lines you may see in the **emulator** output are NOT firmware
faults: `Scanout: underrun: resynced …` and `WindowManager: drawing the
present failed: Operation timed out` — the DSI model can't deliver complete
frames (its single-block DMA gap). **On real hardware with the display
connected these lines must NOT appear**; if they do, that IS a frame-path
failure worth capturing.

---

## 11. Troubleshooting

| Symptom | Likely cause / fix |
|---|---|
| `wifi scan` empty or `Stage wifi` errors | Antenna fitted? C5 in strap mode: reflash its slave — S1 towards **C5**, J7, then `esptool --chip esp32c5 -p /dev/ttyUSB0 write_flash 0x0 <repo>/bringup/osptek_p4c5/firmware/ESP32-C5_ESP-Hosted_v2.12.9_merged_0x0.bin`, then S1 back to P4. |
| Joins fail with the right password | WPA3 transition networks: try the WPA2 entry/BSS; also try 2.4 GHz band. |
| `audio tone` silent, `audio status` running | Speaker plug polarity (MX1.25 2-wire — flip it); amp STD line is hardware-pulled, no jumper needed. |
| `ls /sd0/p0` fails | Not FAT32, oversized card, or not seated. |
| No USB enumeration | Unpowered hub behind the port; device needing >1.3 A; try plain keyboard first. |
| Display identifies (`display` ok) but black | Frame path fine → check backlight/sequencer: the panel's own MCU drives it; reseat FPC; recheck 5 V jumper. |
| Panel black AND `display scan` shows nothing at 0x45 | Cable orientation (§2) or 5 V/GND jumpers missing. |
| Touch present in `display scan` but no pointer | Desktop not up (`win start`); touch is polled — give it a second after the panel powers. |

Record evidence the same way as build 3 (`script -c "picocom …" log`), plus a
photo of the panel showing the test pattern.
