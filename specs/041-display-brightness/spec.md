# Feature Specification: Display brightness as a percentage

**Feature Branch**: `feat/display-brightness`
**Created**: 2026-12-28
**Status**: Implemented

The OLED display (spec 031) had three brightness levels by day and forced the panel's lowest contrast
at night. On a travel rig the owner needs to set the screen exactly, and to turn it off, without
turning the display feature off.

## User Scenarios & Testing

### User Story 1 - Set the screen brightness (Priority: P1)

The owner sets Brightness from 0 to 100 % in Settings → Device → Display. The screen uses that level
by day and at night.

**Acceptance Scenarios**:

1. **Given** brightness 50 %, **When** night falls, **Then** the screen stays at 50 % (night layout and
   night timeout are unchanged).
2. **Given** brightness 0 %, **When** the display would light, **Then** the screen stays off.
3. **Given** brightness 101, **When** saved, **Then** it is refused with `Display: brightness must be 0
   to 100%`.

### User Story 2 - Old settings keep working (Priority: P1)

Settings saved by earlier firmware with `low`, `medium` or `high` load as 6, 50 and 100 %.

## Requirements

- **FR-001**: `display.brightness` is an integer 0 to 100 (default 50), written back as a number.
- **FR-002**: The panel contrast is the brightness scaled to 0-255, day and night; at 10 % and below
  the panel also uses its lowest drive level (VCOMH).
- **FR-003**: 0 % keeps the screen off; the display feature, its detection and its pages stay as they
  are.
- **FR-004**: `low`, `medium` and `high` are accepted on input and map to 6, 50 and 100.
- **FR-005**: The web UI shows a percentage field with the hint that 0 % turns the screen off.

## Success Criteria

- **SC-001**: A brightness set in the UI is the brightness seen at night.
- **SC-002**: Every configuration saved by a released firmware still loads.
