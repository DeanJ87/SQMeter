---
description: "SQMeter field connector standard: GX12 12 V, GX16 RG-15 and wind, and the RJ45 coupler on the enclosure base, with pin orders and which half is male or female."
---

# Field connectors

The [Stevenson-screen enclosure](enclosure.md) brings every outside cable in through panel connectors on
its base. Short patch leads run from each one up into the box to the matching terminal on the
[ETH-THT board](build-and-order.md). This page is the standard for those connectors: wire every unit and
every cable the same way.

## The rules

- **Nothing can be cross-plugged.** Every connector differs in size or pin count, so a cable only fits
  its own socket.
- **Pin order matches the board terminal**, so the patch leads are wired 1:1: connector pin 1 to terminal
  pin 1, and so on.
- **The side that supplies power carries the female half**, so live pins are never exposed.

## Pinouts

| Connector | Pin order | Board terminal | Panel (base) | Cable end |
|---|---|---|---|---|
| **12 V in**, GX12 2-pin | 1 +12 V, 2 GND | J1 (1 +12 V, 2 GND) | Male | Female (the supply side) |
| **RG-15**, GX16 4-pin | 1 GND, 2 +12 V, 3 RG-15 TX (data out of the gauge, into GPIO16), 4 RG-15 RX (data into the gauge, from GPIO15) | J8, 1:1 | Female (it powers the gauge) | Male |
| **Wind**, GX16 5-pin | 1 3V3, 2 GND, 3 SPEED, 4 SDA, 5 SCL | J9, 1:1 | Female (it powers the wind head) | Male |
| **Network**, M23 RJ45 coupler | Straight through, T568B at both ends | The module's RJ45, by a standard patch lead | | |

### RG-15 cable, gauge end

The RG-15 cable's GX16 plug is wired to the gauge's own connector, **J2**:

| GX16 pin | Signal | RG-15 J2 pin |
|---|---|---|
| 1 | GND | 1 (GND) |
| 2 | +12 V | 2 (V+) |
| 3 | RG-15 TX | 4 (Serial OUT) |
| 4 | RG-15 RX | 5 (Serial IN) |

Nothing goes to J2 pin 3 (the open-collector output) or **J2 pin 8** (a bare 3.3 V input: never connect
it). See [RG-15](rg15.md#eth-tht-rev-a-board).

### Wind head

The wind head's GX16-5 plug already follows this order (1 3V3, 2 GND, 3 SPEED, 4 SDA, 5 SCL). See
[Wind](wind.md#eth-tht-rev-a-board).

!!! warning "Mate and unmate with the power off"
    GX connectors are screwed on by hand, and their pins can short briefly against the wrong contact
    while the plug is twisted in. Plug and unplug them only with the SQMeter powered off (PoE and 12 V
    both disconnected).

Check each new patch lead and cable with a multimeter, pin by pin against this table, before you connect
a sensor to it.
