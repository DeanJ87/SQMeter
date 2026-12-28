import { http, HttpResponse, ws } from 'msw';
import { DEMO_VERSION, demoDevice, type Reply } from './device';
import { backupReply } from './backup';
import { existingRealSender, withRealResults } from './realSend';
import { mockGithubReleases, mockStatus, mockWifiNetworks } from '../mocks/data';

// The demo's requests, answered by the emulated device (./device.ts) the way
// the firmware answers them. Anything a real device would send somewhere
// (update checks, alerts, MQTT, WiFi) is simulated and marked `demo: true`;
// nothing leaves the browser (specs/016-demo-device-emulation, FR-006).

const json = (body: string, status = 200) => new HttpResponse(body, { status, headers: { 'Content-Type': 'application/json' } });

const reply = (r: Reply) =>
  new HttpResponse(r.body, { status: r.status, headers: { 'Content-Type': r.contentType ?? 'application/json' } });

// Who paused or resumed alerts: the web UI adds ?source=ui, scripts don't.
const armSource = (request: Request) => (new URL(request.url).searchParams.get('source') === 'ui' ? 'ui' : 'rest');

const queryParams = (request: Request) => Object.fromEntries(new URL(request.url).searchParams.entries());

// Alpaca parameters: query string for GET, form body for PUT.
async function alpacaParams(request: Request): Promise<[string, string][]> {
  const params = [...new URL(request.url).searchParams.entries()];
  if (request.method === 'PUT') {
    const text = await request.text();
    params.push(...new URLSearchParams(text).entries());
  }
  return params;
}

// GET /api/status: the device core's decisions (sky, sensors, diagnostics,
// uptime) with the hardware sections a real ESP32 would report.
// A dual-stack home network: link-local plus a SLAAC global address
// (documentation prefix 2001:db8::/32, spec 015). The setting applies at
// boot: the page load, or a restart.
let ipv6AtBoot: boolean | null = null;
const demoIpv6 = (cfg: { wifi?: { ipv6?: boolean } }) => {
  ipv6AtBoot ??= cfg.wifi?.ipv6 ?? true;
  return ipv6Addresses(ipv6AtBoot);
};
const ipv6Addresses = (running: boolean) => ({
  enabled: running,
  addresses: running
    ? [
        { address: 'fe80::a3b2:c3ff:fed4:e5f6', scope: 'link-local' as const },
        { address: '2001:db8:4a2c:1:a3b2:c3ff:fed4:e5f6', scope: 'global' as const },
      ]
    : [],
});

// Like the device's alerts.recentRevision: changes whenever the recent-alerts
// list would read differently (a new alert, a channel result, a clear), not
// with the ages that tick by every second.
const recentRevision = () => {
  const recent = JSON.parse(demoDevice.recentAlerts()) as { alerts?: { id: number; channels?: unknown }[] };
  const key = (recent.alerts ?? []).map((a) => `${a.id}:${JSON.stringify(a.channels ?? {})}`).join('|');
  let hash = 0;
  for (let i = 0; i < key.length; i++) hash = (hash * 31 + key.charCodeAt(i)) >>> 0;
  return hash;
};

// Like the device's configRevision: changes when the settings change.
const configRevision = () => {
  const text = JSON.stringify(demoDevice.rawConfig());
  let hash = 0;
  for (let i = 0; i < text.length; i++) hash = (hash * 31 + text.charCodeAt(i)) >>> 0;
  return hash;
};

export function statusDocument() {
  const parts = demoDevice.statusParts();
  const cfg = demoDevice.rawConfig();
  return {
    ...mockStatus,
    ...parts,
    alerts: { ...parts.alerts, recentRevision: recentRevision() },
    configRevision: configRevision(),
    firmware: { ...mockStatus.firmware, version: DEMO_VERSION },
    time: { epoch: Math.floor(demoDevice.now.getTime() / 1000), iso: demoDevice.isoTime, timezone: cfg.ntp?.timezone ?? 'UTC0' },
    wifi: {
      ...mockStatus.wifi,
      ssid: joinedSsid ?? (cfg.wifi?.ssid || mockStatus.wifi.ssid),
      hostname: cfg.wifi?.hostname,
      mdns: cfg.wifi?.mdns ?? true,
      ipv6: demoIpv6(cfg),
      apMode: false,
      connectPending: false,
    },
    mqtt: cfg.mqtt?.enabled
      ? {
          ...mockStatus.mqtt,
          enabled: true,
          connected: true,
          broker: cfg.mqtt.broker,
          port: cfg.mqtt.port,
          topic: cfg.mqtt.topic,
          availabilityTopic: `${cfg.mqtt.topic}/availability`,
        }
      : { ...mockStatus.mqtt, enabled: false, connected: false, availabilityTopic: `${cfg.mqtt?.topic ?? 'sqmeter'}/availability` },
  };
}

// The network the WiFi setup screen "joined" (simulated).
let joinedSsid: string | null = null;

// POST /api/safety/hold (set), DELETE /api/safety/hold/<id> and POST /api/safety/hold/<id>/clear.
const HOLD_ROUTE = /\/api\/safety\/hold(\/.*)?$/;
const holdReply = async ({ request }: { request: Request }) => {
  const url = new URL(request.url);
  const body = request.method === 'POST' ? await request.text() : '';
  return reply(demoDevice.holdRequest(request.method, url.pathname, body, url.searchParams.get('source') ?? ''));
};

const simulated = (extra: Record<string, unknown> = {}) => HttpResponse.json({ success: true, demo: true, ...extra });

export const demoHandlers = [
  // Readings and status
  http.get('/api/sensors', () => json(demoDevice.readings())),
  http.get('/api/status', () => HttpResponse.json(statusDocument())),
  http.get(
    '/api/safe',
    () => new HttpResponse(JSON.parse(demoDevice.safety()).safe ? '1' : '0', { headers: { 'Content-Type': 'text/plain' } }),
  ),
  http.get('/api/safety/history', () => json(demoDevice.safetyHistory())),
  http.get('/api/safety', () => json(demoDevice.safety())),
  http.get('/api/settings/effective', () => json(demoDevice.effective())),
  // Password sharing (spec 037): the demo's own settings, no login.
  http.get('/api/secrets', () => reply(demoDevice.secretsRequest())),
  // Safety holds (spec 035): set, and clear one by id.
  http.post(HOLD_ROUTE, holdReply),
  http.delete(HOLD_ROUTE, holdReply),

  // Settings
  http.get('/api/config', () => json(demoDevice.getConfig())),
  http.post('/api/config', async ({ request }) => reply(demoDevice.applyConfig(await request.text()))),
  http.put('/api/config', async ({ request }) => reply(demoDevice.applyConfig(await request.text()))),
  // Settings backup and restore (specs/033); a restore that needs it restarts the demo device.
  ...(['preview', 'apply', 'backup'] as const).map((route) =>
    http.post(route === 'backup' ? '/api/backup' : `/api/backup/${route}`, async ({ request }) => {
      const answer = backupReply(demoDevice.backupCore(), route, await request.text());
      if (answer.restarting) demoDevice.restart();
      return reply(answer.reply);
    }),
  ),
  http.post('/api/restart', () => {
    demoDevice.restart();
    ipv6AtBoot = null;
    return HttpResponse.json({ success: true, message: 'Restarting...' });
  }),

  // Alerts
  http.get('/api/alerts/recent', () => json(withRealResults(demoDevice.recentAlerts()))),
  http.get('/api/alerts/armed', () => json(demoDevice.armedDocument())),
  http.post('/api/alerts/arm', ({ request }) => {
    demoDevice.setArmed(true, armSource(request));
    return HttpResponse.json({ success: true, armed: true }, { status: 202 });
  }),
  http.post('/api/alerts/disarm', ({ request }) => {
    demoDevice.setArmed(false, armSource(request));
    return HttpResponse.json({ success: true, armed: false }, { status: 202 });
  }),
  http.post('/api/alerts/clear', () => {
    demoDevice.clearAlerts();
    return HttpResponse.json({ success: true });
  }),
  http.post('/api/alerts/test', ({ request }) => {
    const result = demoDevice.testAlert(queryParams(request));
    existingRealSender()?.check(); // opted-in real notifications (specs/018)
    return reply(result);
  }),
  http.post('/api/ble/ack', () => HttpResponse.json({ error: 'No phone alarm is active' }, { status: 409 })),
  http.post('/api/ble/forget-bonds', () => HttpResponse.json({ error: 'Bluetooth is off' }, { status: 409 })),

  // The OLED display (spec 031)
  http.post('/api/display/wake', () => reply(demoDevice.displayRequest(true))),
  http.post('/api/display/blank', () => reply(demoDevice.displayRequest(false))),
  // The demo board (a classic ESP32) has no status LED, like the device answers (specs/040).
  http.post('/api/led/test', () => HttpResponse.json({ error: 'This board has no status LED' }, { status: 409 })),

  // Sensors
  http.post('/api/sensors/tsl2591/calibrate-dark', ({ request }) =>
    reply(demoDevice.calibrateDark(new URL(request.url).searchParams.get('sensor') ?? '')),
  ),
  http.post('/api/sensors/rg15/test', () => {
    if (!demoDevice.rawConfig().rain?.enabled)
      return HttpResponse.json({ error: 'The rain sensor is switched off (Settings → Sensors → Rain sensor)' }, { status: 409 });
    const rain = demoDevice.statusParts().diagnostics?.rain ?? {};
    return HttpResponse.json({
      success: true,
      command: 'R',
      bytesWritten: 2,
      elapsedMs: 42,
      rawResponse: rain.lastResponse ?? '',
      ack: true,
      online: true,
      lastSuccessfulReadAgeMs: 0,
      demo: true,
    });
  }),
  http.post('/api/sensors/rg15/reset-total', () => simulated({ command: 'O', message: 'RG-15 total accumulation reset command sent' })),
  http.post('/api/sensors/rg15/reboot', () => simulated({ command: 'K', message: 'RG-15 reboot command sent' })),

  // Network (simulated: nothing is contacted)
  http.get('/api/wifi/scan', () => HttpResponse.json({ success: true, scanning: false, networks: mockWifiNetworks })),
  http.post('/api/wifi/connect', async ({ request }) => {
    const body = (await request.json().catch(() => ({}))) as { ssid?: string; password?: string };
    if (typeof body.ssid !== 'string' || typeof body.password !== 'string')
      return HttpResponse.json({ error: 'Missing SSID or password' }, { status: 400 });
    joinedSsid = body.ssid; // nothing is joined: the demo just says it was
    return HttpResponse.json({ success: true, pending: true, message: 'Connection started', demo: true }, { status: 202 });
  }),
  http.post('/api/mqtt/test', () => simulated({ message: 'Demo: nothing was sent - a real SQMeter would connect to your broker here' })),

  // Updates (simulated: no download, nothing flashed)
  http.get('/api/updates/check', ({ request }) => {
    const track = new URL(request.url).searchParams.get('track') === 'beta' ? 'beta' : 'stable';
    return HttpResponse.json(mockGithubReleases.filter((r) => r.prerelease === (track === 'beta')));
  }),
  http.post('/api/updates/apply', () => simulated({ message: 'Update started' })),
  http.post('/api/update', () => simulated()),
  http.post('/api/update/fs', () => simulated()),

  // ASCOM Alpaca: the firmware's own router, in the device core
  http.get('/management/*', async ({ request }) =>
    reply(demoDevice.alpaca('GET', new URL(request.url).pathname, await alpacaParams(request))),
  ),
  http.get('/api/v1/*', async ({ request }) => reply(demoDevice.alpaca('GET', new URL(request.url).pathname, await alpacaParams(request)))),
  http.put('/api/v1/*', async ({ request }) => reply(demoDevice.alpaca('PUT', new URL(request.url).pathname, await alpacaParams(request)))),

  // Live updates, at the device's rates
  ws.link('*/ws/sensors').addEventListener('connection', ({ client }) => {
    const send = () => client.send(demoDevice.readings());
    send();
    const unsubscribe = demoDevice.onChange(send);
    client.addEventListener('close', () => unsubscribe());
  }),
  ws.link('*/ws/status').addEventListener('connection', ({ client }) => {
    const send = () => client.send(JSON.stringify(statusDocument()));
    send();
    const interval = setInterval(send, 2000);
    // As on the device: a change to the recent alerts or the settings is pushed at once.
    const revisions = () => `${recentRevision()}:${configRevision()}`;
    let lastRevision = revisions();
    const unsubscribe = demoDevice.onChange(() => {
      const revision = revisions();
      if (revision !== lastRevision) {
        lastRevision = revision;
        send();
      }
    });
    client.addEventListener('close', () => {
      clearInterval(interval);
      unsubscribe();
    });
  }),
];
