# PixMob IR → ESPHome / Home Assistant

**English** · [Français](README.fr.md)

Controls infrared PixMob wristbands (X2 Gen 3 = PALM v2.6r1 board, firmware 0x08) from Home Assistant, and assigns them a group ID the way PixMob does before a concert.

Protocol: [jamesw343/PixMob_IR](https://github.com/jamesw343/PixMob_IR), extracted from the firmware. The C++ encoder was checked bit for bit against their Python reference implementation.

## Repository contents

| File | Purpose |
| --- | --- |
| `README.md`, `README.fr.md` | Documentation in English and French |
| `components/pixmob_ir/` | External ESPHome component: IR encoder (`pixmob_protocol.h`) and transmit queue, zones, group programming (`pixmob_ir.h`) |
| `pixmob.yaml` | ESPHome package: transmitter, built-in web page, per-zone lights, buttons, scripts, Home Assistant actions |
| `pixmob_zone.yaml` | Template for one zone: one RGB light per group, its effects and its speed setting |
| `example-device.yaml` | Device configuration to paste into ESPHome Builder |

ESPHome fetches the component and the package straight from GitHub: nothing to copy by hand into `/config/esphome/`.

The entities, buttons and action parameters keep their French names in Home Assistant; this document gives the English meaning next to each one.

## Hardware

**Default setup — Seeed XIAO ESP32-S3 + Adafruit High Power Infrared LED Emitter (no soldering)**

| Part | Reference | Where to buy (examples) |
| --- | --- | --- |
| Adafruit High Power Infrared LED Emitter, STEMMA JST PH 2 mm | Adafruit 5639 | Gotronic (code 38067), Kiwi Electronics, Pimoroni, The Pi Hut |
| STEMMA JST PH 2 mm 3-pin to female socket cable, 200 mm | Adafruit 3894 | Kiwi Electronics, Opencircuit |
| Seeed XIAO ESP32-S3, with soldered pin headers | — | Seeed Studio and its resellers |
| 5 V USB-C power supply, 1 A or more | — | — |

Any JST PH **2.0 mm** 3-pin cable works too (not XH 2.54 mm, not SH 1.0 mm). Wire colours on generic cables mean nothing: on the board's connector the **middle pin is always V+**; the board's silkscreen tells which outer pin is GND and which is In.

**Wiring**

```
 Adafruit 5639                  Seeed XIAO ESP32-S3
┌───────────────┐              ┌──────────────────┐
│ V+  ──────────┼──── red ─────┤ 5V               │
│ GND ──────────┼──── black ───┤ GND              │
│ In  ──────────┼──── white ───┤ D3 (GPIO4)       │
└───────────────┘              └──────────────────┘
```

**About the board** (from Adafruit's published schematic)

- Two 940 nm IR LEDs, **one facing up and one facing forward**, each with its own 22 Ω resistor, switched by an AO3406 N-channel MOSFET. Adafruit rates the range at more than 10 m.
- At 5 V the board draws about 200 mA per LED (400 mA in total) while pulsing; at 3.3 V about half. A 1 A USB supply covers it together with the XIAO's Wi-Fi.
- The In pin only reaches the MOSFET gate, a 10 kΩ pull-down to ground and the red indicator LED. Nothing connects it to V+, so powering V+ from 5 V doubles the IR output without exposing the ESP32-S3's 3.3 V pin. (Adafruit's general advice is to power V+ at the microcontroller's logic voltage; wiring V+ to 3V3 also works, with less range.)
- The **green LED** shows power. The **red LED** lights whenever the IR LEDs pulse: a handy check that the ESP is transmitting, without a camera.
- A spot for an extra 5 mm IR LED is available for more coverage; that one needs soldering.

**Placement**

Lay the board flat with the top LED towards the ceiling and the side LED towards the room. The ceiling bounces the IR everywhere, the way PixMob's fixtures flood the venue from above, so wristbands react whatever way they face. Power the XIAO through USB-C. Avoid D2 (GPIO3), an ESP32-S3 strapping pin.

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

## Installation

1. In ESPHome Builder, create a device and replace its YAML with `example-device.yaml`, putting your GitHub account in place of `TON_COMPTE` (two places).
2. Add to `secrets.yaml`:
   - `pixmob_api_key`: generate it with `openssl rand -base64 32`
   - `wifi_ssid`
   - `wifi_password`
   - `pixmob_ap_password`: password of the device's own hotspot (8 characters or more)
3. Choose Install. The first flash goes over USB, later ones over the air.
4. Home Assistant discovers the "PixMob" device.

The repository must be public for ESPHome to fetch it without credentials.

**Updates.** `example-device.yaml` uses `refresh: always`: every time ESPHome validates or installs, it fetches the latest commit of `main`. After a `git push`, just press Install. Two things to know:

- The device never updates on its own: a new commit only reaches it when you press Install (over the air once the first flash is done).
- *Clean Build Files* does not refresh the GitHub copy; only `refresh` does. With ESPHome's default (`refresh: 1d`), a push can wait up to 24 h.

To freeze a known-good version, tag it (`git tag v1.0.0 && git push --tags`) and replace `main` with `v1.0.0` in both places of `example-device.yaml`.

## Web page

The device serves its own control page, with no need for Home Assistant: open `http://pixmob-ir.local` (or the device's IP address) in a browser on the same network. Away from home, it is reachable on the device's own hotspot (see below). It has three sections:

- **Zones**: each zone light, with on/off, brightness, colour picker and effect list.
- **Vitesse des effets** (effect speed): one slider per zone.
- **Programmation des bracelets** (wristband programming): group to program, the programming, scan, firmware test, factory groups and all-off buttons, and the status line.

The page has no password by default. To add one, uncomment the `web_server:` block at the end of `example-device.yaml` and add `web_password` to `secrets.yaml`.

## Away from home (stand-alone)

The device works without Home Assistant and without the home network:

1. Plug the XIAO into any USB power source (charger or power bank).
2. If the home Wi-Fi is out of reach, it opens its own Wi-Fi network **PixMob** about 15 s later (password: `pixmob_ap_password`).
3. Join it from a phone or laptop: the control page opens by itself. Otherwise, browse to `http://192.168.4.1`.

What makes this work:

- `web_server: local: true` embeds the page in the firmware, so it displays with no internet access. Without it, the page loads its script from the internet and stays blank offline.
- `api: reboot_timeout: 0s` and `wifi: reboot_timeout: 0s`: by default ESPHome reboots after 15 min without Home Assistant or without home Wi-Fi, which would stop the effects.
- On the hotspot, the device keeps trying the home network in the background, and reconnects to it by itself once back home.

Tips:

- If the phone warns that the network has no internet, choose to stay connected. If the page will not load, turn mobile data off for a moment.
- Prefer `http://192.168.4.1`: the `pixmob-ir.local` name does not always resolve on the hotspot.
- Some power banks switch off when the current draw is low; if the XIAO cuts out, use one with a low-current or "always on" mode.
- Effect speeds and the group to program are saved; lights start off at each power-up.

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


**5. Blinking and colour rotation**

Each zone light offers three effects, from the web page or Home Assistant:

| Effect | What the wristbands do |
| --- | --- |
| *Clignotement* (blink) | Blink in the light's colour |
| *Clignotement multicolore* (multicolour blink) | Blink, changing colour each time: red, orange, yellow, green, cyan, blue, purple, magenta |
| *Arc-en-ciel* (rainbow) | Fade continuously from one hue to the next, without going dark |

The *Vitesse …* slider of the zone sets the period, from 150 to 5000 ms (one blink or one colour change per period). Brightness applies to every effect. Two zones can run different effects at the same time, for example group 1 blinking red fast and group 2 in a slow rainbow.

From a Home Assistant automation:

```yaml
- action: number.set_value
  target: { entity_id: number.pixmob_vitesse_groupe_1 }
  data: { value: 300 }
- action: light.turn_on
  target: { entity_id: light.pixmob_groupe_1 }
  data: { effect: Clignotement multicolore, brightness_pct: 100 }
```

Each step costs one IR frame (about 70 ms on air), and animated zones share the transmitter. Keep the period above about 150 ms per animated zone: with 3 zones animated at once, aim for 450 ms or more. The wristbands blink themselves from the frame's on/off timings, so a missed frame skips one step without leaving a wristband stuck on.

## Troubleshooting

**The wristband does not react at all.**

- Check the batteries (2 × CR2032).
- Green LED off on the Adafruit board: no power on V+ (check the red wire and the 5V pin).
- Red LED never blinks when you switch a light on: the signal does not reach the board (white wire, D3, `ir_pin`).
- Red LED blinks but nothing happens: aim the top LED at the ceiling, or move closer to test.

**I want to know the firmware version.**

Use *Tester le firmware* (test firmware): the wristband flashes magenta when *Statut* shows its version. Expect 0x08 on an X2 Gen 3.

**The wristband responds poorly in general.**

Change the bit slot from 694 to 700 µs: the `#define PIXMOB_BIT_US` line in `components/pixmob_ir/pixmob_protocol.h`.

**The wristband took the wrong group.**

Use *Groupes d'usine* (factory groups). If that is not enough, press *Tout éteindre* (all off).

## Credits

- Protocol, encoding table and group commands: [jamesw343/PixMob_IR](https://github.com/jamesw343/PixMob_IR) (MIT, see `THIRD_PARTY_NOTICES.md`).
- First captures and bit timings: [danielweidman/pixmob-ir-reverse-engineering](https://github.com/danielweidman/pixmob-ir-reverse-engineering) (MIT).
