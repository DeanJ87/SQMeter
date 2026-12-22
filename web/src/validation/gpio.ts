// Pins that can carry a sensor bus, and pins that can wake the chip from deep
// sleep. The device reports its board's sets in /api/status (board.gpios and
// board.wakeGpios, ranges like "0-8,15-18,38-48", from lib/ConfigModel
// BoardProfile.h); the settings page validates against them.
const range = (first: number, last: number) => Array.from({ length: last - first + 1 }, (_, i) => first + i);
const union = (...lists: number[][]) => [...new Set(lists.flat())].sort((a, b) => a - b);

export const parsePinRanges = (text: string): number[] =>
  text
    .split(',')
    .filter((part) => part.trim() !== '')
    .flatMap((part) => {
      const [first, last] = part.split('-').map(Number);
      return range(first, last ?? first);
    });

// [0, 1, 2, 5] -> "0-2, 5", for messages.
const rangeText = (pins: readonly number[]): string =>
  pins
    .reduce<number[][]>((runs, pin) => {
      const run = runs[runs.length - 1];
      if (run && pin === run[run.length - 1] + 1) run.push(pin);
      else runs.push([pin]);
      return runs;
    }, [])
    .map((run) => (run.length > 1 ? `${run[0]}-${run[run.length - 1]}` : `${run[0]}`))
    .join(', ');

export const CLASSIC_GPIOS = '0-5,12-19,21-23,25-27,32-36,39';
export const CLASSIC_WAKE_GPIOS = '0,2,4,12-15,25-27,32-39';
const S3_GPIOS = '0-18,38-48';
const S3_WAKE_GPIOS = '0-21';

// Before the device has said which board it is, accept a pin any supported
// board can use; the device still checks the pins when the settings are saved.
const ANY_BOARD = {
  gpios: union(parsePinRanges(CLASSIC_GPIOS), parsePinRanges(S3_GPIOS)),
  wakeGpios: union(parsePinRanges(CLASSIC_WAKE_GPIOS), parsePinRanges(S3_WAKE_GPIOS)),
};

// As /api/status sends them.
export interface BoardPins {
  gpios: string;
  wakeGpios?: string;
}

let board: { gpios: number[]; wakeGpios: number[] } | null = null;

const validGpios = (): readonly number[] => board?.gpios ?? ANY_BOARD.gpios;
export const isValidGpio = (pin: number): boolean => validGpios().includes(pin);
export const isWakeGpio = (pin: number): boolean => (board?.wakeGpios ?? ANY_BOARD.wakeGpios).includes(pin);
export const validGpioText = (): string => rangeText(validGpios());

// Runs check with the board's pins in force (null or no pins: not known yet).
export const withBoardPins = <T>(pins: BoardPins | null | undefined, check: () => T): T => {
  const previous = board;
  const gpios = parsePinRanges(pins?.gpios ?? '');
  board = gpios.length ? { gpios, wakeGpios: pins?.wakeGpios ? parsePinRanges(pins.wakeGpios) : ANY_BOARD.wakeGpios } : null;
  try {
    return check();
  } finally {
    board = previous;
  }
};
