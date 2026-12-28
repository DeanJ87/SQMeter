#pragma once

#include <string>
#include <optional>
#include <cstdint>
#include <cstddef>

#include "BoardProfile.h"
#include "DisplayTypes.h"
#include "StatusLed.h"
#include "SensorTypes.h"

namespace SQM
{

    enum class TimeSource
    {
        NTP = 0,
        GPS = 1
    };

    struct WiFiConfig
    {
        std::string ssid;
        std::string password;
        std::string hostname;
        bool mdns = true; // advertise <hostname>.local and the HTTP service
        bool ipv6 = true; // dual stack on the joined network (spec 015); applies at restart
        bool autoReconnect;
        uint32_t reconnectDelayMs;
        uint32_t maxReconnectDelayMs;
    };

    struct MQTTConfig
    {
        bool enabled;
        std::string broker;
        uint16_t port;
        std::string username;
        std::string password;
        std::string topic; // base topic: <topic>/state, /safe, /alerts, ...
        uint32_t publishIntervalMs;
        // What <topic>/state (and the other topics) carry; see
        // specs/013-data-interfaces/contracts/mqtt-topics.md.
        struct Publish
        {
            bool sky = true; // light + sky quality
            bool environment = true;
            bool clouds = true; // IR temperatures + cloud cover
            bool gps = true;
            bool rain = true;
            bool wind = true;
            bool battery = true;      // battery group (spec 032)
            bool safety = true;       // <topic>/safe and <topic>/safety
            bool diagnostics = false; // <topic>/diagnostics
        } publish;
        bool homeAssistant = false; // MQTT discovery
        std::string discoveryPrefix = "homeassistant";
    };

    struct OTAConfig
    {
        bool enabled;
        std::string password;
    };

    struct AuthConfig
    {
        bool enabled;
        std::string username;
        std::string password;
    };

    // What this device hands to a paired device (spec 037). Off by default.
    struct SharingConfig
    {
        // GET /api/secrets: the MQTT password, ntfy token and Pushover keys,
        // to a correct login while a device password is set.
        bool secrets = false;
    };

    struct NTPConfig
    {
        bool enabled;
        std::string server1;     // Primary NTP server (e.g., "pool.ntp.org")
        std::string server2;     // Secondary NTP server (optional fallback)
        std::string timezone;    // POSIX timezone string (e.g., "PST8PDT,M3.2.0,M11.1.0")
        uint32_t syncIntervalMs; // How often to sync with NTP (default: 1 hour)
    };

    struct GPSConfig
    {
        bool enabled;
        uint8_t rxPin;
        uint8_t txPin;
        uint32_t baudRate;
    };

    struct RainConfig
    {
        bool enabled;
        uint8_t rxPin;
        uint8_t txPin;
        uint32_t baudRate;
        bool debugUart;
        std::string mode;       // retained for compatibility; RG-15 uses polling only
        std::string resolution; // "high", "low", or "switch"
        std::string units;      // "metric", "imperial", or "switch"
        uint32_t pollIntervalMs;
        uint32_t rainClearDelayMs;
        bool dailyResetEnabled;
        uint8_t dailyResetHour;
        uint8_t dailyResetMinute;
    };

    struct SensorConfig
    {
        uint32_t readIntervalMs;
        uint8_t i2cSDA;
        uint8_t i2cSCL;
        uint32_t i2cFrequency;
        // Second I2C bus (Wire1) for the SQM-L (spec 030); 255 = not wired.
        static constexpr uint8_t PIN_UNSET = 255;
        uint8_t i2c2SDA = PIN_UNSET;
        uint8_t i2c2SCL = PIN_UNSET;
        bool i2c2Configured() const { return i2c2SDA != PIN_UNSET && i2c2SCL != PIN_UNSET; }
    };

    // Which sky sensors run and which one's reading counts (spec 030). The
    // authoritative sensor feeds every single-value consumer (readings sky,
    // safety, Alpaca, BLE, alerts, Home Assistant); there is no fallback.
    struct SkyConfig
    {
        bool sqmEnabled = true;   // wide sensor on I2C-1
        bool sqmlEnabled = false; // narrow sensor on I2C-2
        SkyRole authoritative = SkyRole::Sqm;
        bool showOther = true; // dashboard shows the other reading and the difference
    };

    struct SkyAveragingConfig
    {
        uint16_t windowSeconds;
    };

    struct SkyCalibrationConfig
    {
        bool enabled;
        float sqmOffset;
        float darkVisibleOffset;
        float darkFullOffset;
        float darkIrOffset;
        uint32_t darkSampleCount;
        int64_t darkCalibratedAt;
    };

    struct CloudDetectionConfig
    {
        float clearSkyThreshold;  // °C, corrected delta below which sky is clear (default: -13.0)
        float cloudyThreshold;    // °C, corrected delta above which sky is overcast (default: -3.0)
        float humidityCorrection; // k1 factor for humidity correction (default: 0.75)
    };

    // Thresholds for the native ASCOM Alpaca SafetyMonitor's "is it safe"
    // evaluation, ported from the SQMeter-ASCOM-Alpaca Go bridge's config.
    // Each *_enabled flag matches that bridge's "if configured" semantics -
    // disabled thresholds never contribute to an unsafe verdict.
    struct AlpacaConfig
    {
        bool enabled;               // master switch for the Alpaca HTTP+UDP endpoints
        bool manualOverrideUnsafe;  // force SafetyMonitor.IsSafe = false regardless of readings
        uint32_t staleAfterSeconds; // sensor data older than this counts as unsafe

        bool cloudCoverEnabled;
        float cloudCoverUnsafePercent;

        bool sqmMinEnabled;
        float sqmMinSafe;

        bool humidityMaxEnabled;
        float humidityMaxSafe;

        bool dewpointMarginEnabled;
        float dewpointMarginMinC;

        // Rain (RG-15). Rain is checked even when the other sensors are
        // stale - nothing should ever mask "it's raining".
        bool rainUnsafeEnabled;  // raining (incl. the rainClearDelayMs hold-off) => unsafe
        bool rainSensorRequired; // rain sensor enabled but offline/stale/lens fault => unsafe
        // Rain needs cloud (spec 036): rain under a fresh, healthy clear-sky
        // reading below this cloud cover is treated as dew, not unsafe. Rain
        // is always trusted when the IR sky sensor can't be.
        bool rainNeedsCloud;
        uint8_t rainNeedsCloudPercent; // 1-100: at or above it, rain is confirmed

        // Wind (anemometer). Like rain, checked regardless of the other
        // sensors' freshness.
        bool windSpeedUnsafeEnabled;
        float windSpeedUnsafeMs; // 2-minute mean wind speed
        bool windGustUnsafeEnabled;
        float windGustUnsafeMs; // 10-minute peak gust

        // Battery (spec 032). Like rain and wind, checked regardless of the
        // other sensors' freshness; missing battery data is unsafe.
        bool batteryEnabled;
        uint8_t batteryMinPercent; // unsafe below this charge
        bool batteryAlert;         // Battery rule alert at Urgent when it trips
        bool batteryPhoneAlarm;    // ring paired phones when it trips (BLE build)

        // Conditions must stay continuously safe this long before IsSafe
        // flips back to true (0 = report safe immediately).
        uint32_t safeDelaySeconds;
        // While safe, an unsafe verdict must last this long before IsSafe
        // flips to false (0 = at once). Rain, manual override and a battery
        // shutdown are always reported at once.
        uint32_t unsafeDelaySeconds;
    };

    // Push notifications for safety/rain/sensor events. Persisted under its
    // own NVS key (see Config::save) - ESP-IDF caps NVS strings at 4000
    // bytes, and the main config JSON is already close to that.
    struct AlertsConfig
    {
        bool enabled; // master switch

        // Per event: how loudly to alert (0 off, 1 quiet, 2 normal, 3 urgent,
        // 4 wake me - also rings paired phones) and an optional Pushover sound.
        struct EventSetting
        {
            uint8_t level;
            std::string sound;
            // Custom text with {variables}; empty uses the built-in wording.
            std::string title;
            std::string message;
        };
        static constexpr size_t MAX_TEMPLATE_TITLE = 80;
        static constexpr size_t MAX_TEMPLATE_MESSAGE = 240;
        // Custom wording within the limits, counted in characters (as the
        // web UI counts them), not UTF-8 bytes.
        static bool templateFits(const std::string &title, const std::string &message);
        EventSetting unsafe;
        EventSetting safe;
        EventSetting rainStarted;
        EventSetting rainStopped;
        EventSetting sensorFault; // includes the RG-15 lens fault
        EventSetting sensorRecovered;
        EventSetting dewRisk;
        EventSetting clearSky;
        EventSetting cloudedOver;
        // The imaging app (any Alpaca client) stops checking a device, comes
        // back, or disconnects normally. Persisted under their own NVS key.
        EventSetting clientLost;
        EventSetting clientBack;
        EventSetting clientDisconnected;
        // Battery events (spec 032). Persisted under a third NVS key.
        EventSetting batteryLow;
        EventSetting batteryCritical;
        EventSetting batteryShutdown; // going to sleep: battery empty
        EventSetting powerRestored;
        EventSetting chargeComplete;
        EventSetting chargeFault;
        // Rain needs cloud (spec 036): stored with the battery events.
        EventSetting dewSuspected;

        float dewRiskMarginC;          // temperature within this of the dew point
        float clearSkyCloudPercent;    // clear below this
        float cloudedOverCloudPercent; // clouded over above this
        bool skyNightOnly;             // sky alerts only while the sun is below nightSunAltitudeDeg
        bool safetyNightOnly;          // safe/unsafe alerts only then too
        // When alerts are sent: any time (unless paused), or only while an
        // imaging app has an Alpaca device connected.
        enum class SendMode : uint8_t
        {
            Any = 0,
            WhileConnected = 1,
        };
        SendMode sendMode;
        bool armWithAlpaca; // legacy form of sendMode, still written for older firmware
        // How long a device may go without a request before "the imaging app
        // stops checking" (seconds, 30-3600).
        uint32_t clientSilentSafetySeconds;
        uint32_t clientSilentWeatherSeconds;
        static constexpr uint32_t MIN_CLIENT_SILENT_SECONDS = 30;
        static constexpr uint32_t MAX_CLIENT_SILENT_SECONDS = 3600;
        float nightSunAltitudeDeg; // -0.833 sunset, -12 nautical, -18 astronomical
        uint32_t cooldownSeconds;  // min time between notifications of the same kind
        // A sensor fault (and its recovery) must last this long before it's
        // alerted, so a sensor that drops out briefly doesn't page anyone.
        // Alerts only: the safety verdict still sees the fault at once.
        uint32_t sensorFaultDelaySeconds;
        static constexpr uint32_t MAX_SENSOR_FAULT_DELAY_SECONDS = 600;

        // Channels
        bool pushoverEnabled;
        std::string pushoverUserKey;
        std::string pushoverAppToken;
        std::string pushoverSound; // default Pushover sound for events without their own

        bool ntfyEnabled;
        std::string ntfyServer; // e.g. https://ntfy.sh
        std::string ntfyTopic;
        std::string ntfyToken; // optional access token

        bool webhookEnabled;
        std::string webhookUrl;
        std::string webhookAuthHeader; // optional Authorization header value
        bool webhookInsecureTls;       // skip certificate checks (self-signed LAN servers only)

        bool mqttEnabled; // publish to <mqtt topic>/alerts and retained <mqtt topic>/safety
    };

    // Cup anemometer + optional wind vane (see docs/hardware/wind.md).
    struct WindConfig
    {
        bool enabled;
        uint8_t speedPin;         // reed-switch anemometer, internal pull-up
        bool directionEnabled;    // AS5600 vane on the main I2C bus (0x36)
        float kmhPerHz;           // 2.4 Misol/Argent/SparkFun, 3.621 Davis 6410
        float directionOffsetDeg; // added to the vane reading to correct mounting
    };

    // Observing site, for working out when it's dark. A GPS fix takes
    // precedence; this is the fallback.
    struct LocationConfig
    {
        bool set;
        double latitude;
        double longitude;
        bool showSunMoon; // Sun & Moon card on the dashboard
    };

    // Only used by the esp32dev-ble firmware build; ignored elsewhere.
    struct BleConfig
    {
        bool enabled; // advertise the SQMeter GATT service (takes effect after a restart)

        // Phone alarm service (pairing required). Without a passkey the
        // alarm/ack/heartbeat characteristics aren't offered at all. Events
        // set to "wake me" in the alert settings ring paired phones.
        std::string passkey; // 6 digits, entered on the phone when pairing
    };

    // Li-ion pack with a MAX17048 fuel gauge and an MCP73871 charger (spec 032).
    // Everything acts only while a gauge is detected.
    struct BatteryConfig
    {
        static constexpr uint8_t PIN_UNSET = 255;
        bool enabled = true; // monitoring
        uint8_t lowPercent = 20;
        uint8_t criticalPercent = 10;
        uint8_t shutdownPercent = 5;
        uint16_t capacityMah = 0; // 0 = unknown
        bool powerSaving = true;
        uint16_t saveReadIntervalSeconds = 30;
        uint16_t shutdownGraceSeconds = 30;
        uint8_t alertPin = PIN_UNSET; // gauge ALRT (diagnostics only)
        uint8_t stat1Pin = PIN_UNSET; // charger STAT1/STAT2/PG: all set or none
        uint8_t stat2Pin = PIN_UNSET;
        uint8_t pgPin = PIN_UNSET; // must be RTC-capable (wakes the device)
        bool chargerPins() const { return stat1Pin != PIN_UNSET && stat2Pin != PIN_UNSET && pgPin != PIN_UNSET; }
    };

    // Optional SSD1306 OLED on the main I2C bus (spec 031); the struct lives in
    // lib/DisplayLogic so the display controller can read it.
    using DisplayConfig = Display::Settings;

    struct Config
    {
        WiFiConfig wifi;
        MQTTConfig mqtt;
        OTAConfig ota;
        AuthConfig auth;
        SharingConfig sharing;
        NTPConfig ntp;
        GPSConfig gps;
        RainConfig rain;
        SensorConfig sensor;
        SkyAveragingConfig skyAveraging;
        SkyCalibrationConfig skyCalibration;
        // The SQM-L's own averaging and calibration (skyAveraging /
        // skyCalibration stay the SQM's).
        SkyConfig sky;
        SkyAveragingConfig skyAveragingL;
        SkyCalibrationConfig skyCalibrationL;
        CloudDetectionConfig cloudDetection;
        AlpacaConfig alpaca;
        AlertsConfig alerts;
        BleConfig ble;
        WindConfig wind;
        LocationConfig location;
        DisplayConfig display;
        StatusLed::Settings statusLed; // the board's status LED (specs/040)
        BatteryConfig battery;
        std::string deviceName;
        // "en" or a supported code (specs/023-i18n). A fixed array, not
        // std::string: Config is copied in many places and this keeps each copy cheap.
        char language[12] = "en";
        TimeSource primaryTimeSource;   // Primary time source
        TimeSource secondaryTimeSource; // Fallback time source

        const SkyAveragingConfig &averaging(SkyRole role) const { return role == SkyRole::Sqml ? skyAveragingL : skyAveraging; }
        SkyAveragingConfig &averaging(SkyRole role) { return role == SkyRole::Sqml ? skyAveragingL : skyAveraging; }
        const SkyCalibrationConfig &calibration(SkyRole role) const { return role == SkyRole::Sqml ? skyCalibrationL : skyCalibration; }
        SkyCalibrationConfig &calibration(SkyRole role) { return role == SkyRole::Sqml ? skyCalibrationL : skyCalibration; }
        bool skyEnabled(SkyRole role) const { return role == SkyRole::Sqml ? sky.sqmlEnabled : sky.sqmEnabled; }

        static constexpr const char *TAG = "Config";
        static constexpr size_t MAX_PERSISTED_JSON_BYTES = 5100;

        // Persistence (src/ConfigStore.cpp, firmware only).
        // Loads the stored config into `out`. False (with `out` unspecified)
        // if nothing valid is stored.
        static bool load(Config &out);
        bool save() const;
        // Defaults for the board this firmware is built for (BUILD_BOARD), or
        // for another board (native tests).
        static Config createDefault();
        static Config createDefault(Board board);

        std::string toJson(bool redactSecrets = false, bool includeAlerts = true) const;
        // The alerts settings as stored: Main under the "alerts" NVS key, Client
        // (the imaging-app events and silence times) under their own key so
        // each stays under the NVS string limit; Battery (the battery events,
        // spec 032) has a third key. All is what the API shows.
        enum class AlertsPart : uint8_t
        {
            All,
            Main,
            Client,
            Battery,
        };
        static constexpr size_t MAX_ALERTS_JSON_BYTES = 3900;
        // The stored document: the main JSON with each stored alerts part
        // spliced in ("alerts", "alertsClient", "alertsBattery"); an empty
        // part is left out. What load() parses (src/ConfigStore.cpp).
        static std::string spliceStored(
            const std::string &main, const std::string &alerts, const std::string &client, const std::string &battery);
        std::string alertsToJson(bool redactSecrets = false, AlertsPart part = AlertsPart::All) const;
        bool validate(std::string *error = nullptr) const;
        // Same, with another board's GPIO rules (native tests).
        bool validate(const BoardProfile &board, std::string *error = nullptr) const;
        // `error` (if given) gets the reason a config is rejected - the same
        // message the web UI shows.
        static std::optional<Config> fromJson(const std::string &json, const Config *baseConfig = nullptr, std::string *error = nullptr);
        // Applies JSON on top of `cfg` in place and validates. On failure
        // `cfg` may be partially updated.
        static bool applyJson(const std::string &json, Config &cfg, bool preserveSecretPlaceholders, std::string *error = nullptr);
        // Settings > Network "Test connection" sends the form as shown, so an unchanged password
        // arrives as the mask. Returns the password to try: what was typed; or the saved one when
        // the form still shows the mask (or is blank) and names the saved broker, port and user.
        // A masked password for any other broker returns nothing (refused): the saved secret is
        // never sent to a host it wasn't saved for.
        struct MqttTestTarget
        {
            std::string broker;
            uint16_t port = 0;
            std::string username;
            std::string password;
        };
        static std::optional<std::string> mqttTestPassword(const MQTTConfig &saved, const MqttTestTarget &target);
    };

} // namespace SQM
