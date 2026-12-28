# Feature Specification: Status LED

**Feature Branch**: `feat/status-led-settings`
**Created**: 2026-12-27
**Status**: Implemented

## Summary

The ETH-THT board carries an addressable RGB status LED (WS2812B on GPIO38, SQMeter-hardware). The firmware drives it with the board's health: green slow pulse when healthy, amber when a sensor is offline, red for unsafe weather or a power-loss restart. Because it sits beside the sky sensor, it is dim and, by default, lit only for 5 minutes after start-up and in daylight. The owner can choose when it lights, set its brightness and play a test sequence from Settings.

## User Scenarios & Testing

### User Story 1 - See the board's health (P1)

1. **Given** any ETH-THT board, **When** it powers on, **Then** the LED shows blue from the start of boot until the first sensor check (a few seconds), never a false amber.
1. **Given** an ETH-THT board with every sensor reading, **When** it starts, **Then** the LED pulses green for 5 minutes, then stays dark at night and pulses green in daylight.
2. **Given** a sensor that is missing, **Then** the LED shows amber while lit; missing data never shows red.
3. **Given** rain, cloud, wind, humidity or dew point making it unsafe, **Then** the LED shows red while lit; a bright daytime sky alone does not.
4. **Given** the last restart was a brownout, **Then** the LED shows red for the first 5 minutes.
5. **Given** no location is set, **Then** after the first 5 minutes Auto keeps the LED dark (day or night can't be told).

### User Story 2 - Choose when it lights and how bright (P2)

1. **Given** Settings → Device → Status LED, **When** the owner picks Always on, **Then** it lights day and night and the card warns "Uses light at night".
2. **When** the owner picks Always off, **Then** it never lights and Brightness is muted.
3. **When** the owner sets Brightness 1 to 100 %, **Then** every colour scales with it; 0 or 101 is refused with "Status LED: brightness must be 1 to 100%".
4. **Given** a board without the LED, **Then** the card is hidden.

### User Story 3 - Test the LED (P3)

1. **When** the owner presses Test LED, **Then** the LED shows green, amber, red, blue and white for 1.2 s each at the set brightness, whatever the mode, then returns to normal.
2. **Given** a board without the LED, **Then** `POST /api/led/test` answers 409 "This board has no status LED".

## Requirements

- **FR-001**: Settings `statusLed.mode` (`auto`, `on`, `off`; default `auto`) and `statusLed.brightness` (1-100 %, default 12). Older settings without the section load the defaults; an unknown mode is refused.
- **FR-002**: `/api/status` `board.statusLed` reports what the LED shows (`none`, `off`, `starting`, `healthy`, `sensorOffline`, `noNetwork`, `unsafe`, `powerLoss`); `board.i2c` and `board.i2c2` list the hex addresses found on each I2C bus at boot.
- **FR-003**: `POST /api/led/test` (auth when enabled) plays the test sequence from the loop task.
- **FR-004**: The LED stays off if a sensor is set on its pin; the LED is driven low with an all-off frame at boot.

## Success Criteria

- **SC-001**: An owner can tell healthy, sensor offline and unsafe apart from across the room within the first 5 minutes after start-up.
- **SC-002**: In Auto with a location set, the LED gives no light between dusk and dawn after the first 5 minutes.

## Assumptions

- The LED is the WS2812B-class part on GPIO38 of the ETH-THT carrier; other boards report `none`.
- Daylight comes from the same sun-position night state the display and alerts use.
