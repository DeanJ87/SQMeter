import type { AlertSchedule, AlpacaClientState } from './alerts';
import type { BatteryReading, SensorHealth } from './readings';

// GET /api/status -> diagnostics.battery (spec 032; only with a gauge)
export interface BatteryDiagnostics {
  version: string; // "0x0012"
  vcellRaw: number;
  socRaw: number;
  crateRaw: number;
  statusRaw: number;
  resetSeen: boolean;
  estimating: boolean;
  charger: { stat1: boolean; stat2: boolean; pg: boolean } | null; // levels, true = high
  gaugeAlert: boolean | null;
  policy: 'normal' | 'saving' | 'shutdown';
  currentMa: number | null;
}

// GET /api/status -> diagnostics.rain
export interface RainDiagnostics {
  state: string;
  uartOpened: boolean;
  rxPin: number;
  txPin: number;
  baudRate: number;
  uartPort: number;
  lastCommand?: string;
  lastAck?: string;
  lastResponse?: string;
  lastError?: string;
  timeouts: number;
  parseErrors: number;
  successfulReads: number;
  lastPollAgeMs?: number;
  lastResponseAgeMs?: number;
  lastSuccessfulReadAgeMs?: number;
  lastRainDetectedAgeMs?: number;
  lastTotalResetAgeMs?: number;
  lastRebootAgeMs?: number;
  softwareVersion?: string;
  softwareBuildDate?: string;
  resetReason?: string;
  powerOnDays?: number;
  emitterTotal?: number;
}

export interface LightDiagnostics {
  rollingVisible: number;
  correctedVisible: number;
  darkVisibleOffset: number;
  sampleCount: number;
  windowSamples?: number; // samples in a full averaging window
  nightMode?: boolean;
  rejectedSamples: number;
  consecutiveSaturatedSamples: number;
  consecutiveLowSamples: number;
}

export interface SensorStatusEntry {
  status: SensorHealth;
  ageMs?: number; // absent when missing
}

// /api/status skySensors: one entry per enabled sky sensor (spec 030).
export interface SkySensorHealth {
  status: SensorHealth;
  ageMs?: number; // absent when missing
  detected: boolean;
  // Only when detected:
  gain?: string;
  integrationMs?: number;
  saturated?: boolean;
  nightMode?: boolean;
  sampleCount?: number;
  windowSamples?: number;
  darkVisibleOffset?: number;
}

export type VaneMagnet = 'ok' | 'weak' | 'strong' | 'none' | 'noAnswer';

export interface SystemStatus {
  firmware?: {
    name: string;
    version: string;
    buildDate: string;
    buildTime: string;
    variant?: 'standard' | 'ble';
    // Spec 027: 'legacy' when the device still needs the one-time USB flash.
    layout?: 'l2' | 'legacy';
  };
  sky?: {
    locationSource: 'gps' | 'manual' | 'none';
    nightKnown: boolean;
    isNight?: boolean;
    sunAltitudeDeg?: number;
    latitude?: number;
    longitude?: number;
  };
  ble?: {
    available: boolean;
    active: boolean;
    clients: number;
    alarm?: {
      serviceActive: boolean;
      active: boolean;
      sequence: number;
      acknowledgedSequence: number;
      bondedPhones: number;
    };
  };
  // The battery (spec 032): the readings object, plus the countdown while
  // the device is about to sleep. Older firmware has none.
  battery?: BatteryReading & { shutdownInSeconds?: number };
  // The optional OLED display (spec 031); older firmware has none.
  display?: {
    enabled: boolean;
    detected: boolean;
    on: boolean;
    page: 'sky' | 'environment' | 'cloud' | 'safety' | 'gps' | 'battery' | 'network' | null;
    nightMode: boolean;
  };
  uptime: number;
  configRevision?: number; // goes up whenever the device saves its settings
  bootCount?: number;
  resetReason?: number; // ESP-IDF esp_reset_reason_t
  // Who holds the device's connections (spec 011 FR-008).
  connections?: {
    tcpLimit: number;
    liveUpdates: { sensors: number; status: number; limitPerEndpoint: number; replaced: number; stalledClosed: number };
    alpacaRestoredAfterRestart: boolean;
  };
  freeHeap: number;
  minFreeHeap?: number;
  maxAllocHeap?: number;
  heapSize: number;
  stackFree?: { asyncTcp: number; loop: number };
  sensorSnapshotBytes?: number;
  heapStages?: { stage: string; free: number; largest: number }[];
  cpuFreqMHz: number;
  chipModel: string;
  chipRevision: number;
  /** The board the firmware is built for, and its sensor and wake pins as ranges ("0-8,15-18,38-48"). */
  board?: {
    id: 'esp32dev' | 'esp32s3-eth' | 'esp32s3-zero';
    gpios: string;
    wakeGpios: string;
    statusLed?: 'none' | 'off' | 'starting' | 'healthy' | 'sensorOffline' | 'noNetwork' | 'unsafe' | 'powerLoss';
    i2c?: string;
    i2c2?: string;
  };
  /** 0 on boards without PSRAM. */
  psramSize: number;
  freePsram: number;
  flashSize: number;
  sketchSize: number;
  freeSketchSpace: number;
  fsTotal: number;
  fsUsed: number;
  partitions?: {
    runningSlot: string;
    runningAddress: number;
    runningSize: number;
    bootSlot: string;
    nextSlot: string;
    nextSize: number;
    nvs?: {
      usedEntries: number;
      freeEntries: number;
      totalEntries: number;
      namespaceCount: number;
    };
    fsAddress: number;
    fsSize: number;
  };
  time: {
    /** Unix seconds; 0 until the device's clock is set. Missing from firmware before this field existed. */
    epoch?: number;
    /** Local time with its offset, for display. */
    iso: string;
    timezone: string;
  };
  ntp?: {
    enabled: boolean;
    synced: boolean;
    status: number;
    lastSync: number;
    nextSync: number;
    drift: number;
    server: string;
    activeSource: number; // 0=None, 1=NTP, 2=GPS
    gpsEnabled: boolean;
    gpsHasFix: boolean;
    gpsTimeUTC: string;
    gpsSatellites: number;
  };
  wifi: {
    connected: boolean;
    ssid: string;
    ip: string;
    rssi: number;
    mac: string;
    connectPending?: boolean;
    apMode?: boolean; // the "SQM-Setup" hotspot is up
    hostname?: string;
    mdns?: boolean;
    // spec 015: the setting the device is running with and its current addresses
    ipv6?: { enabled: boolean; addresses: { address: string; scope: 'link-local' | 'unique-local' | 'global' }[] };
  };
  /** Wired Ethernet (spec 039); present is false on boards without it. */
  ethernet?: {
    present: boolean;
    link: boolean;
    connected: boolean;
    ip: string;
    mac: string;
    speedMbps: number;
    fullDuplex: boolean;
  };
  mqtt?: {
    enabled: boolean;
    connected: boolean;
    state: number;
    lastPublish: number;
    lastReconnectAttempt: number;
    broker: string;
    port: number;
    topic: string;
    availabilityTopic?: string;
    clientId?: string;
  };
  // Present hardware only; readings are in /api/sensors.
  sensors: {
    light: SensorStatusEntry;
    environment: SensorStatusEntry;
    infrared: SensorStatusEntry;
    gps?: SensorStatusEntry;
    rain?: SensorStatusEntry;
    // vaneMagnet and vaneAgc (the AS5600's gain) only while the vane is on.
    wind?: SensorStatusEntry & { vaneStatus: 'ok' | 'fault' | 'off'; vaneMagnet?: VaneMagnet; vaneAgc?: number };
    battery?: SensorStatusEntry; // with a gauge (spec 032)
  };
  skySensors?: { sqm?: SkySensorHealth; sqml?: SkySensorHealth };
  diagnostics?: {
    light?: LightDiagnostics;
    rain?: RainDiagnostics;
    battery?: BatteryDiagnostics;
  };
  alerts?: AlertSchedule;
  alpaca?: {
    enabled: boolean;
    clients: { safetymonitor: AlpacaClientState; observingconditions: AlpacaClientState };
  };
}
