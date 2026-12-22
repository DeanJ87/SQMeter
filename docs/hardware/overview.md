---
description: "SQMeter hardware: an ESP32 and I²C sensors (TSL2591, MLX90614, BME280), on the through-hole ETH-THT board or a breadboard."
---

# Hardware Overview

SQMeter is built around an ESP32 and a small set of I2C sensors. There are two ways to build one today:

- the **ETH-THT rev A board**, a through-hole PCB you order bare and hand-solder, with a Waveshare
  ESP32-S3-ETH module, PoE or 12 V power, and ports for every sensor: see [Build & order](build-and-order.md);
- a **classic ESP32 dev board** with breakout sensors on a breadboard or perfboard: see
  [Hardware Setup](../getting-started/hardware.md).

<div class="sqm-gallery" markdown>
<figure markdown="span">
  [![3D render of the ETH-THT rev A board from an angle: through-hole parts, white JST-XH sensor ports along two edges and green screw terminals along the front](images/eth-tht-reva-angle.webp){ loading=lazy }](build-and-order.md#what-it-looks-like)
  <figcaption>The ETH-THT rev A board</figcaption>
</figure>
<figure markdown="span">
  [![Render of the assembled Stevenson-screen enclosure: a box with a two-lens lid on top, four louvres below and a base plate](images/enclosure-assembled.webp){ loading=lazy }](build-and-order.md#3-print-the-enclosure)
  <figcaption>The 3D-printed enclosure</figcaption>
</figure>
</div>

---

## Components

| Component | Role | Interface | Notes |
|-----------|------|-----------|-------|
| ESP32 (ESP32-S3-ETH module on the ETH-THT board, or a classic dev board) | Main MCU, WiFi, web server | — | — |
| TSL2591 | Sky brightness (lux / SQM) | I2C `0x29` | — |
| Second TSL2591, the SQM-L (optional) | Narrow-lens sky brightness | Second I2C bus, `0x29` | Optional — its own bus, as the address is fixed; see [Two sky sensors](../reference/sky-quality.md#two-sky-sensors-sqm-and-sqm-l) |
| BME280 | Temperature, humidity, pressure | I2C `0x76` | — |
| MLX90614 | IR cloud temperature | I2C `0x5A` | — |
| SSD1306 128 × 64 OLED (optional) | Readings at the pier | I2C `0x3C` | Optional — the spare I2C port J6 (`I2C SPARE`) on the ETH-THT board, or the main I2C pins; see [OLED display](../user-guide/display.md) |
| GPS module (optional) | Location and precise time | UART | Optional |
| RG-15 (optional) | Rain detection | UART | Optional — active development |
| Anemometer and wind vane (optional) | Wind speed, gust, direction | Pulse input + I²C (AS5600) | Optional — see [Wind](wind.md) |
| Li-ion pack, charger and MAX17048 fuel gauge (travel board) | Battery power in the field | I2C `0x36` + charger STAT1/STAT2/PG | Optional — see [Travel board](#travel-board-battery) and [Battery](../user-guide/battery.md) |

The ESP32 is the only component with WiFi. On the ETH-THT board (ESP32-S3-ETH) it also has wired Ethernet: plug in a cable and it takes an address by DHCP, and WiFi becomes the fallback (see [First setup](../getting-started/first-setup.md#wired-ethernet-eth-tht-board)). The core sensors talk to it over I²C; the optional GPS and RG-15 use serial (UART), and the wind sensors a pulse input (anemometer) and I²C (the AS5600 vane). The GPS module is optional — NTP can be used for time sync without it. See the [wiring overview](../getting-started/hardware.md) for the default pins.

---

## Travel board (battery)

The travel board (hardware Rev A, SQMeter-Hardware) runs SQMeter from a single-cell Li-ion pack, for
example two matched 18650s in parallel (about 7 Ah), so it can go to a dark site without mains:

| Part | What it does |
|---|---|
| MCP73871 power-path charger | Charges from USB-C at 833 mA and runs the device from USB while it charges; a thermistor stops charging below about 3 °C or above about 44 °C. Its STAT1, STAT2 and PG outputs (open drain, active low) say charging, charged, fault and USB power |
| MAX17048 fuel gauge | Charge (%), cell voltage and charge rate, on the main I2C bus at `0x36`; an ALRT output |
| DW01A + AO3400A protection | Cuts the cell off when it is over-discharged (about 2.4 V), over-charged or shorted |
| Power switch | Turns the device off; charging carries on |

On Rev A the gauge sits on I2C GPIO 8/9, ALRT on GPIO 1 and STAT1/STAT2/PG on GPIO 2/4/5. The firmware
doesn't assume these pins: the gauge is found on the main I2C bus by itself, and the ALRT and charger
pins are set in **Settings → Device → Battery** (all unset by default). Without the charger pins the
charge state comes from the gauge's rate, and *Charged*, *Charging fault* and *No battery* can't be
told. See [Battery](../user-guide/battery.md).

!!! warning "Cells and polarity"
    Use matched, protected cells of the same make, age and charge when putting two in parallel, and
    check the polarity before connecting the pack: a cell connected the wrong way round can damage the
    board.

---

## What you can build today

- **ETH-THT rev A board**: Gerbers, parts basket, enclosure and assembly on [Build & order](build-and-order.md).
- **Without a PCB**: the firmware works fully with off-the-shelf breakouts wired to a classic ESP32 dev
  board over I2C. See [Hardware Setup](../getting-started/hardware.md).
