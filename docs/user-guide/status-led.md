# Status LED

The ETH-THT board has a small RGB status LED beside the module (GPIO38). It tells you at a glance how the
SQMeter is doing:

| Colour | Meaning |
|---|---|
| Blue | Starting up: shown from power-on until the first sensor check, a few seconds later |
| Green, slow pulse | Healthy: every sensor is reading |
| Amber | A sensor is offline (not found, not answering or out of date) |
| Red | Unsafe for the weather (rain, cloud, wind, humidity or dew point), or the last restart was a power loss (shown for 5 minutes after start-up) |

A bright daytime sky never turns it red, and missing sensor data shows as amber rather than red.

## When it is lit

The LED sits next to the sky sensor, so its light can reach the reading. **Settings → Device → Status
LED → Light** chooses when it lights:

- **Auto** (the default): for 5 minutes after every start-up, then only in daylight. Daylight needs
  your location (Settings → Time & Location); without one it stays dark after the first 5 minutes.
- **Always on**: lit day and night. The settings page warns that this uses light at night.
- **Always off**: never lit, except for **Test LED**.

**Brightness** is 1 to 100 % of full; the default 12 % is easy to see indoors and dim outside.
**Test LED** plays green, amber, red, blue and white for 1.2 s each, whatever the mode, so you can check
the LED and its wiring.

The card only appears on boards with the LED. If a sensor is set on GPIO38, the LED stays off.

## Over the API

- `GET /api/status` → `board.statusLed`: what the LED shows now (`off`, `starting`, `healthy`, `sensorOffline`,
  `fault`, or `none` on boards without one).
- `POST /api/led/test` plays the test sequence ([REST API](../api/rest.md#post-apiledtest)).
- The settings are the `statusLed` section ([Configuration](configuration.md#status-led)).
