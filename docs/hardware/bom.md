# Bill of Materials

!!! tip "ETH-THT rev A board"
    The hand-assembly BOM for the through-hole ETH-THT rev A board, with a parts basket, is on
    [Build & order](build-and-order.md).

!!! note "Coming soon"
    A machine-generated BOM will be published here from the SQMeter-Hardware repository. The BOM will be exported from KiCad and published as a CSV (and optionally as a human-readable HTML page) via the hardware repo's CI pipeline. It will not be manually maintained here.

---

## Key components (classic breadboard build)

A rough component list for the **classic ESP32 DevKit breadboard build** ([Hardware Setup](../getting-started/hardware.md)),
not a complete BOM. For the ETH-THT rev A board use its [hand BOM and parts basket](build-and-order.md#2-buy-the-parts),
and for the enclosure hardware the [enclosure parts list](build-and-order.md#enclosure-parts-list).

| Component | Description | Notes |
|-----------|-------------|-------|
| ESP32 | 38-pin dev board (e.g. DOIT ESP32 DEVKIT V1) | Or equivalent 30-pin |
| TSL2591 | High-dynamic-range light sensor breakout | Adafruit or equivalent |
| BME280 | Temperature / humidity / pressure breakout | 3.3 V version |
| MLX90614 | IR thermometer breakout | GY-906 or equivalent |
| GPS module | u-blox NEO-6M or compatible | Optional |

---

## Where to buy

Common suppliers for the sensor breakouts: Adafruit, SparkFun, AliExpress, LCSC.

The full BOM with supplier links and part numbers will be in the generated artifact from SQMeter-Hardware.

---

## BOM generation strategy

The hardware repo CI will:

1. Export `bom.csv` from KiCad during the build
2. Optionally generate `bom.html` (human-readable interactive BOM via InteractiveHtmlBom)
3. Publish both as GitHub Release assets on SQMeter-Hardware
4. This docs page will link to those assets once the hardware repo is live
