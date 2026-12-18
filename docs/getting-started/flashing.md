---
description: "Flash SQMeter firmware onto an ESP32 or the ESP32-S3-ETH board with esptool: the release files, standard or Bluetooth build, and the flash memory map."
---

# Flashing Your Device

Flash your ESP32 over USB once; after that it updates over WiFi from its Updates page.

The quickest way is the [browser flasher](usb-flash.md): plug the ESP32 in, pick the build and click Install. This page covers the same thing with `esptool` on the command line.

!!! info "ETH-THT board (ESP32-S3-ETH)"
    The files and commands below are for the classic ESP32 boards. The ETH-THT board's ESP32-S3-ETH
    module has its own files, offsets and connection rules: see
    [ESP32-S3-ETH](#esp32-s3-eth-eth-tht-board).

!!! note "Moving from v0.2 to v0.3 or later"
    v0.3 uses a new partition layout (more room for firmware), so a device on v0.2 moves to it with one USB flash. Your settings, WiFi included, are kept. See [One-time USB flash](usb-flash.md).

---

## What's in a Release

| File | What it's for |
|------|---------------|
| `sqmeter-l2-usb-standard-vX.Y.Z.zip` | **USB flash, standard build**: every part plus the `esptool` command |
| `sqmeter-l2-usb-ble-vX.Y.Z.zip` | **USB flash, Bluetooth build** |
| `sqmeter-l2-firmware-vX.Y.Z.bin` | Over-the-air update (standard build) |
| `sqmeter-l2-ble-firmware-vX.Y.Z.bin` | Over-the-air update (Bluetooth build) |
| `sqmeter-l2-littlefs-vX.Y.Z.bin` | The web UI, for both builds |
| `sqmeter-i18n-*` | Language files the device downloads |

`l2` is the partition layout the files are for. The device refuses an update file made for a different layout or the other build.

### Standard or Bluetooth build?

| Build | Choose it if |
|---|---|
| Standard | You don't need Bluetooth - recommended |
| Bluetooth | You want the phone alarm or BLE broadcasts ([Bluetooth](../user-guide/ble.md)) |

Both builds use the same partition layout, so you can switch between them with a USB flash and keep your settings.

---

## Flash with esptool

Install `esptool`:

```bash
pip install esptool
```

Unzip the USB package for your build and, from that folder:

```bash
esptool.py --chip esp32 --port PORT --baud 460800 write_flash \
  0x1000 bootloader.bin 0x8000 partitions.bin 0xE000 boot_app0.bin \
  0x10000 firmware.bin 0x390000 littlefs.bin
```

The same command is in the package's `FLASH.txt`. Replace `PORT` with your serial port:

=== "macOS / Linux"
    ```
    /dev/cu.usbserial-*   # macOS
    /dev/ttyUSB0          # Linux
    ```

=== "Windows"
    ```
    COM3
    ```

!!! tip "Finding your port"
    ```bash
    esptool.py --chip esp32 chip_id
    ```
    esptool will scan and print the detected port.

!!! note "Settings are kept"
    Nothing is written between `0x9000` and `0xDFFF`, where the device keeps its settings and WiFi
    credentials. Don't run `erase_flash` unless you want to start again from the setup hotspot.

---

## Flash Memory Map

The same for both builds:

| Partition | Offset | Size | Contents |
|-----------|--------|------|----------|
| nvs | `0x9000` | 20 KB | Settings, WiFi credentials |
| otadata | `0xE000` | 8 KB | Which app slot boots |
| app0 | `0x10000` | 1.75 MB | Firmware |
| app1 | `0x1D0000` | 1.75 MB | The other firmware slot (over-the-air updates) |
| spiffs | `0x390000` | 448 KB | Web UI and language file (LittleFS) |

---

## ESP32-S3-ETH (ETH-THT board)

The [ETH-THT rev A board](../hardware/build-and-order.md) carries a Waveshare ESP32-S3-ETH module,
which needs its own firmware: a different chip (`esp32s3`), 16 MB of flash and its own partition layout.
The browser flasher on [One-time USB flash](usb-flash.md) is for the classic ESP32 only; flash the S3
with `esptool`.

!!! warning "Pre-release only for now"
    The ESP32-S3-ETH files are only in the **pre-releases** (v0.4.0-alpha.2 at the time of writing), not
    in the release GitHub marks *Latest*. Open the
    [releases page](https://github.com/DeanJ87/SQMeter/releases) and take the newest release that has
    `sqmeter-esp32s3-eth-*` files.

| File | What it's for |
|------|---------------|
| `sqmeter-esp32s3-eth-usb-standard-vX.Y.Z.zip` | **USB flash, standard build**: every part plus the `esptool` command in `FLASH.txt` |
| `sqmeter-esp32s3-eth-usb-ble-vX.Y.Z.zip` | **USB flash, Bluetooth build** |
| `sqmeter-esp32s3-eth-firmware-vX.Y.Z.bin` | Over-the-air update (standard build) |
| `sqmeter-esp32s3-eth-ble-firmware-vX.Y.Z.bin` | Over-the-air update (Bluetooth build) |
| `sqmeter-esp32s3-eth-littlefs-vX.Y.Z.bin` | The web UI, for both builds |

### Connect it

!!! danger "Never plug a computer into the module's USB-C while PoE is live"
    The module ties its USB VBUS straight to the PoE 5 V (the board's silkscreen: **NO PC USB WHILE
    POE IS LIVE**). Unplug the Ethernet/PoE cable before connecting a computer. On 12 V only (J1), or
    on the USB cable alone, a computer is safe.

Either:

- **The module's USB-C**, with PoE unplugged. It appears as `/dev/cu.usbmodem*` (macOS),
  `/dev/ttyACM0` (Linux) or a COM port (Windows); no driver needed. Or
- **The J14 UART header** with a **3.3 V** USB-serial adapter: J14 carries TX (GPIO43), RX (GPIO44), EN,
  IO0 and GND. Connect the adapter's RX to TX, TX to RX and GND to GND; power the board from 12 V or PoE
  (the adapter doesn't power it).

If esptool can't connect, put the chip into download mode by hand: **hold BOOT (SW1), tap RESET (SW2),
release BOOT**. Press RESET after flashing to start the new firmware.

### Flash

Unzip the USB package for your build and run the command from its `FLASH.txt`, adding your port:

```bash
esptool.py --chip esp32s3 --port PORT --baud 460800 write_flash \
  0x0 bootloader.bin 0x8000 partitions.bin 0xE000 boot_app0.bin \
  0x10000 firmware.bin 0xC10000 littlefs.bin
```

As on the classic board, nothing is written between `0x9000` and `0xDFFF`, so settings are kept when you
flash again. After the first USB flash the device updates over WiFi from its Updates page.

| Partition | Offset | Size | Contents |
|-----------|--------|------|----------|
| nvs | `0x9000` | 20 KB | Settings, WiFi credentials |
| otadata | `0xE000` | 8 KB | Which app slot boots |
| app0 | `0x10000` | 6 MB | Firmware |
| app1 | `0x610000` | 6 MB | The other firmware slot (over-the-air updates) |
| spiffs | `0xC10000` | about 3.9 MB | Web UI and language file (LittleFS) |
