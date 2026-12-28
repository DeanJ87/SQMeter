import type { AlertsConfig } from './alerts';

export interface WiFiConfig {
  ssid: string;
  password: string;
  hostname: string;
  mdns?: boolean;
  ipv6?: boolean;
  autoReconnect: boolean;
  reconnectDelayMs: number;
  maxReconnectDelayMs: number;
}

export interface MQTTPublishGroups {
  sky: boolean;
  environment: boolean;
  clouds: boolean;
  gps: boolean;
  rain: boolean;
  wind: boolean;
  battery?: boolean; // spec 032; older firmware has none
  safety: boolean;
  diagnostics: boolean;
}

export interface MQTTConfig {
  enabled: boolean;
  broker: string;
  port: number;
  username: string;
  password: string;
  topic: string; // base topic
  publishIntervalMs: number;
  publish?: MQTTPublishGroups;
  homeAssistant?: { enabled: boolean; discoveryPrefix: string };
}

export interface OTAConfig {
  enabled: boolean;
  password: string;
}

export interface AuthConfig {
  enabled: boolean;
  username: string;
  password: string;
}

export interface NTPConfig {
  enabled: boolean;
  server1: string;
  server2: string;
  timezone: string; // POSIX, e.g. "GMT0BST,M3.5.0/1,M10.5.0"
  syncIntervalMs: number;
}

export interface GPSConfig {
  enabled: boolean;
  rxPin: number;
  txPin: number;
  baudRate: number;
}

export interface SensorConfig {
  readIntervalMs: number;
  i2cSDA: number;
  i2cSCL: number;
  i2cFrequency: number;
  // Second I2C bus for the SQM-L (spec 030); 255 = not wired. Older firmware has none.
  i2c2SDA?: number;
  i2c2SCL?: number;
}

export type SkyRole = 'sqm' | 'sqml';

// Which sky sensors run and whose reading counts (spec 030).
export interface SkyConfig {
  sqmEnabled: boolean;
  sqmlEnabled: boolean;
  authoritative: SkyRole;
  showOther: boolean;
}

export interface SkyAveragingConfig {
  windowSeconds: number;
}

export interface SkyCalibrationConfig {
  enabled: boolean;
  sqmOffset: number;
  darkVisibleOffset: number;
  darkFullOffset: number;
  darkIrOffset: number;
  darkSampleCount: number;
  darkCalibratedAt: number;
}

export interface CloudDetectionConfig {
  clearSkyThreshold: number;
  cloudyThreshold: number;
  humidityCorrection: number;
}

export interface AlpacaConfig {
  enabled: boolean;
  manualOverrideUnsafe: boolean;
  staleAfterSeconds: number;
  cloudCoverEnabled: boolean;
  cloudCoverUnsafePercent: number;
  sqmMinEnabled: boolean;
  sqmMinSafe: number;
  humidityMaxEnabled: boolean;
  humidityMaxSafe: number;
  dewpointMarginEnabled: boolean;
  dewpointMarginMinC: number;
  rainUnsafeEnabled: boolean;
  rainSensorRequired: boolean;
  // Rain needs cloud (spec 036); older firmware has none.
  rainNeedsCloud?: boolean;
  rainNeedsCloudPercent?: number; // 1..100
  safeDelaySeconds: number;
  unsafeDelaySeconds?: number; // 0..600; older firmware has none
  windSpeedUnsafeEnabled: boolean;
  windSpeedUnsafeMs: number;
  windGustUnsafeEnabled: boolean;
  windGustUnsafeMs: number;
  // Battery rule (spec 032); older firmware has none.
  batteryEnabled?: boolean;
  batteryMinPercent?: number; // 2..50
  batteryAlert?: boolean;
  batteryPhoneAlarm?: boolean;
}

export interface BleConfig {
  enabled: boolean;
  passkey: string;
}

export interface WindConfig {
  enabled: boolean;
  speedPin: number;
  directionEnabled: boolean;
  kmhPerHz: number;
  directionOffsetDeg: number;
}

// Optional OLED display (spec 031, contracts/config.md).
export type DisplayPage = 'sky' | 'environment' | 'cloud' | 'safety' | 'gps' | 'battery' | 'network';
export const DISPLAY_PAGES: DisplayPage[] = ['sky', 'environment', 'cloud', 'safety', 'gps', 'battery', 'network'];
export const DISPLAY_BUTTON_UNSET = 255;

export interface DisplayConfig {
  enabled: boolean;
  pages: DisplayPage[]; // 1..7, unique, in display order
  cycleSeconds: number; // 2..60
  brightness: number; // 0..100 %, 0 = off (spec 041)
  timeoutSeconds: number; // 0 = never, or 10..1800
  wakeOnBoot: boolean;
  stayOnAtNight: boolean;
  rotate180: boolean;
  buttonPin: number; // 255 = none
}

// The board's status LED (ETH-THT carrier, spec 040).
export interface StatusLedConfig {
  mode: 'auto' | 'on' | 'off'; // auto: after boot and in daylight
  brightness: number; // 1..100 % of full
}

// Li-ion pack with a fuel gauge (spec 032, contracts/config.md); pins 255 = not wired.
export const BATTERY_PIN_UNSET = 255;

export interface BatteryConfig {
  enabled: boolean;
  lowPercent: number; // 5..50
  criticalPercent: number; // 2..25, below low
  shutdownPercent: number; // 2..10, below critical
  capacityMah: number; // 0 = unknown, or 500..50000
  powerSaving: boolean;
  saveReadIntervalSeconds: number; // 10..300
  shutdownGraceSeconds: number; // 10..300
  alertPin: number;
  stat1Pin: number;
  stat2Pin: number;
  pgPin: number;
}

export interface Config {
  deviceName: string;
  language?: string; // "en" or a supported code (specs/023-i18n); older firmware has none
  primaryTimeSource: number; // 0=NTP, 1=GPS
  secondaryTimeSource: number; // 0=NTP, 1=GPS
  wifi: WiFiConfig;
  mqtt: MQTTConfig;
  ota: OTAConfig;
  auth: AuthConfig;
  sharing?: SharingConfig; // older firmware has none (spec 037)
  ntp: NTPConfig;
  gps: GPSConfig;
  sensor: SensorConfig;
  skyAveraging?: SkyAveragingConfig;
  skyCalibration?: SkyCalibrationConfig;
  sky?: SkyConfig;
  skyAveragingL?: SkyAveragingConfig;
  skyCalibrationL?: SkyCalibrationConfig;
  cloudDetection: CloudDetectionConfig;
  rain?: RainSensorConfig;
  alpaca?: AlpacaConfig;
  alerts?: AlertsConfig;
  ble?: BleConfig;
  wind?: WindConfig;
  location?: LocationConfig;
  display?: DisplayConfig; // older firmware has none
  statusLed?: StatusLedConfig; // older firmware has none
  battery?: BatteryConfig; // older firmware has none
}

// What this device hands to a paired device (spec 037): GET /api/secrets.
export interface SharingConfig {
  secrets: boolean;
}

export interface LocationConfig {
  set: boolean;
  latitude: number;
  longitude: number;
  showSunMoon?: boolean;
}

export interface RainSensorConfig {
  enabled: boolean;
  rxPin: number;
  txPin: number;
  baudRate: number;
  debugUart: boolean;
  mode: 'polling';
  resolution: 'high' | 'low' | 'switch';
  units: 'metric' | 'imperial' | 'switch';
  pollIntervalMs: number;
  rainClearDelayMs: number;
  dailyResetEnabled: boolean;
  dailyResetHour: number;
  dailyResetMinute: number;
}
