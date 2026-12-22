import { FunctionalComponent } from 'preact';
import type { SystemStatus } from '../types';
import { Card, InfoTip, Pill } from '../components/ui';
import { compareVersions } from '../utils/versionCompare';
import { lastUpdateCheck } from '../lib/lastUpdateCheck';
import { formatUptime } from '../i18n/format';
import { t, type MessageKey } from '../i18n';
import { appHref } from '../lib/appHref';

// Device & Network (specs/010, 025 FR-015, FR-018, 026 FR-005): WiFi and
// uptime as tiles; every address, the .local name, MQTT and the firmware as
// one row each, with "Update available" from the Updates page's last check.

const rssiTone = (rssi?: number) => {
  if (typeof rssi !== 'number') return { tone: 'pill-dim', label: t('dashboard.unknown') };
  if (rssi > -60) return { tone: 'pill-green', label: t('dashboard.strong') };
  if (rssi > -75) return { tone: 'pill-cyan', label: t('dashboard.good') };
  if (rssi > -85) return { tone: 'pill-amber', label: t('dashboard.weak') };
  return { tone: 'pill-red', label: t('dashboard.poor') };
};

// PubSubClient's state codes, in the device's own words (device.api.*).
const MQTT_STATE: Record<number, MessageKey> = {
  [-4]: 'device.api.connectionTimeout',
  [-3]: 'device.api.connectionLost',
  [-2]: 'device.api.connectFailed',
  1: 'device.api.badProtocol',
  2: 'device.api.badClientId',
  3: 'device.api.unavailable',
  4: 'device.api.badCredentialsCheckUsernamePassword',
  5: 'device.api.unauthorized',
};

export const mqttStateText = (mqtt: NonNullable<SystemStatus['mqtt']>): { text: string; tone: string; reason?: string } => {
  if (mqtt.connected) return { text: t('dashboard.connected'), tone: 'pill-green' };
  const reason = MQTT_STATE[mqtt.state];
  return reason
    ? { text: t('glance.mqttCantConnect'), tone: 'pill-red', reason: t(reason) }
    : { text: t('glance.mqttRetrying'), tone: 'pill-amber' };
};

// One labelled value per row (specs/026 DS-05): long values truncate, the
// full value is in the tooltip.
const Row: FunctionalComponent<{ label: string; hint?: string; inventory?: string; value?: string; mono?: boolean }> = ({
  label,
  hint,
  inventory,
  value,
  mono,
  children,
}) => (
  <div class="reading-row" data-inventory={inventory}>
    <span class="reading-label">
      {label} {hint && <InfoTip text={hint} />}
    </span>
    {value !== undefined ? (
      <strong class={`reading-value${mono ? ' mono ltr address-value' : ''}`} title={value}>
        {value}
      </strong>
    ) : (
      children
    )}
  </div>
);

const SCOPE_ORDER = { global: 0, 'unique-local': 1, 'link-local': 2 } as const;
const SCOPE: Record<keyof typeof SCOPE_ORDER, { label: () => string; hint?: () => string }> = {
  global: { label: () => t('glance.ipv6') },
  'unique-local': { label: () => t('glance.ipv6Local'), hint: () => t('glance.ipv6LocalHint') },
  'link-local': { label: () => t('glance.ipv6Link'), hint: () => t('glance.ipv6LinkHint') },
};

const Ipv6Rows: FunctionalComponent<{ ipv6: NonNullable<SystemStatus['wifi']['ipv6']> }> = ({ ipv6 }) => {
  const addresses = [...ipv6.addresses].sort((a, b) => SCOPE_ORDER[a.scope] - SCOPE_ORDER[b.scope]);
  if (!addresses.length)
    return (
      <Row label={t('glance.ipv6')} inventory="ipv6">
        <span class="reading-value system-subtle">{t('glance.ipv6None')}</span>
      </Row>
    );
  return (
    <div data-inventory="ipv6">
      {addresses.map((entry) => (
        <Row key={entry.address} label={SCOPE[entry.scope].label()} hint={SCOPE[entry.scope].hint?.()} value={entry.address} mono />
      ))}
    </div>
  );
};

type Wifi = SystemStatus['wifi'] | undefined;
type Ethernet = SystemStatus['ethernet'];

// The connection tile: the cable while it has an address (spec 039), else
// WiFi's signal, else "Disconnected" (not a strength for a link that isn't there).
const LinkTile: FunctionalComponent<{ wifi: Wifi; ethernet: Ethernet }> = ({ wifi, ethernet }) => {
  if (ethernet?.connected)
    return (
      <div class="metric-tile left">
        <div class="metric-label">{t('system.ethernet')}</div>
        <Pill tone="pill-green">{t('system.linkSpeedValue', { speed: ethernet.speedMbps })}</Pill>
        {wifi?.connected && <div class="metric-sub">{`${t('dashboard.wifi')}: ${wifi.ssid}`}</div>}
      </div>
    );
  if (!wifi?.connected)
    return (
      <div class="metric-tile left">
        <div class="metric-label">{t('dashboard.wifi')}</div>
        <Pill tone="pill-dim">{t('system.disconnected')}</Pill>
      </div>
    );
  const rssi = rssiTone(wifi.rssi);
  return (
    <div class="metric-tile left">
      <div class="metric-label">{t('dashboard.wifi')}</div>
      <Pill tone={rssi.tone}>{rssi.label}</Pill>
      <div class="metric-sub mono">{wifi.rssi} dBm</div>
      <div class="metric-sub">{wifi.ssid}</div>
    </div>
  );
};

const LinkTiles: FunctionalComponent<{ wifi: Wifi; ethernet: Ethernet; uptime?: number }> = ({ wifi, ethernet, uptime }) => (
  <div class="tile-grid two">
    <LinkTile wifi={wifi} ethernet={ethernet} />
    <div class="metric-tile left">
      <div class="metric-label">{t('dashboard.uptime')}</div>
      <div class="metric-value small">{formatUptime(uptime)}</div>
    </div>
  </div>
);

// The device's address: the cable's while it has one (spec 039), else Wi-Fi's.
const ipv4 = (status: SystemStatus | null) => (status?.ethernet?.connected ? status.ethernet.ip : status?.wifi?.ip) ?? '--';

// Wired Ethernet without an address (no cable, or waiting for DHCP); once it
// has one, the link tile shows it (spec 039).
const EthernetRow: FunctionalComponent<{ ethernet: Ethernet }> = ({ ethernet }) =>
  ethernet?.present && !ethernet.connected ? (
    <Row label={t('system.ethernet')}>
      <Pill tone="pill-amber">{ethernet.link ? t('system.gettingAddress') : t('system.noCable')}</Pill>
    </Row>
  ) : null;

const LocalName: FunctionalComponent<{ wifi: Wifi }> = ({ wifi }) =>
  wifi?.mdns && wifi.hostname ? <Row label={t('glance.localName')} inventory="mdns" value={`${wifi.hostname}.local`} mono /> : null;

const MqttRow: FunctionalComponent<{ mqtt: SystemStatus['mqtt'] }> = ({ mqtt }) => {
  if (!mqtt?.enabled) return null;
  const state = mqttStateText(mqtt);
  return (
    <Row label={t('glance.mqtt')} hint={state.reason} inventory="mqtt-state">
      <Pill tone={state.tone}>{state.text}</Pill>
    </Row>
  );
};

const FirmwareRow: FunctionalComponent<{ version?: string }> = ({ version }) => {
  if (!version) return null;
  const latest = lastUpdateCheck();
  const newer = latest ? (compareVersions(latest, version) ?? 0) > 0 : false;
  return (
    <Row label={t('dashboard.firmware')}>
      <span class="device-firmware">
        {newer && (
          <a class="status-tile-fix" href={appHref('/updates')} data-inventory="update-available">
            {t('glance.updateAvailable', { version: latest ?? '' })}
          </a>
        )}
        <Pill>v{version}</Pill>
      </span>
    </Row>
  );
};

const DeviceCard: FunctionalComponent<{ status: SystemStatus | null }> = ({ status }) => (
  <Card title={t('dashboard.deviceNetwork')} icon="wifi" tone="cyan">
    <LinkTiles wifi={status?.wifi} ethernet={status?.ethernet} uptime={status?.uptime} />
    <div class="device-rows">
      <EthernetRow ethernet={status?.ethernet} />
      <Row label={t('glance.ipv4')} value={ipv4(status)} mono />
      {status?.wifi?.ipv6?.enabled && <Ipv6Rows ipv6={status.wifi.ipv6} />}
      <LocalName wifi={status?.wifi} />
      <MqttRow mqtt={status?.mqtt} />
      <FirmwareRow version={status?.firmware?.version} />
    </div>
  </Card>
);

export default DeviceCard;
