# Assembly

!!! tip "ETH-THT rev A board"
    The assembly sequence for the through-hole ETH-THT board (soldering order, module orientation,
    jumpers, first power checks) and the enclosure is on [Build & order](build-and-order.md#5-solder-the-board).

!!! note "Coming soon"
    A fuller assembly guide with photos will be published here.

---

## What to expect

The assembly guide will cover:

- **PCB assembly** — soldering notes with photos
- **Through-hole and headers** — GPS header, programming header, sensor connectors
- **Enclosure assembly** — heat-set insert installation, PCB mounting, lid closure
- **Cable routing** — power input, GPS antenna (if used)
- **First power-on** — what to expect before firmware is flashed

---

## Building today (breadboard)

You can use SQMeter without a PCB. Wire the sensors to a classic ESP32 dev board over I2C (these GPIO numbers are for the classic board, not the ETH-THT board):

| Sensor | SDA | SCL | VCC | GND |
|--------|-----|-----|-----|-----|
| TSL2591 | GPIO 21 | GPIO 22 | 3.3 V | GND |
| BME280 | GPIO 21 | GPIO 22 | 3.3 V | GND |
| MLX90614 | GPIO 21 | GPIO 22 | 3.3 V | GND |

All three sensors share the same I2C bus. Default pins are GPIO 21 (SDA) and GPIO 22 (SCL) — both are configurable in the web UI under Settings → Sensors.

An optional second TSL2591 with a narrow lens (the SQM-L) needs its own bus, because its address
is fixed: see [Second sky sensor](../getting-started/hardware.md#second-sky-sensor-sqm-l-optional).

See [Hardware Setup](../getting-started/hardware.md) for the full wiring diagram.
