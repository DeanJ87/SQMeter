import { FunctionalComponent } from 'preact';
import type { StatusLedConfig } from '../../types';
import type { SettingsTabProps } from './context';
import type { DeviceActions } from '../../hooks/useDeviceActions';
import { Note } from '../ui';
import { ActionButton, Field, NumberInput, ResultNote, SelectInput, SettingsCard, StatusBadge } from './controls';
import { defaultStatusLedConfig } from './defaults';
import { t } from '../../i18n';

// Settings -> Device -> Status LED: the ETH-THT carrier's WS2812 (spec 040).

type Shown = 'off' | 'starting' | 'healthy' | 'sensorOffline' | 'noNetwork' | 'unsafe' | 'powerLoss';

const SHOWN: Record<Shown, { tone: 'ok' | 'warn' | 'bad' | 'off'; label: () => string }> = {
  starting: { tone: 'off', label: () => t('settings.statusLed.starting') },
  healthy: { tone: 'ok', label: () => t('settings.statusLed.healthy') },
  sensorOffline: { tone: 'warn', label: () => t('settings.statusLed.sensorOffline') },
  noNetwork: { tone: 'warn', label: () => t('settings.statusLed.noNetwork') },
  unsafe: { tone: 'bad', label: () => t('settings.statusLed.fault') },
  powerLoss: { tone: 'bad', label: () => t('settings.statusLed.powerLoss') },
  off: { tone: 'off', label: () => t('settings.statusLed.dark') },
};

const StatusLedCard: FunctionalComponent<SettingsTabProps & { actions: DeviceActions }> = ({ config, update, error, status, actions }) => {
  const shown = status?.board?.statusLed;
  if (!shown || shown === 'none') return null;
  const led = { ...defaultStatusLedConfig, ...config.statusLed };
  // The whole section, so it saves on firmware that didn't send one.
  const set = (key: keyof StatusLedConfig, value: unknown) => update(['statusLed'], { ...led, [key]: value });
  const badge = SHOWN[shown];

  return (
    <SettingsCard
      id="status-led"
      title={t('settings.statusLed.title')}
      hint={t('settings.statusLed.legend')}
      badge={<StatusBadge tone={badge.tone} label={badge.label()} />}
    >
      <div class="form-grid">
        <Field label={t('settings.statusLed.mode')} hint={t('settings.statusLed.modeHint')}>
          <SelectInput
            dataField="statusLed.mode"
            value={led.mode}
            onChange={(v) => set('mode', v)}
            options={[
              { value: 'auto', label: t('settings.statusLed.auto') },
              { value: 'on', label: t('settings.statusLed.alwaysOn') },
              { value: 'off', label: t('settings.statusLed.alwaysOff') },
            ]}
          />
        </Field>
        <Field label={t('settings.statusLed.brightness')} error={error('statusLed.brightness')}>
          <NumberInput
            dataField="statusLed.brightness"
            integer
            min={1}
            max={100}
            unit="%"
            value={led.brightness}
            disabled={led.mode === 'off'}
            error={error('statusLed.brightness')}
            onChange={(v) => set('brightness', v)}
          />
        </Field>
      </div>
      {led.mode === 'on' && (
        <div class="indent">
          <Note tone="warn">{t('settings.display.usesLightAtNight')}</Note>
        </div>
      )}
      <div class="btn-row">
        <ActionButton onClick={() => actions.act('/api/led/test', t('settings.statusLed.testing'))}>
          {t('settings.statusLed.test')}
        </ActionButton>
        <ResultNote result={actions.actionResult} />
      </div>
    </SettingsCard>
  );
};

export default StatusLedCard;
