---
description: "Build your own SQMeter: order the ETH-THT rev A board from JLCPCB with the published Gerbers, buy the parts, print the Stevenson screen enclosure, hand-solder it and flash it."
---

# Build & order

Everything you need to build an SQMeter on the **SQMeter-Hardware ETH-THT rev A** board is here: the
Gerbers to order the bare PCB, the parts list, the 3D-printed enclosure, the tools, the order to solder it
in, the field wiring and how to flash it.

The board is 140 x 100 mm, two layers, **through-hole only** (one 5050 LED on hand-solder pads is the
only surface-mount part), so it can be hand-soldered with an ordinary iron. A **Waveshare
ESP32-S3-POE-ETH** module plugs into two female headers on it. It runs from **Power over Ethernet** or
from **12 V**.

!!! warning "Networking is WiFi for now"
    PoE powers the board through the Ethernet cable, but the firmware doesn't drive the module's wired
    Ethernet (W5500) yet: the SQMeter joins your **2.4 GHz WiFi**, like every other SQMeter. Ethernet
    support is planned. On first boot it opens the **SQM-Setup** hotspot so you can give it your WiFi:
    see [First Boot](../getting-started/first-setup.md).

!!! danger "Never plug a computer into the module's USB-C while PoE is live"
    The silkscreen says it too: **NO PC USB WHILE POE IS LIVE**. The ESP32-S3-ETH ties its USB VBUS
    straight to the PoE 5 V, so a computer on its USB-C while the Ethernet cable carries PoE back-feeds the
    computer's USB port. To flash or debug over USB, **unplug the PoE cable first**: on 12 V only (J1) or
    on USB alone the board is safe with a computer attached. Or flash through the **J14 UART** header
    instead (see [Flash the firmware](#8-flash-the-firmware)).

!!! note "Plain links"
    The shop links on this page are plain links, not affiliate links. Buy the parts wherever suits you.

---

## What it looks like

The bare board, rendered from the KiCad design. The ESP32-S3-ETH module plugs into the two long sockets
on the left, and the sensor ports run down the right-hand edge. KiCad has no 3D model for a few parts
(U9, the PTC fuses and the status LED), so the renders show only their outlines.

<div class="sqm-gallery" markdown>
<figure markdown="span">
  ![3D render of the top of the ETH-THT rev A board: two 1x20 sockets for the ESP32 module at top left, seven white JST-XH sensor ports along the top and right edges, green screw terminals for 12 V, RG-15 and wind along the bottom edge, and the through-hole resistors, diodes and capacitors in between, each labelled on the silkscreen](images/eth-tht-reva-top.webp){ loading=lazy }
  <figcaption>Top: every part solders on this side</figcaption>
</figure>
<figure markdown="span">
  ![3D render of the bottom of the ETH-THT rev A board: only solder joints, traces and a few wide power traces, no parts](images/eth-tht-reva-bottom.webp){ loading=lazy }
  <figcaption>Bottom: solder joints only</figcaption>
</figure>
</div>

The **[Interactive BOM / placement guide (open while soldering)](files/SQMeter-Hardware-ETH-THT-revA-ibom.html)**
shows the board with every part listed by value. Click a line to see where those parts go, and tick them
off as you solder. It works offline once it has loaded, and remembers your ticks in that browser.

The enclosure and a 3D viewer of its parts are in [Print the enclosure](#3-print-the-enclosure).

---

## Downloads

| File | What it's for |
|---|---|
| [SQMeter-Hardware-ETH-THT-revA-gerbers.zip](files/SQMeter-Hardware-ETH-THT-revA-gerbers.zip) | Gerbers and drill files: upload this zip, as it is, to the PCB maker |
| [SQMeter-Hardware-ETH-THT-revA-hand-bom.csv](files/SQMeter-Hardware-ETH-THT-revA-hand-bom.csv) | Hand-assembly bill of materials: every part with its reference, value, package and notes, a **Qty to buy** column with spares, and the plugs, crimps, standoffs, screws and jumpers that go with the board |
| [Interactive BOM / placement guide (open while soldering)](files/SQMeter-Hardware-ETH-THT-revA-ibom.html) | One HTML page: the board drawing and the parts grouped by value. Hover or click a line to light up where those parts go; tick boxes track what you've placed |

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
    A ready-made Mouser basket with **every part that solders to the board**, plus the plugs and crimps:
    [Mouser basket](https://www.mouser.co.uk/en/Tools/SavedCart/Share?AccessID=2cc4006b20)
    (38 lines, about £75 ex VAT in December 2026; prices and stock change).

What's in the basket:

| Group | Parts |
|---|---|
| Resistors | 4.7 k, 100 R, 10 k, 1 k and 330 R (axial, 1/4 W); one 2.2 R 1 W (R17) |
| Capacitors | 10 µF **50 V** TDK FG26 radial ceramics (C2, C12, C20: they must be 50 V, not 16 V); KEMET 100 nF and 1 µF radial ceramics; the electrolytics (C1, C5, C19, C24) |
| Inductor | L3, 47 µH axial choke (Bourns 77F470J) for the RG-15 supply filter |
| Power | R-78E5.0-1.0 5 V regulator (U1), Traco TMR 0512 isolated 12 V converter (U9) |
| Protection | TVS diodes (P6KE18CA, P6KE18A), Schottky diodes (1N5822, 1N5819), BAT85 clamp diodes, resettable fuses (PTCs) |
| Switches and test points | 2x Omron B3F tactile switches (BOOT, RESET), Keystone test loops |
| Terminals | Phoenix headers **and** their plugs for J1 (12 V), J8 (RG-15) and J9 (wind) |
| Sensor ports | 7x JST B4B-XH-A headers, 9x XHP-4 housings, 40x SXH crimps |
| Module sockets | 2x 1x20 female sockets (Samtec SSW-120-01-T-S), a 1x40 male pin strip (J14, JP1, JP2) and 4 jumper caps (Harwin M7582-05) |

One substitution from the [hand BOM](files/SQMeter-Hardware-ETH-THT-revA-hand-bom.csv): **C5** (listed
as 22 µF 16 V) is a Rubycon **50YXS22MEFC5X11**, 22 µF 50 V, in the basket; it fits the same 5 mm,
2 mm-pitch footprint.

**Not in the basket**, buy these separately:

- **D20, the status LED**: Worldsemi WS2812B-B/W 5050 (LCSC C114586). Not stocked by Mouser; the board
  works without it (and the firmware doesn't drive it yet).
- The **ESP32 module and the sensors** (next section).
- **Board mounting** screws, and the **enclosure** hardware ([section 3](#3-print-the-enclosure)).
- **Wire** for the sensor leads and the field patch leads.

### Modules and sensors

These are bought separately; only the ESP32 module is needed to start, the rest as you want them:

| Part | Notes |
|---|---|
| Waveshare ESP32-S3-POE-ETH-M (SKU 34884) | ESP32-S3-ETH with headers already soldered, plus the PoE module (B). Plugs into J11/J12 |
| TSL2591 breakout, **original Adafruit layout** (19 x 16.5 mm, two holes) | Sky brightness (SQM). The lid sled fits the original Adafruit board and its clones, **not** the larger STEMMA QT version. A second one behind a narrow lens is the optional SQM-L, on the I2C-2 port (J13) |
| MLX90614 breakout, **GY-906 with the "A" can** (MLX90614 AAA or BAA, 90° field of view) | IR sky temperature, for cloud detection. The lid bore is sized for the 8.2 mm "A" can, not the taller 35° "CC" can |
| BME280 breakout, 3.3 V, the **13 x 10 mm** board (for example GYBMEP) | Temperature, humidity and pressure. Its mount fits that board size |
| GPS: NEO-6M board (GY-NEO6MV2) with its patch antenna | Optional: location and time |
| Hydreon RG-15 | Optional rain gauge; the board feeds it 12 V. See [RG-15](rg15.md#eth-tht-rev-a-board) |
| Wind head (hall anemometer and AS5600 vane, GX16-5 plug) | Optional, on the 5-way wind terminal J9. See [Wind](wind.md#eth-tht-rev-a-board) |
| SSD1306 128 x 64 I2C OLED | Optional, on the spare I2C port J6 (`I2C SPARE`). See [OLED display](../user-guide/display.md) |
| PoE switch or injector (802.3af), or a 12 V DC supply | Power: PoE through the Ethernet cable, or 12-13.8 V into J1 |

The I2C sensor ports (J3, J4, J5, J6, J13) all have the same pinout: **1 GND, 2 3V3, 3 SDA, 4 SCL**. The
GPS port J7 is **1 GND, 2 3V3, 3 GPS TX, 4 GPS RX** and AUX J10 is **1 GND, 2 3V3, 3 IO39, 4 IO40**.

!!! tip "Crimp by signal name, not by pin position"
    Breakout boards put their pins in different orders (a GY-906 and a GY-NEO6MV2 don't agree with each
    other or with the board). Crimp each lead by the **name printed on the breakout** (VIN/VCC, GND, SDA,
    SCL) into the housing position that has that signal on the board: 1 GND, 2 3V3, 3 SDA, 4 SCL. For the
    GPS, its **TX** goes to J7 pin 3 and its **RX** to pin 4. Never give a sensor 5 V.

---

## 3. Print the enclosure

The Stevenson-screen enclosure is on Printables:
[SQMeter v2 sky quality meter Stevenson screen enclosure](https://www.printables.com/model/1964155-sqmeter-v2-sky-quality-meter-stevenson-screen-encl)
(licence CC BY-NC-SA 4.0). Print the **THT** box, lid (one or two lens sockets) and lid gasket, which are
sized for this 140 x 100 mm board; the louvres, base, sensor sleds, lens caps, lens washers and grommets
are shared with the other boards. Print the rigid parts in PETG or ASA and the gaskets, washers and
grommets in TPU (85-95A). If you have an RG-15, print the **RG-15 pole clamp** from the same listing too.
The listing has the print settings.

<div class="sqm-gallery" markdown>
<figure markdown="span">
  ![Render of the assembled enclosure: a rectangular box with a lid on top holding two blue lens caps, four stacked louvres below it and a base plate at the bottom with a pole socket](images/enclosure-assembled.webp){ loading=lazy }
  <figcaption>Assembled, with the 2-lens lid</figcaption>
</figure>
<figure markdown="span">
  ![Exploded render of the enclosure, top to bottom: two lens caps, their washers and lenses, the lid, the lid gasket with the sensor sleds, the box with the board inside, four louvres and the base](images/enclosure-exploded.webp){ loading=lazy }
  <figcaption>Exploded: lens caps, lid, gasket, box, louvres, base</figcaption>
</figure>
<figure markdown="span">
  ![Cross-section render of the enclosure: the board sits on posts inside the box, the sensors are under the lid, the four louvres are held on threaded rods between the box floor and the base, and the pole socket is under the base](images/enclosure-section.webp){ loading=lazy }
  <figcaption>Section: board in the box, louvres on the rods</figcaption>
</figure>
<figure markdown="span">
  ![Render of the THT box on its own, from above: the lid flange with eight screw holes and a gasket groove, two board posts and a BME280 post inside, and three grommet holes in the floor](images/enclosure-box-tht.webp){ loading=lazy }
  <figcaption>The THT box, sized for the 140 x 100 mm board</figcaption>
</figure>
</div>

### The parts in 3D

Drag to turn a part, scroll or pinch to zoom. These are the same parts as on Printables, converted for
the web: print from the Printables files, not these.

<div class="sqm-model">
<model-viewer src="../models/enclosure-box-tht.glb" alt="3D model of the THT box: an open-topped box with a screw flange round the rim" camera-controls auto-rotate rotation-per-second="20deg" camera-orbit="30deg 60deg auto" shadow-intensity="0.8" exposure="0.9" interaction-prompt="none" loading="lazy"></model-viewer>
<div class="sqm-model-parts" role="group" aria-label="Part to show">
<button type="button" aria-pressed="true" data-src="../models/enclosure-box-tht.glb" data-alt="3D model of the THT box: an open-topped box with a screw flange round the rim">Box (THT)</button>
<button type="button" aria-pressed="false" data-src="../models/enclosure-lid-2lens-tht.glb" data-alt="3D model of the 2-lens THT lid: a flat plate with two lens sockets and eight screw holes">Lid (2-lens, THT)</button>
<button type="button" aria-pressed="false" data-src="../models/enclosure-louvre.glb" data-alt="3D model of one louvre: a sloped rectangular ring with four holes for the rods">Louvre</button>
<button type="button" aria-pressed="false" data-src="../models/enclosure-base.glb" data-alt="3D model of the base: a plate with holes for the field connectors and a socket underneath for the pole">Base</button>
</div>
<p>Files: <a href="../models/enclosure-box-tht.glb">box</a>, <a href="../models/enclosure-lid-2lens-tht.glb">lid</a>, <a href="../models/enclosure-louvre.glb">louvre</a>, <a href="../models/enclosure-base.glb">base</a> (GLB). The print files are on <a href="https://www.printables.com/model/1964155-sqmeter-v2-sky-quality-meter-stevenson-screen-encl">Printables</a>.</p>
</div>

### Enclosure parts list

Brass heat-set inserts and metal screws throughout (never nylon). Quantities are for the **2-lens** lid
(SQM + SQM-L); the 1-lens lid needs one TSL2591 sled fewer (2 fewer M3 and 2 fewer M2.5 inserts and
screws).

| Qty | Insert | Screw | Where |
|---|---|---|---|
| 8 | M5 | M5 x 16 countersunk | Lid to box (the THT lid has 8) |
| 4 | M3 | M3 x 6 | Board to the box's printed posts |
| 4 (2 per sled) | M3 | M3 x 14 | TSL2591 sleds to the lid |
| 2 | M3 | M3 x 10 | MLX90614 sled to the lid |
| 2 | M3 | M3 x 8 | BME280 mount to the box |
| 4 (2 per sled) | M2.5 | M2.5 x 6 button head | TSL2591 to its sled |
| 1 | M2.5 | M2.5 x 6 | BME280 to its mount |
| 4 | M2.5 | M2.5 x 5 | GPS board to the lid posts |
| 4 | M4 | 4x M4 threaded rod, with M4 nuts and washers | Louvre stack: the rods screw into the box floor |
| 2 | M4 | 2x M4 grub screws | Pole clamp on a 25 mm pole |

That is **8 M5, 12 M3, 9 M2.5 and 6 M4 inserts** in all (4 M4 for the louvre rods, 2 for the pole
clamp). The RG-15 pole clamp needs its own **2x M5 inserts with 2x M5 x 12-16 bolts and washers**, and
**4x M4 inserts with 4x M4 x 12 socket-head bolts**.

Also needed:

| Qty | Part | Notes |
|---|---|---|
| 1 per lens socket | Collimator lens, **PATIKIL 15° PMMA, 20 x 11 mm** | Sits in each lens cap, concave face up |
| 1 | **M12 membrane vent** (PTFE) | In the box floor: stops condensation |
| 1 | Neutral-cure silicone | Round each lens rim and the MLX90614 can. Not acetic-acid bathroom silicone, which corrodes the board while it cures |
| 1 | Threadlocker (medium) | A drop on the louvre rods where they go into the inserts |
| 1 | M23 RJ45 panel coupler (CAT6A), GX16 4-pin (RG-15), GX16 5-pin (wind) and GX12 2-pin (12 V) panel connectors | The field connectors on the base; take only the ones you use. Pinouts and genders: [Field connectors](field-connectors.md) |
| | Short patch leads | From each field connector up into the box through the floor grommets |

See [Enclosure](enclosure.md).

---

## 4. Tools

- A temperature-controlled soldering iron with a fine tip (for the SMD LED), solder and flush cutters
- A JST-XH crimper (for example the IWISS SN-01BM) for the sensor leads, or buy pre-crimped JST-XH leads
  and skip the crimping
- A heat-set insert tip for the soldering iron, for the enclosure
- A small flat screwdriver for the Phoenix terminals and a 7 mm nut driver for the louvre rods
- A multimeter, to check the supply rails at the test points before the module goes in
- A bench 12 V supply, ideally with a current limit, for the first power-up

---

## 5. Solder the board

The silkscreen marks polarity and pin 1 on every part. Keep the
[Interactive BOM / placement guide](files/SQMeter-Hardware-ETH-THT-revA-ibom.html) open while you
work: it shows where each value goes and marks pin 1 on every part. In this order:

1. **D20, the SMD status LED, first**, while nothing taller is in the way. Its cut corner (pin 3, VSS)
   goes on the cut corner of the silk outline; pin 1 (VDD) is top-left at the silk dot. Tack one pad,
   check it sits flat and square, then solder the rest. If you haven't got the LED, leave it off.
2. **Low parts**: resistors (R17, the 2.2 R 1 W, is the larger one), the axial diodes (the band is the
   cathode, match the silk) and the L3 choke.
3. **Ceramic capacitors**, the **test points** and the two **tactile switches** (SW1 BOOT, SW2 RESET).
4. **JST-XH headers** (matching the silk outline), the **1x5 J14 header** and the **1x3
   JP1/JP2 headers** cut from the 1x40 strip.
5. **Electrolytic capacitors** (the long lead and the + mark go to the + on the silk; the stripe is the
   negative lead) and the **PTC fuses**.
6. **Tall parts**: the Phoenix headers J1, J8 and J9 (flush and square to the board edge), U1 (R-78E)
   and U9 (TMR 0512, pin 4 is missing, so it only fits one way).
7. **The two 1x20 female sockets** J11 and J12. Plug them onto the module's pins so they line up, tack one
   pin at each end, then lift the module out and solder the rest.
8. **Jumpers**: put both caps on JP1 and JP2 on the **BUS1** side (`cap on BUS1 side = default`). That
   puts the wind vane on the main I2C bus, which is the only one the current firmware supports. Once the
   build is working, fix the caps with a dab of hot glue or nail varnish.

### First power, without the module

!!! warning "12 V input limits"
    Feed J1 with **12 to 13.8 V DC**: **pin 1 = +12 V, pin 2 = GND**. **Never 24 V**: the input TVS (D1,
    P6KE18CA, 15.3 V standoff) starts conducting at about 17 V and will overheat and fail short on a 24 V
    supply. A reversed supply is blocked by D2, but check the polarity anyway.

With the module **out** and nothing plugged into the ports, put 12 V on J1 (with a current limit of about
200 mA if your supply has one) and measure against TP8 (GND):

| Test point | Expect | What it is |
|---|---|---|
| TP6 | about 11.6 V (your supply less about 0.4 V) | 12 V after the fuse, TVS and reverse-polarity diode |
| TP3 | 5.0 V | The R-78E's 5 V output |
| TP5 | about 11 V | The RG-15 feed after its filter and fuse F2 |

**Check TP5 before you ever connect the RG-15.** If TP3 isn't 5 V or TP5 isn't about 11 V, stop and look
for a part in the wrong way round before going further.

### Fit the module

Power off. Plug the **Waveshare ESP32-S3-ETH + PoE module** into J11/J12 with its **RJ45 and PoE end
toward the silk arrow `<- RJ45 + PoE this end`**, so module pin 1 is in socket pin 1: the `IO` labels
printed at the ends of the sockets match the module's own pin labels. Every pin must be in a
socket, none hanging over the end. Power up on 12 V again: TP1 now reads 3.3 V.

### Mount the board

- **In the enclosure**: 4x **M3 x 6** screws through the board's corner holes into the M3 inserts on the
  box's 14 mm printed posts. No standoffs.
- **On the bench**: the M3 x 10 mm **brass** standoffs and M3 x 6 screws in the hand BOM keep the
  underside off the bench. They're not used in the enclosure.

---

## 6. Wire the field connectors

The board's field terminals are pluggable Phoenix connectors; the screw-terminal plugs come with the
basket. Their pinouts, from the board:

| Terminal | Pins |
|---|---|
| **J1** 12 V in (5.08 mm) | 1 +12 V, 2 GND |
| **J8** RG-15 (3.5 mm) | 1 GND, 2 V+ (12 V out to the RG-15), 3 RG TX (the RG-15's serial out, into GPIO16), 4 RG RX (the RG-15's serial in, from GPIO15) |
| **J9** wind (3.5 mm, GX16-5 order) | 1 3V3, 2 GND, 3 SPD, 4 SDA, 5 SCL |

**RG-15**: J8 pin 1 to RG-15 J2 pin 1 (GND), pin 2 to J2 pin 2 (V+), pin 3 to J2 pin 4 (serial out),
pin 4 to J2 pin 5 (serial in). The RG-15 gets **12 V** here: never connect anything to its J2 pin 8 (a
bare 3.3 V input). See [RG-15](rg15.md#eth-tht-rev-a-board).

**Wind head**: J9 follows the GX16-5 wind head's pin order. SPD is the hall anemometer, read on **GPIO2**
with a 10 k pull-up on the board (and a 1 k + 100 nF filter). SDA and SCL go to the main I2C bus through
JP1/JP2 (BUS1 side), where the AS5600 vane answers at `0x36`. See [Wind](wind.md#eth-tht-rev-a-board).

### Panel connectors on the enclosure base

The GX12 (12 V), GX16 (RG-15, wind) and RJ45 panel connectors on the base follow one standard: each a
different size or pin count, pin order 1:1 with the board terminal, and the female half on the side that
supplies power. Their pinouts, and the RG-15 cable's gauge end, are on [Field connectors](field-connectors.md).
Mate and unmate the GX connectors only with the power off.

---

## 7. Assemble the enclosure

Set all the inserts with the iron first. Then, following the listing:

- Lens: a bead of neutral-cure silicone round the lens rim where it meets the cap lip, lens in the cap
  (concave face up), the TPU lens washer under the cap's flange, and screw it home.
- MLX90614: wipe silicone round the can, press it into its bore, wipe the window clean and let it cure for
  a day with the lid open.
- **Cover the GPS module's PPS LED** (it blinks once a second) with a dot of black tape or paint, and any
  other LED inside the box: any light inside leaks into the sky reading.
- Louvres: screw the M4 rods into the box-floor inserts with a drop of threadlocker, slide on the louvres
  and the base, and tighten a washer and nut on each rod from below with a 7 mm nut driver.

---

## 8. Flash the firmware

This board needs the **ESP32-S3-ETH** firmware. The [browser flasher](../getting-started/usb-flash.md) is
for the classic ESP32 boards only, so flash it with `esptool`: see
[Flashing → ESP32-S3-ETH](../getting-started/flashing.md#esp32-s3-eth-eth-tht-board) for the files, the
command and the two ways to connect (the module's USB-C with **PoE unplugged**, or a 3.3 V serial adapter
on J14 with BOOT and RESET).

A fresh ESP32-S3-ETH firmware already uses this board's pins
([board defaults](../user-guide/configuration.md#full-configuration-reference)): I2C on GPIO 17/18, I2C-2
on 41/42, GPS 47/48, RG-15 16/15, anemometer 2.

---

## 9. First boot and setup

- Power it (PoE, or 12 V on J1). It opens the **SQM-Setup** WiFi hotspot: join it and give it your 2.4 GHz
  WiFi. See [First Boot](../getting-started/first-setup.md). (Ethernet isn't used yet.)
- Turn on the sensors you've fitted in **Settings → Sensors**. A second TSL2591 on the I2C-2 port (the
  SQM-L) is only read once you switch on **Use SQM-L** (`sky.sqmlEnabled`) in **Settings → Sensors → Sky
  sensors**: the I2C-2 pins are already set on this board. See
  [Second sky sensor](../getting-started/hardware.md#second-sky-sensor-sqm-l-optional).
- The on-board **status LED (D20, GPIO38) isn't driven by the firmware yet**, so it stays dark. That is
  expected.

The other wiring pages ([Hardware Setup](../getting-started/hardware.md), [Assembly](assembly.md)) describe
the classic ESP32 DevKit breadboard build; their GPIO numbers don't apply to this board.
