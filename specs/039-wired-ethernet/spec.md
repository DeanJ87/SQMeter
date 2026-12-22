# Feature Specification: Wired Ethernet on the ESP32-S3-ETH

**Feature Branch**: `feat/ethernet`
**Created**: 2026-12-22
**Status**: Implemented

## Summary

The ETH-THT board's Waveshare ESP32-S3-ETH has a W5500 Ethernet chip, and PoE can power the board through the same cable. Until now the firmware didn't drive the chip, so the board could only join a network over WiFi. With this feature, the ESP32-S3-ETH builds use the cable when one is plugged in, and WiFi becomes the fallback. Nothing needs setting.

## User Scenarios & Testing

### User Story 1 - Plug in a cable (P1)

An owner mounts the board at the telescope on a PoE cable and reaches it without setting up WiFi.

**Acceptance Scenarios**:

1. **Given** an ESP32-S3-ETH with no saved WiFi network, **When** a cable to a DHCP network is plugged in, **Then** the device takes an address under its hostname, answers on it (web UI, Alpaca, mDNS) and the setup hotspot closes once nobody is using it.
2. **Given** a device on both cable and WiFi, **When** it sends alerts, publishes MQTT or syncs time, **Then** it uses the cable (the default route) and the dashboard shows the cable's address.
3. **Given** a device on the cable whose saved WiFi network is out of range, **When** time passes, **Then** it never restarts, and never resets WiFi, to rejoin that network.

### User Story 2 - The cable goes (P2)

1. **Given** a device on the cable with WiFi joined, **When** the cable is unplugged, **Then** WiFi becomes the default route and the device stays reachable.
2. **Given** a device on the cable only, **When** the cable is unplugged, **Then** WiFi recovery (spec 014) resumes as on any board.

### User Story 3 - See the link (P3)

1. **Given** an ESP32-S3-ETH, **Then** System shows an Ethernet card (status: connected, getting an address, or no cable; then the address, link speed and MAC), and the dashboard's Device & Network card shows an Ethernet row.
2. **Given** any other board, **Then** neither shows anything about Ethernet.

### Edge Cases

- No chip answers at start-up (a different board running the S3-ETH build): log it, report `present: false`, and carry on with WiFi.
- A cable that links but gets no DHCP lease: status "Getting an address"; WiFi stays the route.

## Requirements

- **FR-001**: The ESP32-S3-ETH builds (standard and Bluetooth) MUST start the W5500 at boot (CS 14, SCK 13, MOSI 11, MISO 12, INT 10, RST 9) with DHCP and the device's hostname. Other builds MUST be unchanged.
- **FR-002**: While the cable has an IPv4 address, it MUST be the default route and the device's reported address (display, logs, dashboard).
- **FR-003**: Every "is the device online" check (alerts, language download, settings dependencies, time, MQTT, mDNS, OTA) MUST count the cable as online.
- **FR-004**: While the cable has an address, WiFi recovery MUST NOT reset WiFi or restart the device, and an unused setup hotspot MUST close.
- **FR-005**: `/api/status` MUST include `ethernet` {present, link, connected, ip, mac, speedMbps, fullDuplex} on every board.
- **FR-006**: System and the dashboard MUST show the Ethernet status only on boards that have it, using the existing card and row patterns (no new settings).

## Success Criteria

- **SC-001**: An ESP32-S3-ETH with only a cable is reachable at its DHCP address and at `<hostname>.local` within 10 s of boot.
- **SC-002**: Classic ESP32 builds keep their flash use (no Ethernet code linked).

## Assumptions

- DHCP only for now; a static address for the cable is a later setting.
- The UI reuses the WiFi card's rows (status, address, MAC) and a Pill on the dashboard, so it has no mockup.
- The board's ACT/LINK LEDs are wired lit-when-no-link (Waveshare schematic, L4/L5), so the firmware can't turn them off.
