# Status LED

The ETH-THT board has a small RGB status LED beside the module (GPIO38). It tells you at a glance how the
SQMeter is doing:

| Pattern | Meaning |
|---|---|
| Blue, fast pulse | Starting up: from power-on until the first sensor check, a few seconds later |
| Green, slow pulse | Healthy: every sensor is reading |
| Amber, blinks then a pause | A sensor is offline (not found, not answering or out of date). The number of blinks says which: **1** sky (TSL2591), **2** temperature and humidity (BME280), **3** cloud (MLX90614), **4** rain (RG-15, when on), **5** wind (when on). With several offline it counts the first |
| Purple, slow blink | No network: no WiFi and no cable |
| Red, steady | Unsafe for the weather: rain, cloud, wind, humidity or dew point |
| Red, fast blink | The last restart was a power loss (shown for 5 minutes after start-up) |

When more than one applies it shows the most serious: power loss, then unsafe, then no network, then a
sensor offline.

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
  `noNetwork`, `unsafe`, `powerLoss`, or `none` on boards without one).
- `POST /api/led/test` plays the test sequence ([REST API](../api/rest.md#post-apiledtest)).
- The settings are the `statusLed` section ([Configuration](configuration.md#status-led)).
