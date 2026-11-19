# ESP32-C6 IR remote for the Tween Light RGB LED strips (controller HFH-HSIRC)

This turns an ESP32-C6-DevKitC-1 into a **learning IR remote** for the light, in three steps:

1. **`IR_Learn`**: the **TSOP38238** reads every button of the light's original remote. You type a name for each one in the Serial Monitor, and it's saved in the ESP32's flash.
2. **`IR_Transmit`**: sends the saved buttons through the **IR333-A** IR LED, driven by the **2N2222A** transistor. Pick a button by number or name, send them `all`, or press BOOT for the next one, and check that the light reacts.
3. **`IR_Remote`** (optional): a web page on your phone that works like the original remote, as a simple layout or as a copy of the full remote, in light or dark. With your Wi-Fi it's always at **http://192.168.178.41**.

All three sketches share `ir_common.h` (an identical copy is in each folder) and the same saved buttons.

You don't wire anything to the LED strip or its 12 V controller. The ESP32 talks to the controller's IR eye the same way the original remote does.

📄 **Documentation, with a hole-by-hole 400-point breadboard layout for the learn and transmit codes:** [docs/IR_Remote_Documentation.pdf](docs/IR_Remote_Documentation.pdf) (HTML: [docs/IR_Remote_Documentation.html](docs/IR_Remote_Documentation.html)).

> **Do you still have the original remote?** The learning step needs it. Most cheap RGB light controllers
> use the **NEC** IR protocol. If you don't have the remote, the web remote's `/tools` page lets you type NEC
> address/command codes by hand to try them.

## The light

| | |
|---|---|
| LED strips | **Tween Light** RGB, 4 × 40 cm, 4 × 3 W |
| Controller | **Model HFH-HSIRC**, input DC 12 V. The label also reads "DECO RGB" and "Non-replaceable LEDs". |
| Remote | 24 buttons, NEC protocol, address `0x01` |
| Range | At least 3 m with the IR LED pointed at the controller's IR eye (tested in the dark, lit only by the strips) |

Codes of the remote, with the names given in `IR_Learn` (NEC address `01`, command in hex). Send one by hand with e.g. `nec 01 87` in `IR_Transmit`, even if the flash was erased.

| | | | |
|---|---|---|---|
| On `87` | Off `86` | Brightness Up `85` | Brightness Down `84` |
| Red `89` | Green `88` | Blue `8A` | White `8B` |
| r1 `8D` | g1 `8C` | b1 `8E` | Flash `8F` |
| r2 `95` | g2 `94` | b2 `96` | Strobe `97` |
| r3 `99` | g3 `98` | b3 `9A` | Fade `9B` |
| r4 `91` | g4 `90` | b4 `92` | Smooth `93` |

---

## Parts

| Ref | Part | Notes |
|-----|------|-------|
| U1 | ESP32-C6-DevKitC-1-N8 | |
| D1 | IR333-A (5 mm, 940 nm IR LED) | **Long leg = + (anode)**, short leg / flat rim = − (cathode). Narrow 20° beam, so aim it. |
| Q1 | 2N2222A (NPN) | Switches the LED current. The ESP32 pin alone can't supply enough current. |
| U2 | TSOP38238 | 38 kHz IR receiver, used for learning codes |
| R1 | 1 kΩ | GPIO2 → transistor base |
| R2 | 2 × 100 Ω side by side (= 50 Ω), or one 47 Ω, ¼ W | Sets the LED current to ≈70 mA peak. Three 100 Ω side by side (33 Ω) give ≈100 mA for more range. Never the 10 Ω: 100 Ω and 10 Ω differ only in the 4th band (black vs gold) on 5-band resistors. |
| R3 | 10 kΩ (optional, recommended) | Base → GND. Keeps the LED off while the ESP32 boots. |
| C1 | 100 nF ceramic (optional, recommended) | Across the TSOP supply pins, close to the sensor |

---

## Wiring

### Transmitter (IR LED + transistor)

```
 5V ───[R2 50 Ω]───(+ long leg) IR333-A (short leg −)───┐
                                                         │
                                                         C
 GPIO2 ───[R1 1 kΩ]───┬──────────────────────────────── B   2N2222A
                      │                                  E
                  [R3 10 kΩ]                             │
                      │                                  │
 GND ─────────────────┴──────────────────────────────────┘
```

### Receiver (TSOP38238)

```
 TSOP38238, dome facing you, legs down:   1 = OUT   2 = GND   3 = VS

 3V3 ─────────────┬──────── pin 3 (VS)
              [C1 100 nF]
 GND ─────────────┴──────── pin 2 (GND)
 GPIO3 ─────────────────── pin 1 (OUT)
```

### Connection list

| DevKit pin (silkscreen) | Goes to |
|---|---|
| **5V** | R2 (2 × 100 Ω side by side) → IR333-A **long leg** |
| — | IR333-A **short leg** → 2N2222A **collector** |
| **G** (GND) | 2N2222A **emitter** |
| **2** (GPIO2) | R1 (1 kΩ) → 2N2222A **base** |
| — | R3 (10 kΩ) from 2N2222A **base** to GND |
| **3V3** | TSOP38238 pin 3 (VS) |
| **G** (GND) | TSOP38238 pin 2 (GND) |
| **3** (GPIO3) | TSOP38238 pin 1 (OUT) |
| — | C1 (100 nF) between TSOP pin 3 and pin 2 |

### Watch out for these

- **Power the TSOP38238 from 3V3, not 5V.** Its output has an internal pull-up to its supply pin, and the ESP32-C6 pins are **not** 5 V tolerant.
- **2N2222A pinout depends on the manufacturer.** The **middle leg is always the base**, but the outer legs swap:
  - PN2222A and most generic "2N2222A" in a TO-92 case, flat side facing you, legs down: **E – B – C** (left to right).
  - ON Semi **P**2N2222A: **C – B – E**.
  - Check the datasheet for the exact text printed on yours, or use a multimeter's hFE socket (correct orientation reads ~100–300, reversed reads under ~20). If C and E are swapped the circuit still works a little, but the range drops to almost nothing.
- **The LED goes on 5V, not 3V3.** Pulling ~70 mA pulses from the board's 3.3 V regulator next to the Wi-Fi radio is asking for brown-outs. The **5V** pin comes straight from USB.
- **Breadboard fit:** the DevKitC is wide and covers most of a standard breadboard. If you only get one free row, use female-to-male jumpers from the board's pins, or two breadboards side by side.
- Point the TSOP **away** from the IR LED if you can. The firmware ignores its own echo, and it uses that echo as a self-test (see below).

### Why these values

- LED current: (5.0 V − 1.4 V LED − 0.2 V transistor) / 50 Ω ≈ **68 mA** peak (47 Ω: 72 mA). The signal is a 38 kHz carrier at 33 % duty, sent only in short bursts, so the average current is a few mA. A ¼ W resistor is plenty. The IR333-A is rated 100 mA continuous / 1 A pulsed.
- Base: (3.3 V − 0.7 V) / 1 kΩ ≈ 2.6 mA. That drives the 2N2222A fully into saturation at 70–100 mA.
- Pins: GPIO2 and GPIO3 are plain I/O on the C6. Avoid GPIO4, 5, 8, 9 and 15 (boot strapping), GPIO8 (on-board RGB LED), GPIO12/13 (USB) and GPIO16/17 (serial).

---

## Software

1. **Arduino IDE** with **esp32 by Espressif** board package **3.x**. You already have 3.3.12 installed.
2. **Tools → Board → esp32 → ESP32C6 Dev Module**. Keep **Erase All Flash Before Sketch Upload = Disabled**, or every upload erases the saved buttons.
3. Plug in the USB-C port marked **UART** and pick its COM port. Open the **Serial Monitor at 115200 baud** with line ending **Newline**.
   *(If you use the port marked **USB** instead, set **Tools → USB CDC On Boot → Enabled**, or the Serial Monitor stays empty.)*
4. **Learn:** upload `IR_Learn/IR_Learn.ino`. Press each button on the remote, type a name, press Enter. A button that's already saved isn't saved again: it says *Key already registered*, Enter goes on, `r` renames it. `list` shows what's saved and marks buttons saved twice.
5. **Test:** upload `IR_Transmit/IR_Transmit.ino`. Type `1` to send button #1, `all` to send them all, or press BOOT on the board.
6. **Web remote (optional):** copy `IR_Remote/secrets_example.h` to `IR_Remote/secrets.h` and replace `your-wifi-name` and `your-wifi-password` with your home Wi-Fi (**2.4 GHz** only), keeping the quotes. `secrets.h` is in `.gitignore`, so it never goes to GitHub. Without `secrets.h` the sketch doesn't compile. Upload `IR_Remote/IR_Remote.ino`, then open the web page:
   - **With your Wi-Fi:** **http://192.168.178.41**. The sketch always uses this address (`FIXED_IP` at the top of `IR_Remote.ino`, router `192.168.178.1`). No other device may use it, so reserve it for the remote in the router or pick one outside the router's DHCP range. `USE_FIXED_IP = false` lets the router hand out the address instead; the Serial Monitor then prints it. `http://irremote.local` usually works too.
   - **While `secrets.h` still has `your-wifi-name`, or if it can't connect:** join the Wi-Fi network **IR-Remote** (password `irremote`) and open **http://192.168.4.1**. Your phone may warn that there's no internet; stay connected anyway.

## Using it

1. **Use:** aim the IR333-A at the light controller's IR receiver (the small dark bulb on the cable or the controller box) and tap a button on the page.
   - **Simple** (the default): On/Off, Dimmer/Brighter, the colours (Red, Green and Blue with their names, the 12 shades below without), White and the four effects.
   - **Full remote:** all 24 buttons in the same places, panels and colours as on the Tween Light remote.
   - **Auto / Light / Dark** at the top sets the colour theme; Auto follows the phone. The phone remembers both choices.
   - The page shows what it sent last, not what the light is doing: IR only goes one way.
2. **Names:** each button on the page sends the saved button with the same name from the table above (`On`, `Brightness Up`, `r1`…; upper or lower case doesn't matter). A button whose name isn't saved is greyed out.
3. **Delete, NEC by hand, log:** open **http://192.168.178.41/tools** (the remote page doesn't link to it). **Edit** shows × marks to delete buttons. Under **Send a NEC code by hand**, type an address and a command in hex (e.g. `01` and `87`) and press **Send**; then type a name and press **Save** to keep it as a button. Up to 40 buttons are stored. The page also shows the log.
4. **No receiver:** the web remote only sends, so it needs only the transmitter parts. To copy buttons from the original remote, use `IR_Learn` with the TSOP38238.

### Self-test

`IR_Transmit` checks the transmitter: with the TSOP38238 plugged in, every send that comes back is confirmed with **"receiver saw it"**. The web remote has no receiver, so it can't check itself.

You can also look at the IR LED through a **phone camera** while you send. Most front cameras show the invisible IR flash as a purple-white blink. Many iPhone rear cameras filter IR out, so try the front camera.

## Troubleshooting

| Symptom | Things to check |
|---|---|
| Nothing appears when pressing the original remote | TSOP pin order (1 OUT, 2 GND, 3 VS with the dome facing you); powered from 3V3; GPIO3. Check the remote's own LED with a phone camera. If you see no flash, the remote may be **RF (433 MHz)**, not IR, and this method won't work. |
| Codes show as `RAW (… timings)` instead of `NEC …` | That's fine. The remote uses another protocol and the exact timing is stored and replayed. |
| Different code every time for the same button / random codes | Strong sunlight, fluorescent or LED lamp flicker. Shade the sensor and add C1. |
| Page sends but the light doesn't react | Aim more carefully (20° beam). Check the 2N2222A orientation, then the LED polarity. Watch the LED with a phone camera, or test with `IR_Transmit` and the TSOP plugged in ("receiver saw it"). For more range use R2 = 33 Ω. |
| Short range only | Usually the 2N2222A collector/emitter are swapped, or the LED is on 3V3 instead of 5V. |
| A button on the page is greyed out | No saved button has that name. Save it in `IR_Learn` or on `/tools` under the name from the table above. |
| Page doesn't open at 192.168.178.41 | Phone on the same Wi-Fi? Another device may have the address: reserve it for the remote in the router, change `FIXED_IP`, or set `USE_FIXED_IP = false` and use the address from the Serial Monitor. |
| Upload fails | Hold **BOOT**, tap **RESET**, release **BOOT**, then upload again. |
| Serial Monitor is empty | Use the **UART** USB port, or enable **USB CDC On Boot** (see Software step 3). Baud rate 115200. |

## How it works

- Both directions use the ESP32-C6's **RMT** peripheral, its hardware pulse generator and timer. There's no extra IR library to install, so it works with Arduino core 3.x.
  - **Receive:** RMT measures the TSOP's output pulses in 1 µs steps. A frame ends after 12 ms of silence. The firmware decodes NEC (9 ms + 4.5 ms header, 32 bits, LSB first) or keeps the raw timings.
  - **Transmit:** RMT generates the pulses and mixes in the 38 kHz, 33 % duty carrier in hardware.
- Buttons are stored in NVS (the ESP32's flash key-value store), so they survive power cycles and re-uploads. They're lost only if you erase the flash.
- Memory of `IR_Remote` on the ESP32-C6-DevKitC-1-N8 (512 KB RAM, 8 MB flash, Flash Size setting 4 MB): program 1.1 MB of the 1.25 MB app slot (84 %), fixed RAM 64 KB of 320 KB (19 %), 24 buttons about 2.3 KB of the 20 KB NVS. Details in section 12 of the documentation.
- Web pages: `/` the remote (`IR_Remote/web_page.h`), `/tools` delete, NEC by hand (and save), log (`IR_Remote/tools_page.h`). The web remote uses only the transmit side. Plain HTML and JavaScript, nothing loaded from the internet.
- Web API, if you want to automate it (Home Assistant, scripts…):
  - `GET /api/state`: buttons, last NEC code sent by hand, log
  - `POST /api/send?id=N`: send button N
  - `POST /api/nec?addr=00&cmd=45`: send a NEC code (hex)
  - `POST /api/save?name=ON`: save the last NEC code sent by hand
  - `POST /api/delete?id=N`: delete button N
