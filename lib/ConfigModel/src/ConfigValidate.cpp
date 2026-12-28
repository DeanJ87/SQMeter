#include "BleAlarm.h"
#include "Config.h"
#include "ConfigInternal.h"
#include "LanguageLogic.h"
#include "NetAddress.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <initializer_list>

// Config::validate(): every rule the device enforces, one function per
// settings area, checked in a fixed order so the first problem found is the
// one reported. The web UI applies the same rules
// (web/src/validation/configSchema.ts, test/fixtures/config-ranges.json).

namespace SQM
{
    using namespace ConfigDetail;

    namespace
    {
        // Letters, digits, _ and -, with / between levels (same rule as the web UI).
        bool validTopic(const std::string &topic)
        {
            if (topic.empty() || topic.front() == '/' || topic.back() == '/' || topic.find("//") != std::string::npos)
                return false;
            for (char c : topic)
                if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-' || c == '/'))
                    return false;
            return true;
        }

        // Characters, not bytes: the web UI counts what people type, and one
        // Japanese or Arabic character is two or three bytes in UTF-8.
        size_t utf8Length(const std::string &text)
        {
            size_t count = 0;
            for (char c : text)
                if ((static_cast<unsigned char>(c) & 0xC0) != 0x80) // not a continuation byte
                    ++count;
            return count;
        }

        // A DNS label, so it works as <hostname>.local (same rule as the web UI).
        bool validHostname(const std::string &name)
        {
            if (name.empty() || name.size() > 32 || name.front() == '-' || name.back() == '-')
                return false;
            for (char c : name)
                if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '-'))
                    return false;
            return true;
        }

        bool isHttpUrl(const std::string &url)
        {
            return url.rfind("http://", 0) == 0 || url.rfind("https://", 0) == 0;
        }

        bool validateIdentity(const Config &c, std::string *error)
        {
            if (c.deviceName.empty())
                return setError(error, "Device name is required");
            if (!Language::isSupported(std::string(c.language)))
                return setError(error, "Language: not a supported language");
            return true;
        }

        bool validateTimeSources(const Config &c, std::string *error)
        {
            if (c.primaryTimeSource != TimeSource::NTP && c.primaryTimeSource != TimeSource::GPS)
                return setError(error, "Primary time source is invalid");
            if (c.secondaryTimeSource != TimeSource::NTP && c.secondaryTimeSource != TimeSource::GPS)
                return setError(error, "Secondary time source is invalid");
            if (!c.ntp.enabled && !c.gps.enabled)
                return setError(error, "At least one time source must be enabled");
            if (!isTimeSourceEnabled(c, c.primaryTimeSource))
                return setError(error, "Primary time source is disabled");
            const bool both = c.ntp.enabled && c.gps.enabled;
            if (both && !isTimeSourceEnabled(c, c.secondaryTimeSource))
                return setError(error, "Secondary time source is disabled");
            if (both && c.primaryTimeSource == c.secondaryTimeSource)
                return setError(error, "Time sources must be different when both NTP and GPS are enabled");
            return true;
        }

        bool validReconnectDelays(const WiFiConfig &w)
        {
            constexpr uint32_t DAY_MS = 86400000;
            return w.reconnectDelayMs > 0 && w.maxReconnectDelayMs > 0 && w.reconnectDelayMs <= DAY_MS && w.maxReconnectDelayMs <= DAY_MS &&
                   w.reconnectDelayMs <= w.maxReconnectDelayMs;
        }

        bool validateWifiAndMqtt(const Config &c, std::string *error)
        {
            const WiFiConfig &w = c.wifi;
            if (!validReconnectDelays(w))
                return setError(error, "WiFi reconnect delays are invalid");
            if (c.mqtt.port == 0)
                return setError(error, "MQTT port is invalid");
            if (c.mqtt.enabled && (c.mqtt.broker.empty() || c.mqtt.topic.empty()))
                return setError(error, "MQTT broker and topic are required when MQTT is enabled");
            if (!validHostname(w.hostname))
                return setError(error, "Hostname: use up to 32 letters, numbers and hyphens (not at either end)");
            if (c.mqtt.enabled && !validTopic(c.mqtt.topic))
                return setError(error, "MQTT topic: use letters, numbers, _ and -, with / between levels");
            if (c.mqtt.homeAssistant && !validTopic(c.mqtt.discoveryPrefix))
                return setError(error, "MQTT discovery prefix: use letters, numbers, _ and -, with / between levels");
            if (c.mqtt.publishIntervalMs < 1000 || c.mqtt.publishIntervalMs > 86400000)
                return setError(error, "MQTT publish interval is invalid");
            return true;
        }

        bool validateAuthAndNtp(const Config &c, const BoardProfile &b, std::string *error)
        {
            if (c.auth.enabled && c.auth.password.empty())
                return setError(error, "HTTP auth password is required when auth is enabled");
            if (c.auth.enabled && c.auth.username.empty())
                return setError(error, "HTTP auth username is required when auth is enabled");
            if (c.ntp.enabled && c.ntp.server1.empty())
                return setError(error, "Primary NTP server is required when NTP is enabled");
            if (c.ntp.syncIntervalMs < 600000 || c.ntp.syncIntervalMs > 86400000)
                return setError(error, "NTP sync interval is invalid");
            if (!b.isValidGpio(c.gps.rxPin) || !b.isValidGpio(c.gps.txPin) || c.gps.rxPin == c.gps.txPin)
                return setError(error, "GPS pins are invalid");
            if (!isValidBaudRate(c.gps.baudRate))
                return setError(error, "GPS baud rate is invalid");
            return true;
        }

        bool oneOf(const std::string &value, std::initializer_list<const char *> allowed)
        {
            for (const char *option : allowed)
                if (value == option)
                    return true;
            return false;
        }

        bool validateRain(const RainConfig &r, const BoardProfile &b, std::string *error)
        {
            if (!b.isValidGpio(r.rxPin) || !b.isValidGpio(r.txPin) || (r.enabled && r.rxPin == r.txPin))
                return setError(error, "Rain sensor pins are invalid");
            if (!isValidBaudRate(r.baudRate))
                return setError(error, "Rain sensor baud rate is invalid");
            if (r.mode != "polling")
                return setError(error, "Rain sensor mode must be polling");
            if (!oneOf(r.resolution, {"high", "low", "switch"}))
                return setError(error, "Rain sensor resolution is invalid");
            if (!oneOf(r.units, {"metric", "imperial", "switch"}))
                return setError(error, "Rain sensor units are invalid");
            if (r.pollIntervalMs < 1000 || r.pollIntervalMs > 3600000)
                return setError(error, "Rain sensor poll interval is invalid");
            if (r.rainClearDelayMs < 60000 || r.rainClearDelayMs > 86400000)
                return setError(error, "Rain clear delay is invalid");
            if (r.dailyResetHour > 23 || r.dailyResetMinute > 59)
                return setError(error, "Rain daily reset time is invalid");
            return true;
        }

        bool validDarkOffsets(const SkyCalibrationConfig &cal)
        {
            return inRange(cal.darkVisibleOffset, 0.0F, INFINITY) && inRange(cal.darkFullOffset, 0.0F, INFINITY) &&
                   inRange(cal.darkIrOffset, 0.0F, INFINITY);
        }

        // Pins of the sensor buses that are in use; -1 = not in use. The
        // I2C-2 pair only when asked for (and wired).
        std::array<int, 8> busPins(const Config &c, bool withI2c2)
        {
            const bool i2c2 = withI2c2 && c.sensor.i2c2Configured();
            const bool gps = c.gps.enabled;
            const bool rain = c.rain.enabled;
            return {
                c.sensor.i2cSDA,
                c.sensor.i2cSCL,
                i2c2 ? c.sensor.i2c2SDA : -1,
                i2c2 ? c.sensor.i2c2SCL : -1,
                gps ? c.gps.rxPin : -1,
                gps ? c.gps.txPin : -1,
                rain ? c.rain.rxPin : -1,
                rain ? c.rain.txPin : -1};
        }

        bool pinIn(const std::array<int, 8> &pins, int pin)
        {
            return std::find(pins.begin(), pins.end(), pin) != pins.end();
        }

        // The battery's wired pins (spec 032); -1 = not wired.
        std::array<int, 4> batteryPins(const Config &c)
        {
            const BatteryConfig &b = c.battery;
            auto pin = [](uint8_t p) { return p == BatteryConfig::PIN_UNSET ? -1 : static_cast<int>(p); };
            return {pin(b.alertPin), pin(b.stat1Pin), pin(b.stat2Pin), pin(b.pgPin)};
        }

        bool batteryPinIn(const Config &c, int pin)
        {
            const std::array<int, 4> pins = batteryPins(c);
            return pin >= 0 && std::find(pins.begin(), pins.end(), pin) != pins.end();
        }

        // The second I2C bus pins: both unset, or two different valid GPIOs
        // no other bus uses (spec 030, contracts/config.md). The anemometer's
        // own check reports a clash with these pins.
        bool validateI2c2Pins(const Config &c, const BoardProfile &b, std::string *error)
        {
            const SensorConfig &s = c.sensor;
            if (s.i2c2SDA == SensorConfig::PIN_UNSET && s.i2c2SCL == SensorConfig::PIN_UNSET)
                return true;
            if (!b.isValidGpio(s.i2c2SDA) || !b.isValidGpio(s.i2c2SCL) || s.i2c2SDA == s.i2c2SCL)
                return setError(error, "Second I2C bus pins are invalid");
            const std::array<int, 8> others = busPins(c, false);
            if (pinIn(others, s.i2c2SDA) || pinIn(others, s.i2c2SCL))
                return setError(error, "Second I2C bus pins are already in use");
            return true;
        }

        // The SQM-L and the authoritative choice.
        bool validateSecondSky(const Config &c, const BoardProfile &b, std::string *error)
        {
            if (!validateI2c2Pins(c, b, error))
                return false;
            if (c.sky.sqmlEnabled && !c.sensor.i2c2Configured())
                return setError(error, "SQM-L needs the second I2C bus pins");
            if (c.sky.authoritative != SkyRole::Sqm && c.sky.authoritative != SkyRole::Sqml)
                return setError(error, "Authoritative sky reading must be sqm or sqml");
            if (c.skyAveragingL.windowSeconds < 10 || c.skyAveragingL.windowSeconds > 300)
                return setError(error, "SQM-L averaging window is invalid");
            if (!inRange(c.skyCalibrationL.sqmOffset, -5.0F, 5.0F))
                return setError(error, "SQM-L calibration offset is invalid");
            if (!validDarkOffsets(c.skyCalibrationL))
                return setError(error, "SQM-L dark calibration offsets are invalid");
            return true;
        }

        bool validateSky(const Config &c, const BoardProfile &b, std::string *error)
        {
            const SensorConfig &s = c.sensor;
            if (s.readIntervalMs < 100 || s.readIntervalMs > 3600000)
                return setError(error, "Sensor read interval is invalid");
            if (!b.isValidGpio(s.i2cSDA) || !b.isValidGpio(s.i2cSCL) || s.i2cSDA == s.i2cSCL)
                return setError(error, "I2C pins are invalid");
            if (s.i2cFrequency < 10000 || s.i2cFrequency > 400000)
                return setError(error, "I2C frequency is invalid");
            if (c.skyAveraging.windowSeconds < 10 || c.skyAveraging.windowSeconds > 300)
                return setError(error, "Sky averaging window is invalid");
            const SkyCalibrationConfig &cal = c.skyCalibration;
            if (!inRange(cal.sqmOffset, -5.0F, 5.0F))
                return setError(error, "Sky SQM calibration offset is invalid");
            if (!validDarkOffsets(cal))
                return setError(error, "Sky dark calibration offsets are invalid");
            return validateSecondSky(c, b, error);
        }

        bool validateCloudDetection(const CloudDetectionConfig &d, std::string *error)
        {
            if (!inRange(d.clearSkyThreshold, -30.0F, 0.0F))
                return setError(error, "Cloud detection: clear-sky threshold must be between -30 and 0 degrees C");
            if (!inRange(d.cloudyThreshold, -20.0F, 10.0F))
                return setError(error, "Cloud detection: cloudy threshold must be between -20 and 10 degrees C");
            if (!inRange(d.humidityCorrection, 0.0F, 2.0F))
                return setError(error, "Cloud detection: humidity correction must be between 0 and 2");
            if (d.clearSkyThreshold >= d.cloudyThreshold)
                return setError(error, "Cloud detection: clear-sky threshold must be less than cloudy threshold");
            return true;
        }

        // Wind limits must be above 0, so they're checked as "positive and at most max".
        bool positiveUpTo(float value, float max)
        {
            return std::isfinite(value) && value > 0.0F && value <= max;
        }

        bool validateAlpaca(const AlpacaConfig &a, std::string *error)
        {
            if (a.staleAfterSeconds < 1 || a.staleAfterSeconds > 3600)
                return setError(error, "Alpaca: stale data threshold must be between 1 and 3600 seconds");
            if (!inRange(a.cloudCoverUnsafePercent, 0.0F, 100.0F))
                return setError(error, "Alpaca: cloud cover threshold must be between 0 and 100 percent");
            if (!inRange(a.sqmMinSafe, 0.0F, 30.0F))
                return setError(error, "Alpaca: minimum SQM threshold must be between 0 and 30");
            if (!inRange(a.humidityMaxSafe, 0.0F, 100.0F))
                return setError(error, "Alpaca: maximum humidity threshold must be between 0 and 100 percent");
            if (!inRange(a.dewpointMarginMinC, 0.0F, 20.0F))
                return setError(error, "Alpaca: dewpoint margin threshold must be between 0 and 20 degrees C");
            if (a.safeDelaySeconds > 3600)
                return setError(error, "Alpaca: safe delay must be between 0 and 3600 seconds");
            if (a.unsafeDelaySeconds > 600)
                return setError(error, "Alpaca: unsafe delay must be between 0 and 600 seconds");
            if (!positiveUpTo(a.windSpeedUnsafeMs, 60.0F))
                return setError(error, "Alpaca: wind speed threshold must be between 0 and 60 m/s");
            if (!positiveUpTo(a.windGustUnsafeMs, 80.0F))
                return setError(error, "Alpaca: wind gust threshold must be between 0 and 80 m/s");
            if (a.batteryMinPercent < 2 || a.batteryMinPercent > 50)
                return setError(error, "Safety: battery limit must be 2 to 50%");
            if (a.rainNeedsCloudPercent < 1 || a.rainNeedsCloudPercent > 100)
                return setError(error, "Safety: cloud to confirm rain must be 1 to 100%");
            return true;
        }

        bool validateWindPins(const Config &c, const BoardProfile &b, std::string *error)
        {
            const WindConfig &w = c.wind;
            if (!b.isValidGpio(w.speedPin))
                return setError(error, "Wind: anemometer pin is not a valid GPIO");
            if (pinIn(busPins(c, true), w.speedPin) || batteryPinIn(c, w.speedPin))
                return setError(error, "Wind: pin is already used by I2C, GPS or the rain sensor");
            return true;
        }

        bool validateWindAndBle(const Config &c, const BoardProfile &b, std::string *error)
        {
            if (c.wind.enabled && !validateWindPins(c, b, error))
                return false;
            if (!positiveUpTo(c.wind.kmhPerHz, 20.0F))
                return setError(error, "Wind: km/h per Hz must be between 0 and 20");
            if (!inRange(c.wind.directionOffsetDeg, -360.0F, 360.0F))
                return setError(error, "Wind: direction offset must be between -360 and 360 degrees");
            uint32_t passkey = 0;
            if (!c.ble.passkey.empty() && !Ble::parsePasskey(c.ble.passkey, passkey))
                return setError(error, "Bluetooth: pairing passkey must be 6 digits (not 000000)");
            return true;
        }

        // The display settings and its optional wake button (spec 031,
        // contracts/config.md).
        bool displayPagesValid(const DisplayConfig &d)
        {
            if (d.pageCount < 1 || d.pageCount > Display::PAGE_COUNT)
                return false;
            uint8_t seen = 0;
            for (uint8_t i = 0; i < d.pageCount; ++i)
            {
                const auto index = static_cast<size_t>(d.pages[i]);
                if (index >= Display::PAGE_COUNT)
                    return false;
                const auto bit = static_cast<uint8_t>(1U << index);
                if ((seen & bit) != 0)
                    return false;
                seen = static_cast<uint8_t>(seen | bit);
            }
            return true;
        }

        // A pin clash only matters while the display is on: the button isn't
        // set up otherwise.
        bool displayButtonClashes(const Config &c)
        {
            const DisplayConfig &d = c.display;
            if (!d.enabled)
                return false;
            const bool windSpeed = c.wind.enabled && d.buttonPin == c.wind.speedPin;
            return pinIn(busPins(c, true), d.buttonPin) || windSpeed || batteryPinIn(c, d.buttonPin);
        }

        bool validateStatusLed(const StatusLed::Settings &s, std::string *error)
        {
            if (static_cast<uint8_t>(s.mode) > static_cast<uint8_t>(StatusLed::Mode::Off))
                return setError(error, "Status LED: mode must be auto, on or off");
            if (s.brightness < StatusLed::Settings::MIN_BRIGHTNESS || s.brightness > StatusLed::Settings::MAX_BRIGHTNESS)
                return setError(error, "Status LED: brightness must be 1 to 100%");
            return true;
        }

        bool validateDisplay(const Config &c, const BoardProfile &board, std::string *error)
        {
            const DisplayConfig &d = c.display;
            if (!displayPagesValid(d))
                return setError(error, "Display: choose 1 to 7 different pages");
            if (d.cycleSeconds < DisplayConfig::MIN_CYCLE_SECONDS || d.cycleSeconds > DisplayConfig::MAX_CYCLE_SECONDS)
                return setError(error, "Display: cycle interval must be 2 to 60 seconds");
            if (static_cast<uint8_t>(d.brightness) > static_cast<uint8_t>(Display::Brightness::High))
                return setError(error, "Display: brightness must be low, medium or high");
            const bool timeoutInRange =
                d.timeoutSeconds >= DisplayConfig::MIN_TIMEOUT_SECONDS && d.timeoutSeconds <= DisplayConfig::MAX_TIMEOUT_SECONDS;
            if (d.timeoutSeconds != 0 && !timeoutInRange)
                return setError(error, "Display: timeout must be 10 seconds to 30 minutes, or never");
            if (d.buttonPin == DisplayConfig::BUTTON_UNSET)
                return true;
            if (!board.isValidGpio(d.buttonPin))
                return setError(error, "Display: wake button pin is not a valid GPIO");
            if (displayButtonClashes(c))
                return setError(error, "Display: wake button pin is already in use");
            return true;
        }

        // The battery (spec 032, contracts/config.md).
        bool between(int value, int min, int max)
        {
            return value >= min && value <= max;
        }

        bool validateBatteryLevels(const BatteryConfig &b, std::string *error)
        {
            if (!between(b.lowPercent, 5, 50))
                return setError(error, "Battery: low level must be 5 to 50%");
            if (!between(b.criticalPercent, 2, 25) || b.criticalPercent >= b.lowPercent)
                return setError(error, "Battery: critical level must be 2 to 25% and below the low level");
            if (!between(b.shutdownPercent, 2, 10) || b.shutdownPercent >= b.criticalPercent)
                return setError(error, "Battery: shutdown level must be 2 to 10% and below the critical level");
            return true;
        }

        bool validateBatteryTimes(const BatteryConfig &b, std::string *error)
        {
            if (b.capacityMah != 0 && !between(b.capacityMah, 500, 50000))
                return setError(error, "Battery: capacity must be 500 to 50000 mAh, or 0 if unknown");
            if (!between(b.saveReadIntervalSeconds, 10, 300))
                return setError(error, "Battery: power-saving read interval must be 10 to 300 seconds");
            if (!between(b.shutdownGraceSeconds, 10, 300))
                return setError(error, "Battery: warning time before sleep must be 10 to 300 seconds");
            return true;
        }

        // Another bus, the anemometer or the display button already has `pin`.
        bool batteryPinClashes(const Config &c, int pin)
        {
            const bool windSpeed = c.wind.enabled && pin == c.wind.speedPin;
            const bool button = c.display.enabled && c.display.buttonPin != DisplayConfig::BUTTON_UNSET && pin == c.display.buttonPin;
            return pinIn(busPins(c, true), pin) || windSpeed || button;
        }

        // Each wired pin a valid GPIO, none twice.
        bool batteryPinsDistinct(const std::array<int, 4> &pins, const BoardProfile &board)
        {
            for (size_t i = 0; i < pins.size(); ++i)
            {
                if (pins[i] < 0)
                    continue;
                if (!board.isValidGpio(pins[i]) || std::count(pins.begin() + static_cast<long>(i) + 1, pins.end(), pins[i]) != 0)
                    return false;
            }
            return true;
        }

        bool validateBatteryPins(const Config &c, const BoardProfile &board, std::string *error)
        {
            const std::array<int, 4> pins = batteryPins(c);
            if (!batteryPinsDistinct(pins, board))
                return setError(error, "Battery: pins must be valid and different");
            const auto charger = std::count_if(pins.begin() + 1, pins.end(), [](int pin) { return pin >= 0; });
            if (charger != 0 && charger != 3)
                return setError(error, "Battery: set all three charger pins or none");
            if (std::any_of(pins.begin(), pins.end(), [&c](int pin) { return pin >= 0 && batteryPinClashes(c, pin); }))
                return setError(error, "Battery: pin is already in use");
            if (pins[3] >= 0 && !board.isRtcGpio(pins[3]))
                return setError(error, "Battery: the USB power pin must be able to wake the device");
            return true;
        }

        bool validateBattery(const Config &c, const BoardProfile &board, std::string *error)
        {
            return validateBatteryLevels(c.battery, error) && validateBatteryTimes(c.battery, error) &&
                   validateBatteryPins(c, board, error);
        }

        bool validateAlertThresholds(const Config &c, std::string *error)
        {
            const AlertsConfig &a = c.alerts;
            if (a.cooldownSeconds > 86400)
                return setError(error, "Alerts: cooldown must be between 0 and 86400 seconds");
            if (a.sensorFaultDelaySeconds > AlertsConfig::MAX_SENSOR_FAULT_DELAY_SECONDS)
                return setError(error, "Alerts: sensor fault delay must be between 0 and 600 seconds");
            if (!inRange(a.dewRiskMarginC, 0.0F, 10.0F))
                return setError(error, "Alerts: dew risk margin must be between 0 and 10 degrees C");
            if (!inRange(a.clearSkyCloudPercent, 0.0F, 100.0F))
                return setError(error, "Alerts: clear sky threshold must be between 0 and 100 percent");
            if (!inRange(a.cloudedOverCloudPercent, 0.0F, 100.0F) || a.cloudedOverCloudPercent <= a.clearSkyCloudPercent)
                return setError(error, "Alerts: the clouded-over threshold must be above the clear threshold");
            if (!inRange(a.nightSunAltitudeDeg, -20.0F, 0.0F))
                return setError(error, "Alerts: night must start with the sun between 0 and -20 degrees");
            const LocationConfig &l = c.location;
            if (l.set && (!std::isfinite(l.latitude) || std::fabs(l.latitude) > 90.0 || !std::isfinite(l.longitude) ||
                          std::fabs(l.longitude) > 180.0))
                return setError(error, "Location: latitude must be -90..90 and longitude -180..180");
            return true;
        }

        bool validateAlertEvents(const Config &c, std::string *error)
        {
            const AlertsConfig &a = c.alerts;
            for (const auto &entry : eventSettings(a))
            {
                if (entry.second->level > 4)
                    return setError(error, "Alerts: event levels are 0 (off) to 4 (wake me)");
                if (!AlertsConfig::templateFits(entry.second->title, entry.second->message))
                    return setError(error, "Alerts: custom titles are up to 80 characters and messages up to 240");
            }
            if (a.sendMode != AlertsConfig::SendMode::Any && a.sendMode != AlertsConfig::SendMode::WhileConnected)
                return setError(error, "Alerts: when to send must be any or whileConnected");
            for (uint32_t seconds : {a.clientSilentSafetySeconds, a.clientSilentWeatherSeconds})
                if (seconds < AlertsConfig::MIN_CLIENT_SILENT_SECONDS || seconds > AlertsConfig::MAX_CLIENT_SILENT_SECONDS)
                    return setError(error, "Alerts: silence times must be between 30 and 3600 seconds");
            // NVS strings top out just under 4000 bytes; each stored part has its own key.
            if (c.alertsToJson(false, Config::AlertsPart::Main).size() > Config::MAX_ALERTS_JSON_BYTES ||
                c.alertsToJson(false, Config::AlertsPart::Client).size() > Config::MAX_ALERTS_JSON_BYTES ||
                c.alertsToJson(false, Config::AlertsPart::Battery).size() > Config::MAX_ALERTS_JSON_BYTES)
                return setError(error, "Alerts: the custom alert texts are too long in total - shorten some");
            return true;
        }

        bool validateAlertChannels(const AlertsConfig &a, std::string *error)
        {
            if (a.pushoverEnabled && (a.pushoverUserKey.empty() || a.pushoverAppToken.empty()))
                return setError(error, "Alerts: Pushover needs both a user key and an application token");
            if (a.ntfyEnabled && (!isHttpUrl(a.ntfyServer) || a.ntfyTopic.empty()))
                return setError(error, "Alerts: ntfy needs an http(s):// server and a topic");
            if (a.webhookEnabled && !isHttpUrl(a.webhookUrl))
                return setError(error, "Alerts: webhook URL must start with http:// or https://");
            return true;
        }
    } // namespace

    bool AlertsConfig::templateFits(const std::string &title, const std::string &message)
    {
        return utf8Length(title) <= MAX_TEMPLATE_TITLE && utf8Length(message) <= MAX_TEMPLATE_MESSAGE;
    }

    namespace ConfigDetail
    {
        bool validateAddresses(const Config &cfg, std::string *error)
        {
            if (!cfg.mqtt.broker.empty())
            {
                Net::Host host;
                const Net::HostError hostError = Net::parseHost(cfg.mqtt.broker, host);
                if (hostError != Net::HostError::None)
                    return setError(error, std::string("MQTT broker: ") + Net::hostErrorText(hostError));
            }
            const std::pair<bool, std::pair<const char *, const std::string *>> urls[] = {
                {cfg.alerts.webhookEnabled, {"Alerts: webhook URL: ", &cfg.alerts.webhookUrl}},
                {cfg.alerts.ntfyEnabled, {"Alerts: ntfy server: ", &cfg.alerts.ntfyServer}},
            };
            for (const auto &entry : urls)
            {
                if (!entry.first)
                    continue;
                Net::HttpUrl url;
                Net::HostError hostError = Net::HostError::None;
                const Net::UrlError urlError = Net::parseHttpUrl(*entry.second.second, url, &hostError);
                if (urlError != Net::UrlError::None)
                    return setError(error, entry.second.first + Net::urlErrorText(urlError, hostError));
            }
            for (const std::string *server : {&cfg.ntp.server1, &cfg.ntp.server2})
            {
                if (Net::isIpv6Literal(*server))
                    return setError(error, std::string("NTP server: ") + Net::NTP_IPV6_TEXT);
            }
            return true;
        }
    } // namespace ConfigDetail

    bool Config::validate(std::string *error) const
    {
        return validate(boardProfile(BUILD_BOARD), error);
    }

    bool Config::validate(const BoardProfile &board, std::string *error) const
    {
        using Check = bool (*)(const Config &, const BoardProfile &, std::string *);
        static const Check CHECKS[] = {
            [](const Config &c, const BoardProfile &, std::string *e) { return validateIdentity(c, e); },
            [](const Config &c, const BoardProfile &, std::string *e) { return validateTimeSources(c, e); },
            [](const Config &c, const BoardProfile &, std::string *e) { return validateWifiAndMqtt(c, e); },
            validateAuthAndNtp,
            [](const Config &c, const BoardProfile &b, std::string *e) { return validateRain(c.rain, b, e); },
            validateSky,
            [](const Config &c, const BoardProfile &, std::string *e) { return validateCloudDetection(c.cloudDetection, e); },
            [](const Config &c, const BoardProfile &, std::string *e) { return validateAlpaca(c.alpaca, e); },
            validateWindAndBle,
            validateDisplay,
            [](const Config &c, const BoardProfile &, std::string *e) { return validateStatusLed(c.statusLed, e); },
            validateBattery,
            [](const Config &c, const BoardProfile &, std::string *e) { return validateAlertThresholds(c, e); },
            [](const Config &c, const BoardProfile &, std::string *e) { return validateAlertEvents(c, e); },
            [](const Config &c, const BoardProfile &, std::string *e) { return validateAlertChannels(c.alerts, e); },
        };
        for (Check check : CHECKS)
            if (!check(*this, board, error))
                return false;
        return true;
    }
} // namespace SQM
