# PixMob IR → ESPHome / Home Assistant

**English** · [Français](README.fr.md)

Controls infrared PixMob wristbands (X2 Gen 3 = PALM v2.6r1 board, firmware 0x08) from Home Assistant, and assigns them a group ID the way PixMob does before a concert.

Protocol: [jamesw343/PixMob_IR](https://github.com/jamesw343/PixMob_IR), extracted from the firmware. The C++ encoder was checked bit for bit against their Python reference implementation.

## Repository contents

| File | Purpose |
| --- | --- |
| `README.md`, `README.fr.md` | Documentation in English and French |
| `components/pixmob_ir/` | External ESPHome component: IR encoder (`pixmob_protocol.h`) and transmit queue, zones, group programming (`pixmob_ir.h`) |
| `pixmob.yaml` | ESPHome package: transmitter, per-zone lights, buttons, scripts, Home Assistant actions |
| `pixmob_zone.yaml` | Template for one zone (one RGB light per group) |
| `example-device.yaml` | Device configuration to paste into ESPHome Builder |

ESPHome fetches the component and the package straight from GitHub: nothing to copy by hand into `/config/esphome/`.

The entities, buttons and action parameters keep their French names in Home Assistant; this document gives the English meaning next to each one.

## Hardware

**Default setup — Seeed XIAO ESP32-S3 + Adafruit 5639 emitter (no soldering)**

- Seeed XIAO ESP32-S3 with soldered pin headers
- Adafruit High Power Infrared LED Emitter (product 5639): two IR LEDs, on-board MOSFET
- a STEMMA JST PH 2 mm 3-pin to female socket cable (product 3894)

| Cable wire | XIAO pin |
| --- | --- |
| red (V+) | 5V |
| black (GND) | GND |
| white (In) | D3 (GPIO4) |

The In wire only reaches the MOSFET gate (AO3406), its pull-down resistor to ground and the indicator LED: powering V+ from 5 V doubles the IR output without exposing the ESP32-S3's 3.3 V pin. Power the XIAO through USB-C. Avoid D2 (GPIO3), an ESP32-S3 strapping pin.

Aim at the ceiling: it bounces the IR around the whole room, the way PixMob's fixtures flood the venue from above.

**Soldered alternative — 4 IR LEDs and a MOSFET**

```
XIAO 5V ───┬─[22Ω]─▶|─┐
           ├─[22Ω]─▶|─┤  4 × 940 nm IR LED (TSAL6400), anode on the resistor side
           ├─[22Ω]─▶|─┤
           └─[22Ω]─▶|─┴── MOSFET drain (AO3400 or IRLZ44N)
D3 (GPIO4) ──[100Ω]── gate ; 10 kΩ gate → GND ; source → GND
470–1000 µF capacitor between 5V and GND (close to the LEDs)
```

**Other boards** (set in `example-device.yaml`)

| Board | `board` | `ir_pin` |
| --- | --- | --- |
| Generic ESP32 | `esp32dev` | `GPIO4` |
| Seeed XIAO Smart IR Mate | `seeed_xiao_esp32c3` | `GPIO3` |
| Atom Lite, built-in LED (short range) | `m5stack-atom` | `GPIO12` |

To check that the LED is transmitting, look at it through a phone's front camera: it usually shows a purple flicker.

## Installation

1. In ESPHome Builder, create a device and replace its YAML with `example-device.yaml`, putting your GitHub account in place of `TON_COMPTE` (two places).
2. Add to `secrets.yaml`:
   - `pixmob_api_key`: generate it with `openssl rand -base64 32`
   - `wifi_ssid`
   - `wifi_password`
3. Choose Install. The first flash goes over USB, later ones over the air.
4. Home Assistant discovers the "PixMob" device.

The repository must be public for ESPHome to fetch it without credentials. ESPHome re-checks the component once a day (`refresh: 1d`); to force an update after a `git push`, run *Clean Build Files* before Install.

## Usage

**1. Find the current group (the one assigned at the concert)**

Press *Trouver le groupe actuel* (find current group) and watch the wristband. The device sends a cyan flash to each group from 1 to 31, every 1.5 s, and the *Statut* (status) sensor shows the group being tested. The wristband's group is the one during which it flashes.

**2. Program a group**

Set *Groupe à programmer* (group to program, 1 to 31), then press *Programmer le groupe* (program group). The wristband should flash green (acknowledgement), then blue (test addressed to the new group).

⚠️ IR reaches **every wristband in range**. To give them different groups, program them one at a time. Keep the others out of the beam, for example in a closed box.

Under the hood: the ID is written to EEPROM slot 0, then that slot is selected. The wristband has 8 ID slots. Group 0 is universal: every wristband always belongs to it. *Groupes d'usine* (factory groups) sets all 8 slots back to 1.

**3. Zones**

Each zone shows up as an RGB light in Home Assistant:

| Light | Target group |
| --- | --- |
| *Tous les bracelets* (all wristbands) | 0 (all) |
| *Groupe 1* | 1 |
| *Groupe 2* | 2 |
| *Groupe 3* | 3 |

The colour stays on: the device resends it every 20 s, because a wristband goes to sleep after about 60 s without a command. To add a zone, copy one of the `packages:` blocks in `pixmob.yaml`.

**4. Effects from Home Assistant**

The `esphome.pixmob_ir_flash` action takes:

| Parameter | Value |
| --- | --- |
| `groupe` (group) | 0 to 31 (0 = all) |
| `rouge`, `vert`, `bleu` (red, green, blue) | 0 to 255 |
| `attaque_ms`, `maintien_ms`, `relache_ms` (attack, sustain, release) | in ms; `relache_ms: 0` leaves the colour on |
| `chance_pct` (probability) | 10 = only ~10 % of wristbands react (sparkle) |

`esphome.pixmob_ir_programmer_groupe` (program group) takes `groupe` (1 to 31).

Example of a wave running across groups 1, 2 and 3:

```yaml
script:
  pixmob_vague:
    sequence:
      - repeat:
          for_each: [1, 2, 3]
          sequence:
            - action: esphome.pixmob_ir_flash
              data:
                groupe: "{{ repeat.item }}"
                rouge: 255
                vert: 0
                bleu: 80
                attaque_ms: 96
                maintien_ms: 192
                relache_ms: 480
                chance_pct: 100
            - delay: { milliseconds: 250 }
```

## Troubleshooting

**The wristband does not react at all.**

- Check the batteries (2 × CR2032).
- Check that the IR LED is transmitting (phone camera; the red indicator LED on the Adafruit board also blinks) and that it is aimed at the wristband.

**I want to know the firmware version.**

Use *Tester le firmware* (test firmware): the wristband flashes magenta when *Statut* shows its version. Expect 0x08 on an X2 Gen 3.

**The wristband responds poorly in general.**

Change the bit slot from 694 to 700 µs: the `#define PIXMOB_BIT_US` line in `components/pixmob_ir/pixmob_protocol.h`.

**The wristband took the wrong group.**

Use *Groupes d'usine* (factory groups). If that is not enough, press *Tout éteindre* (all off).

## Credits

- Protocol, encoding table and group commands: [jamesw343/PixMob_IR](https://github.com/jamesw343/PixMob_IR) (MIT, see `THIRD_PARTY_NOTICES.md`).
- First captures and bit timings: [danielweidman/pixmob-ir-reverse-engineering](https://github.com/danielweidman/pixmob-ir-reverse-engineering) (MIT).
