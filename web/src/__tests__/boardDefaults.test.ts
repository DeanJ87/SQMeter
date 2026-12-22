import { describe, expect, it } from 'vitest';
import fixture from '../../../test/fixtures/board-defaults.json';
import { getConfigValidationErrors } from '../validation/configSchema';
import { CLASSIC_GPIOS, CLASSIC_WAKE_GPIOS, parsePinRanges } from '../validation/gpio';

// Every board's fresh config, with features off and on, as the device makes
// it (test/fixtures/board-defaults.json, written by test/test_board_fixture).
// The settings page must accept each one: it once checked pins against a
// classic-ESP32 list, so an S3 board could never save its own defaults.

interface BoardEntry {
  id: string;
  gpios: string;
  wakeGpios: string;
  defaults: Record<string, unknown>;
  everythingOn: Record<string, unknown>;
}

const boards = (fixture as { boards: BoardEntry[] }).boards;
const byId = (id: string) => boards.find((b) => b.id === id)!;
// A fresh device has no WiFi saved, so a blank network is allowed (spec 011 FR-009).
const pins = (b: BoardEntry) => ({ board: { gpios: b.gpios, wakeGpios: b.wakeGpios }, savedSsid: '' });
const withPin = (config: Record<string, unknown>, section: string, key: string, pin: number) => ({
  ...config,
  [section]: { ...(config[section] as object), [key]: pin },
});

describe('board defaults pass the settings page', () => {
  it('covers every board', () => {
    expect(boards.map((b) => b.id)).toEqual(['esp32dev', 'esp32s3-eth', 'esp32s3-zero']);
  });

  for (const board of boards) {
    for (const scenario of ['defaults', 'everythingOn'] as const) {
      it(`${board.id} ${scenario}, with the board's pins`, () => {
        expect(getConfigValidationErrors(board[scenario], pins(board))).toEqual({});
      });
      it(`${board.id} ${scenario}, before the board is known`, () => {
        expect(getConfigValidationErrors(board[scenario], { savedSsid: '' })).toEqual({});
      });
    }
  }

  it('the classic lists match the device', () => {
    expect(byId('esp32dev').gpios).toEqual(CLASSIC_GPIOS);
    expect(byId('esp32dev').wakeGpios).toEqual(CLASSIC_WAKE_GPIOS);
  });
});

describe('pins follow the board', () => {
  it('reads the range text the device sends', () => {
    expect(parsePinRanges('0-2,5,7-8')).toEqual([0, 1, 2, 5, 7, 8]);
    expect(parsePinRanges('')).toEqual([]);
  });

  it('a classic ESP32 refuses an S3-only pin', () => {
    const board = byId('esp32dev');
    const errors = getConfigValidationErrors(withPin(board.defaults, 'gps', 'rxPin', 47), pins(board));
    expect(errors['gps.rxPin']).toBeDefined();
  });

  it("the S3-ETH refuses the W5500's pins", () => {
    const board = byId('esp32s3-eth');
    for (const pin of [9, 10, 11, 12, 13, 14]) {
      const errors = getConfigValidationErrors(withPin(board.defaults, 'sensor', 'i2cSDA', pin), pins(board));
      expect(errors['sensor.i2cSDA']).toBeDefined();
    }
  });

  it("names the board's own pins in the message", () => {
    const board = byId('esp32s3-eth');
    const errors = getConfigValidationErrors(withPin(board.defaults, 'gps', 'rxPin', 99), pins(board));
    expect(errors['gps.rxPin']).toContain('48');
    expect(errors['gps.rxPin']).toContain('0-8, 15-18, 38-48');
  });
});
