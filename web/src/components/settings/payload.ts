import type { Config } from '../../types';
import {
  defaultAlpacaConfig,
  defaultAuthConfig,
  defaultBatteryConfig,
  defaultSharingConfig,
  defaultBleConfig,
  defaultCloudDetectionConfig,
  defaultDisplayConfig,
  defaultStatusLedConfig,
  defaultLocationConfig,
  defaultRainConfig,
  defaultWindConfig,
  mergeAlertsConfig,
  defaultMqttPublish,
  defaultHomeAssistant,
  defaultSkyAveraging,
  defaultSkyCalibration,
  defaultSkyConfig,
  I2C2_PIN_UNSET,
} from './defaults';

// A % since spec 041; older firmware sends low, medium or high.
const LEGACY_BRIGHTNESS: Record<string, number> = { low: 6, medium: 50, high: 100 };
const displayBrightness = (value: unknown): number =>
  typeof value === 'number'
    ? value
    : typeof value === 'string' && value in LEGACY_BRIGHTNESS
      ? LEGACY_BRIGHTNESS[value]
      : defaultDisplayConfig.brightness;

// Normalises a config from the device (or the form) into the full shape the
// UI edits and the firmware accepts, filling in fields that older firmware
// didn't have.

export const fieldErrorAliases: Record<string, string> = {
  mqttBroker: 'mqtt.broker',
  mqttPort: 'mqtt.port',
  mqttTopic: 'mqtt.topic',
  mqttInterval: 'mqtt.publishIntervalMs',
  sensorInterval: 'sensor.readIntervalMs',
  i2cSDA: 'sensor.i2cSDA',
  i2cSCL: 'sensor.i2cSCL',
  i2cPins: 'sensor.i2cSDA',
  i2cFrequency: 'sensor.i2cFrequency',
};

const isSourceEnabled = (candidate: Config, source: number) => (source === 0 ? candidate.ntp.enabled : candidate.gps.enabled);

const normalizeTimeSources = (candidate: Config): Pick<Config, 'primaryTimeSource' | 'secondaryTimeSource'> => {
  const ntpEnabled = candidate.ntp.enabled;
  const gpsEnabled = candidate.gps.enabled;

  if (!ntpEnabled && !gpsEnabled) {
    return {
      primaryTimeSource: candidate.primaryTimeSource,
      secondaryTimeSource: candidate.secondaryTimeSource,
    };
  }

  const primaryTimeSource = isSourceEnabled(candidate, candidate.primaryTimeSource) ? candidate.primaryTimeSource : ntpEnabled ? 0 : 1;

  let secondaryTimeSource = isSourceEnabled(candidate, candidate.secondaryTimeSource)
    ? candidate.secondaryTimeSource
    : gpsEnabled && primaryTimeSource !== 1
      ? 1
      : 0;

  if (ntpEnabled && gpsEnabled && primaryTimeSource === secondaryTimeSource) {
    secondaryTimeSource = primaryTimeSource === 0 ? 1 : 0;
  }

  if (!ntpEnabled || !gpsEnabled) {
    secondaryTimeSource = primaryTimeSource;
  }

  return { primaryTimeSource, secondaryTimeSource };
};

export const toConfigPayload = (source: Config): Config => {
  const rain = source.rain ? { ...source.rain } : { ...defaultRainConfig };
  const auth = source.auth ? { ...source.auth } : { ...defaultAuthConfig };
  const base: Config = {
    deviceName: source.deviceName,
    language: source.language ?? 'en',
    primaryTimeSource: source.primaryTimeSource,
    secondaryTimeSource: source.secondaryTimeSource,
    wifi: { ...source.wifi },
    mqtt: {
      ...source.mqtt,
      publish: { ...defaultMqttPublish, ...source.mqtt.publish },
      homeAssistant: { ...defaultHomeAssistant, ...source.mqtt.homeAssistant },
    },
    ota: { ...source.ota },
    auth,
    ntp: { ...source.ntp },
    gps: { ...source.gps },
    rain,
    sensor: { i2c2SDA: I2C2_PIN_UNSET, i2c2SCL: I2C2_PIN_UNSET, ...source.sensor },
    skyAveraging: { ...defaultSkyAveraging, ...source.skyAveraging },
    skyCalibration: { ...defaultSkyCalibration, ...source.skyCalibration },
    sky: { ...defaultSkyConfig, ...source.sky },
    skyAveragingL: { ...defaultSkyAveraging, ...source.skyAveragingL },
    skyCalibrationL: { ...defaultSkyCalibration, ...source.skyCalibrationL },
    cloudDetection: source.cloudDetection ? { ...source.cloudDetection } : { ...defaultCloudDetectionConfig },
    // Merge defaults so configs from older firmware gain newly added fields.
    alpaca: { ...defaultAlpacaConfig, ...source.alpaca },
    alerts: mergeAlertsConfig(source.alerts),
    ble: { ...defaultBleConfig, ...source.ble },
    wind: { ...defaultWindConfig, ...source.wind },
    location: { ...defaultLocationConfig, ...source.location },
    display: {
      ...defaultDisplayConfig,
      ...source.display,
      pages: [...(source.display?.pages ?? defaultDisplayConfig.pages)],
      brightness: displayBrightness(source.display?.brightness),
    },
    statusLed: { ...defaultStatusLedConfig, ...source.statusLed },
    // Only to firmware that has it (spec 037).
    ...(source.sharing ? { sharing: { ...defaultSharingConfig, ...source.sharing } } : {}),
    // Only to firmware that has it (spec 032).
    ...(source.battery ? { battery: { ...defaultBatteryConfig, ...source.battery } } : {}),
  };

  return {
    ...base,
    ...normalizeTimeSources(base),
  };
};
