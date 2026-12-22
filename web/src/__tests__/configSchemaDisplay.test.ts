import { describe, it, expect } from 'vitest';
import { getConfigValidationErrors } from '../validation/configSchema';
import { mockConfig } from '../mocks/data';
import { CLASSIC_GPIOS, CLASSIC_WAKE_GPIOS } from '../validation/gpio';

// The mock is a classic ESP32: check pins against that board's lists.
const classic = { board: { gpios: CLASSIC_GPIOS, wakeGpios: CLASSIC_WAKE_GPIOS } };
import type { Config, DisplayConfig } from '../types';

// Spec 031: the display settings, with the device's messages (D-45 for the wake button pin).
describe('display settings', () => {
  const withDisplay = (display: Partial<DisplayConfig>, extra: Partial<Config> = {}) =>
    getConfigValidationErrors({ ...mockConfig, ...extra, display: { ...mockConfig.display!, ...display } }, classic);

  it('accepts the defaults and every page once', () => {
    expect(withDisplay({})).toEqual({});
    expect(withDisplay({ pages: ['network', 'sky', 'environment', 'cloud', 'safety', 'gps', 'battery'] })).toEqual({});
  });
  it('rejects no pages or a page twice', () => {
    expect(withDisplay({ pages: [] })['display.pages']).toBe('Choose 1 to 7 different pages');
    expect(withDisplay({ pages: ['sky', 'sky'] })['display.pages']).toBe('Choose 1 to 7 different pages');
  });
  it('allows never (0) or 10 seconds to 30 minutes', () => {
    expect(withDisplay({ timeoutSeconds: 0 })).toEqual({});
    expect(withDisplay({ timeoutSeconds: 5 })['display.timeoutSeconds']).toBe('10 seconds to 30 minutes, or never');
  });
  it('D-45: wake button pin is none or a free valid GPIO', () => {
    expect(withDisplay({ buttonPin: 255 })).toEqual({});
    expect(withDisplay({ buttonPin: 33 })).toEqual({});
    expect(withDisplay({ buttonPin: 7 })['display.buttonPin']).toBe('Display: wake button pin is not a valid GPIO');
    expect(withDisplay({ buttonPin: 21 })['display.buttonPin']).toBe('Display: wake button pin is already in use');
    // mockConfig has the anemometer on 27; the vane is on I2C.
    expect(withDisplay({ buttonPin: 27 })['display.buttonPin']).toBe('Display: wake button pin is already in use');
    expect(withDisplay({ buttonPin: 35 })).toEqual({});
    // A clash doesn't matter while the display is off.
    expect(withDisplay({ enabled: false, buttonPin: 21 })).toEqual({});
  });
});
