# PCB

!!! tip "Order the through-hole board"
    The Gerbers for the hand-soldered **ETH-THT rev A** board (140 x 100 mm) are published: see
    [Build & order](build-and-order.md) to order it from JLCPCB, buy the parts and assemble it.

---

## ETH-THT rev A

A carrier board for the Waveshare **ESP32-S3-ETH** module and the SQMeter's sensors:

- **140 x 100 mm, two layers, through-hole only**, made to be ordered bare and hand-soldered with an
  ordinary iron. No pick-and-place or solder paste: the one surface-mount part, the WS2812B status LED
  (D20), has extended pads for an iron.
- The **ESP32-S3-ETH + PoE module** plugs into two 1x20 female sockets. The sensors are **separate
  breakout boards** on JST-XH leads, not on the PCB: they sit in the enclosure lid, where they can see the
  sky.
- **Power**: Power over Ethernet through the module, or **12 V** on a pluggable terminal (J1) with a
  resettable fuse, a TVS, reverse-polarity protection and a 5 V switching regulator (R-78E). The RG-15 gets
  a filtered, fused 12 V: from the 12 V input, or from an isolated 5 V to 12 V converter (TMR 0512) on PoE.
- **Ports**: four I2C ports on the main bus (TSL2591, MLX90614, BME280 and a spare, J6), an I2C-2 port
  for the second TSL2591 (SQM-L), GPS, AUX (GPIO 39/40), and pluggable terminals for the RG-15 (J8) and the
  wind head (J9). The outdoor lines have series resistors and clamp diodes.
- **BOOT and RESET** buttons and a UART header (J14) for flashing, test points on every supply rail, and
  jumpers JP1/JP2 that choose the I2C bus for the wind vane (BUS1, the default).

The firmware doesn't drive the module's wired Ethernet or the D20 status LED yet; the board joins the
network over WiFi.

## Files

| File | Where |
|------|-------|
| Gerbers and drill files (zip) | [Build & order → Downloads](build-and-order.md#downloads) |
| Hand-assembly BOM (CSV) | [Build & order → Downloads](build-and-order.md#downloads) |

---

## Building without a PCB

The firmware works with any classic ESP32 dev board and standard I2C breakout modules. See
[Hardware Setup](../getting-started/hardware.md) for wiring on a breadboard or perfboard.
