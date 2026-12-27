import { describe, it, expect } from 'vitest';
import { http, HttpResponse } from 'msw';
import { fireEvent, render, screen, waitFor } from '@testing-library/preact';
import Settings from '../Settings';
import { mockStatus } from '../../mocks/data';
import { server } from '../../test/mswServer';

// Settings -> Device -> Status LED (specs/040); D-54 (brightness range).

const withLed = (statusLed: string) =>
  server.use(http.get('/api/status', () => HttpResponse.json({ ...mockStatus, board: { ...mockStatus.board, statusLed } })));

const card = () => document.getElementById('status-led') as HTMLElement;

describe('Status LED card', () => {
  it('is hidden on boards without the LED', async () => {
    render(<Settings />);
    await screen.findByText('Display');
    expect(card()).toBeNull();
  });

  it('shows the colour the LED is showing and its settings', async () => {
    withLed('sensorOffline');
    render(<Settings />);
    expect(await screen.findByText('Status LED')).toBeInTheDocument();
    expect(screen.getByText('Amber')).toBeInTheDocument();
    expect((card().querySelector('[data-field="statusLed.mode"]') as HTMLSelectElement).value).toBe('auto');
    expect((card().querySelector('[data-field="statusLed.brightness"]') as HTMLInputElement).value).toBe('12');
  });

  it('warns that Always on uses light at night and mutes brightness when off', async () => {
    withLed('healthy');
    render(<Settings />);
    await screen.findByText('Status LED');
    const mode = card().querySelector('[data-field="statusLed.mode"]') as HTMLSelectElement;
    fireEvent.change(mode, { target: { value: 'on' } });
    expect(await screen.findByText('Uses light at night')).toBeInTheDocument();
    fireEvent.change(mode, { target: { value: 'off' } });
    await waitFor(() => expect((card().querySelector('[data-field="statusLed.brightness"]') as HTMLInputElement).disabled).toBe(true));
  });

  it('plays the test sequence', async () => {
    let tested = false;
    withLed('healthy');
    server.use(
      http.post('/api/led/test', () => {
        tested = true;
        return HttpResponse.json({ success: true });
      }),
    );
    render(<Settings />);
    fireEvent.click(await screen.findByRole('button', { name: 'Test LED' }));
    expect(await screen.findByText('Showing each colour')).toBeInTheDocument();
    expect(tested).toBe(true);
  });
});
