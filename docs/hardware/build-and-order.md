---
description: "Build your own SQMeter: order the ETH-THT rev A board from JLCPCB with the published Gerbers, buy the parts, print the Stevenson screen enclosure and hand-solder it."
---

# Build & order

Everything you need to build an SQMeter on the **SQMeter-Hardware ETH-THT rev A** board is here: the
Gerbers to order the bare PCB, the parts list, the 3D-printed enclosure and the tools.

The board is 140 x 100 mm, two layers, **through-hole only** (one 5050 LED on hand-solder pads is the
only surface-mount part), so it can be hand-soldered with an ordinary iron. A **Waveshare
ESP32-S3-POE-ETH** module plugs into two female headers on it and gives it wired Ethernet and Power over
Ethernet; the board can also run from 12 V.

!!! note "Plain links"
    The shop links on this page are plain links, not affiliate links. Buy the parts wherever suits you.

---

## Downloads

| File | What it's for |
|---|---|
| [SQMeter-Hardware-ETH-THT-revA-gerbers.zip](files/SQMeter-Hardware-ETH-THT-revA-gerbers.zip) | Gerbers and drill files: upload this zip, as it is, to the PCB maker |
| [SQMeter-Hardware-ETH-THT-revA-hand-bom.csv](files/SQMeter-Hardware-ETH-THT-revA-hand-bom.csv) | Hand-assembly bill of materials: every part with its reference, value, package and notes, a **Qty to buy** column with spares, and the plugs, crimps, standoffs, screws and jumpers that go with the board |

---

## 1. Order the PCB (JLCPCB)

Any PCB maker that takes Gerbers will do; these are the steps for [JLCPCB](https://jlcpcb.com/).

1. Open [jlcpcb.com](https://jlcpcb.com/) and choose **Add gerber file** (or **Order now**).
2. Upload `SQMeter-Hardware-ETH-THT-revA-gerbers.zip` without unzipping it. JLCPCB reads the size
   (140 x 100 mm) and the layer count from it, and shows a preview of the board.
3. Set the options (leave anything not listed at its default):

    | Option | Setting |
    |---|---|
    | Base material | FR-4 |
    | Layers | 2 |
    | PCB qty | 5 (the minimum) |
    | PCB thickness | 1.6 mm |
    | PCB colour | Any (green is usually the cheapest and quickest) |
    | Surface finish | HASL lead-free |
    | Outer copper weight | 1 oz |

4. Leave **PCB Assembly** and **Stencil** off: the board is hand-soldered and has no solder paste
   parts.
5. Save to the cart and check out.

The board is larger than 100 x 100 mm, so it doesn't get JLCPCB's smallest-board price; five boards still
cost little. You get five, which leaves spares for friends or a second unit.

---

## 2. Buy the parts

### Board parts

!!! info "Mouser basket"
    A ready-made Mouser basket with the board's specific parts: [Mouser basket](MOUSER_BASKET_URL_SQMETER).

The basket holds the parts where the exact part matters: regulators and the isolated DC-DC converter,
diodes and TVS diodes, resettable fuses, electrolytic capacitors, the Phoenix pluggable terminals and
their plugs, the switches, test points and the status LED. The [hand BOM](files/SQMeter-Hardware-ETH-THT-revA-hand-bom.csv)
lists every one with its manufacturer part number where one is needed.

The generic parts can be bought anywhere (your usual supplier, or a kit you already own); match the
value, rating and lead pitch in the BOM:

- resistors (axial, 1/4 W, plus one 2.2 ohm 1 W)
- ceramic capacitors (5 mm lead pitch)
- JST-XH 4-pin headers (B4B-XH-A), XHP-4 housings and SXH-001T-P0.6 crimps
- 2.54 mm female headers (2x 1x20 for the module), a 1x40 male pin strip and jumper caps
- M3 x 10 mm **brass** standoffs and M3 x 6 mm screws to mount the board

### Modules and sensors

These are bought separately; only the ESP32 module is needed to start, the rest as you want them:

| Part | Notes |
|---|---|
| Waveshare ESP32-S3-POE-ETH-M (SKU 34884) | ESP32-S3-ETH with headers already soldered, plus the PoE module (B). Plugs into J11/J12 |
| TSL2591 breakout | Sky brightness (SQM). A second one behind a narrow lens is the optional SQM-L, on the I2C-2 port |
| MLX90614 breakout (for example GY-906) | IR sky temperature, for cloud detection |
| BME280 breakout (3.3 V) | Temperature, humidity and pressure |
| GPS: NEO-6M board (GY-NEO6MV2) with its patch antenna | Optional: location and time |
| Hydreon RG-15 | Optional rain gauge; the board feeds it 12 V. See [RG-15](rg15.md) |
| Wind head (anemometer and AS5600 vane) | Optional, on the 5-way wind terminal. See [Wind](wind.md) |
| SSD1306 128 x 64 I2C OLED | Optional, on the spare I2C port. See [OLED display](../user-guide/display.md) |
| PoE switch or injector, or a 12 V DC supply | Power: PoE through the Ethernet cable, or 12 V into J1 |

The sensors plug into the board's JST-XH ports, all with the same pinout: **1 GND, 2 3V3, 3 SDA, 4 SCL**
(the GPS port: 1 GND, 2 3V3, 3 GPS TX, 4 GPS RX).

---

## 3. Print the enclosure

The Stevenson-screen enclosure is on Printables:
[SQMeter v2 sky quality meter Stevenson screen enclosure](https://www.printables.com/model/1964155-sqmeter-v2-sky-quality-meter-stevenson-screen-encl)
(licence CC BY-NC-SA 4.0). Print the **THT** box, lid (one or two lens sockets) and lid gasket, which are
sized for this 140 x 100 mm board; the louvres, base, sensor sleds, lens caps and grommets are shared with
the other boards. Print the rigid parts in PETG or ASA and the gaskets, washers and grommets in TPU
(85-95A). The listing has the print settings and the full parts list.

Hardware for the enclosure, in summary:

| What | For |
|---|---|
| 8x M5 brass heat-set inserts + 8x M5 x 16 countersunk screws | Lid to box (the THT lid has 8) |
| M3 brass heat-set inserts + M3 screws | Board to box (4), sensor sleds and BME280 mount |
| M2.5 brass heat-set inserts + M2.5 screws | TSL2591 and BME280 to their mounts, GPS board to the lid posts |
| 4x M4 inserts, 4x M4 threaded rods, nuts and washers | The louvre stack |
| 2x M4 grub screws | Pole clamp on a 25 mm pole |

See [Enclosure](enclosure.md) for more.

---

## 4. Tools

- A temperature-controlled soldering iron, solder and flush cutters
- A JST-XH crimper (for example the IWISS SN-01BM) for the sensor leads, or buy pre-crimped JST-XH leads
  and skip the crimping
- A heat-set insert tip for the soldering iron, for the enclosure
- A small flat screwdriver for the Phoenix terminals and a 7 mm nut driver for the louvre rods
- A multimeter, to check the supply rails at the test points before the module goes in

---

## 5. Build and set up

- **Solder the board:** low parts first (resistors, diodes), then capacitors, headers, terminals and the
  regulators. The silkscreen marks polarity and pin 1. Power it from 12 V and check the 12 V (TP6) and 5 V
  (TP3) test points before plugging in the module. See [Assembly](assembly.md).
- **Wire the sensors:** [Hardware Setup](../getting-started/hardware.md), [RG-15](rg15.md) and
  [Wind](wind.md).
- **Flash the firmware:** use the ESP32-S3-ETH build (`sqmeter-esp32s3-eth-*` in a release), see
  [Flashing Your Device](../getting-started/flashing.md). A fresh ESP32-S3-ETH firmware already uses this
  board's pins ([board defaults](../user-guide/configuration.md#full-configuration-reference)).
- **First boot:** [First Boot](../getting-started/first-setup.md).
