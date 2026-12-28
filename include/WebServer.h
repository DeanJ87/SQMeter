#pragma once

#include "Config.h"
#include <atomic>
#include "sensors/TSL2591Sensor.h"
#include "sensors/BME280Sensor.h"
#include "sensors/MLX90614Sensor.h"
#include "sensors/GPSSensor.h"
#include "sensors/RG15Sensor.h"
#include "sensors/WindSensor.h"
#include "sensors/MAX17048Sensor.h"
#include "PowerManager.h"
#include "DeviceCore.h"
#include "TimeManager.h"
#include "MQTTClient.h"
#include "OtaUpdater.h"
#include "LanguagePack.h"
#include "SafetyEvaluator.h"
#include "ObservingConditionsMapper.h"
#include "AlpacaProtocol.h"
#include "AlpacaRouter.h"
#include "Readings.h"
#include "AlertDispatcher.h"
#include "AlertEngine.h"
#include "SafetyStatus.h"
#include "StatusLed.h"
#include "BleService.h"
#include "ConfigBackup.h"
#include "SharedSecrets.h"
#include "WebStallMonitor.h"
#include <atomic>
#include <ESPAsyncWebServer.h>
#include <AsyncWebSocket.h>
#include <map>
#include <mutex>
#include <ArduinoJson.h>
#include <memory>
#include <vector>
#include <AsyncUDP.h>
#include <functional>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

namespace SQM
{
    class OledDisplay;

    class WebServer
    {
        friend class LanguagePack;

    public:
        using GetConfigCallback = std::function<const Config &()>;
        using SaveConfigCallback = std::function<bool(const Config &)>;
        // Saves alpaca.manualOverrideUnsafe alone (no MQTT reconnect or sensor
        // reconfigure): the manual safety hold set or cleared (spec 035 FR-008).
        using ManualOverrideCallback = std::function<bool(bool forceUnsafe)>;

        // The sensors the server reads and acts on (calibration, RG-15 commands).
        struct Sensors
        {
            TSL2591Sensor &tsl;  // SQM (I2C-1)
            TSL2591Sensor &tslL; // SQM-L (I2C-2), spec 030
            BME280Sensor &bme;
            MLX90614Sensor &mlx;
            GPSSensor &gps;
            RG15Sensor &rg15;
            WindSensor &wind;
            MAX17048Sensor &battery; // fuel gauge and charger lines, spec 032
        };

        WebServer(
            const Sensors &sensors, TimeManager *timeMgr, MQTTClient *mqtt, GetConfigCallback getConfig, SaveConfigCallback saveConfig);
        ~WebServer();

        // Delete copy operations
        WebServer(const WebServer &) = delete;
        WebServer &operator=(const WebServer &) = delete;

        void begin();
        void handle();
        void refreshSensorSnapshot(uint32_t dataTimestampMs);
        // The battery power policy (spec 032): its state for the snapshot and
        // its one-shots for the alerts. Set once at start-up.
        void setPowerManager(PowerManager *manager) { powerManager = manager; }
        // The status LED's state ("none" without one) and the boot I2C scans, for /api/status.
        void setStatusLedState(const char *state) { statusLedState = state; }
        // POST /api/led/test, taken by the loop task.
        bool takeLedTestRequest() { return ledTestRequested.exchange(false); }
        void setI2cDevices(const String &bus1, const String &bus2)
        {
            i2cDevices = bus1;
            i2c2Devices = bus2;
        }
        // Set once at start-up, before begin().
        void setManualOverrideCallback(ManualOverrideCallback callback) { manualOverrideCallback = std::move(callback); }
        // No alert queued or being delivered (the shutdown waits for it).
        bool alertsIdle() const;
        // The driver of a sky sensor (spec 030).
        TSL2591Sensor &skySensor(SkyRole role) const { return role == SkyRole::Sqml ? tslSensorL : tslSensor; }
        SafetyStatus getSafetyStatus() const;
        // Night, sensor health and weather safety for the status LED (uptime left 0).
        StatusLed::Inputs statusLedInputs() const;

        // Broadcast sensor data to Dashboard WebSocket clients
        void broadcastSensorData();

        // Broadcast status data to System WebSocket clients
        void broadcastStatusData();

        // OTA update status
        void setOTAProgress(int progress);
        void setOTAError(const char *error);

        // The optional OLED (spec 031): status, routes and its view.
        void setDisplay(OledDisplay *oled) { display = oled; }
        // Hands the display the latest readings and night (after each refresh).
        void feedDisplay(const Core::DisplayNetwork &network);

        // The setup screen is trying new WiFi credentials (POST /api/wifi/connect).
        bool isWifiConnectPending() const { return wifiConnectActive; }
        // Bluetooth is switched on but hasn't started yet (see startBle()).
        bool isBleStartPending() const { return bleStartPending; }
        static bool scheduleRestart(uint32_t delayMs);

    private:
        static constexpr const char *TAG = "WebServer";
        static constexpr uint16_t PORT = 80;
        static constexpr uint32_t WS_SENSOR_BROADCAST_INTERVAL_MS = 1000; // Sensors update every 1s
        static constexpr uint32_t WS_STATUS_BROADCAST_INTERVAL_MS = 2000; // Status updates every 2s
        static constexpr uint32_t WIFI_CONNECT_TIMEOUT_MS = 10000;

        AsyncWebServer server;
        AsyncWebSocket wsSensors; // /ws/sensors for Dashboard
        AsyncWebSocket wsStatus;  // /ws/status for System page
        // Live-update clients closed since boot (spec 011 FR-008): the oldest
        // past the per-endpoint limit, and ones that stopped reading.
        uint32_t wsReplaced = 0;
        uint32_t wsStalled = 0;
        // Live-update clients by id, with when each one's queue was first seen
        // full (0 = not full). Events arrive on the network task, the sweep
        // runs on the loop task.
        std::map<uint32_t, uint32_t> wsSensorClients;
        std::map<uint32_t, uint32_t> wsStatusClients;
        std::mutex wsClientsLock;
        // Imaging-app connections restored after a restart the device caused.
        bool alpacaConnectionsRestored = false;
        // Web-stall diagnostics (lib/WebHealth): sampled by the loop task,
        // read by /api/status on the network task.
        static constexpr uint32_t WEB_HEALTH_SAMPLE_MS = 1000;
        WebHealth::WebStallMonitor webStalls;
        mutable std::mutex webHealthLock;
        uint32_t lastWebHealthSample = 0;
        void sampleWebHealth(uint32_t now);

        TSL2591Sensor &tslSensor;
        TSL2591Sensor &tslSensorL;
        BME280Sensor &bmeSensor;
        MLX90614Sensor &mlxSensor;
        GPSSensor &gpsSensor;
        RG15Sensor &rg15Sensor;
        WindSensor &windSensor;
        MAX17048Sensor &batterySensor;
        PowerManager *powerManager = nullptr;
        std::atomic<const char *> statusLedState{"none"};
        std::atomic<bool> ledTestRequested{false};
        String i2cDevices; // set once in setup, before the server starts
        String i2c2Devices;
        TimeManager *timeManager;
        MQTTClient *mqttClient;
        GetConfigCallback getConfigCallback;
        SaveConfigCallback saveConfigCallback;

        uint32_t lastSensorBroadcast;
        uint32_t lastStatusBroadcast;
        uint32_t lastAlertsRevision = 0;
        std::atomic<uint32_t> configRevision{0};
        uint32_t lastConfigRevision = 0;
        SensorSnapshot sensorSnapshot;
        SemaphoreHandle_t sensorSnapshotMutex;
        bool wifiConnectActive;
        bool wifiConnectConfigSaved;
        uint32_t wifiConnectStartedAt;
        std::string pendingWifiSSID;
        std::string pendingWifiPassword;

        std::unique_ptr<OtaUpdater> otaUpdater;
        std::unique_ptr<LanguagePack> languagePack;

        AsyncUDP alpacaDiscoveryUdp; // answers in the network task, not the main loop
        // IPv6 discovery (ff12::a1:2345) needs an IPv6 address first; retried from handle().
        bool alpacaIpv6Pending = false;
        uint32_t lastAlpacaIpv6Attempt = 0;
        void retryAlpacaIpv6Discovery(uint32_t now);
        // begin(), step by step.
        void restoreAlertSchedule();
        void subscribeArmCommands();
        void startBle();
        void startPendingBle(uint32_t now);
        void sendPendingAlertTest();
        void startAlpacaDiscovery();
        static void handleNotFound(AsyncWebServerRequest *request);
        // The Alpaca HTTP API lives in lib/AlpacaLogic (Alpaca::Router) so the
        // CI simulator runs the same code; this feeds it the device's state.
        class AlpacaBackend : public Alpaca::Backend
        {
        public:
            explicit AlpacaBackend(WebServer &owner)
                : owner(owner)
            {
            }
            bool alpacaEnabled() const override;
            bool isSafe() const override;
            Alpaca::ObservingConditionsSnapshot observingConditions() const override;
            std::string serverName() const override;
            std::string location() const override;
            std::string timestampUtc() const override;

        private:
            WebServer &owner;
        };
        static Alpaca::ServerIdentity alpacaIdentity();
        AlpacaBackend alpacaBackend{*this};
        Alpaca::Router alpacaRouter{alpacaBackend, alpacaIdentity()};

        SafetyStatus safetyStatus;
        Alpaca::SafeDelayFilter safeDelayFilter;
        Alpaca::RainTrustLatch rainTrust; // Rain needs cloud (spec 036); the safety pass only
        SemaphoreHandle_t safetyMutex = xSemaphoreCreateMutex();
        TaskHandle_t loopTaskHandle = nullptr;
        uint32_t lastSafetyEvaluation = 0;
        // Bluetooth starts this long after begin(), not alongside WiFi: their
        // combined start-up current browns out a marginal supply.
        static constexpr uint32_t BLE_START_DELAY_MS = 5000;
        bool bleStartPending = false;
        uint32_t bleStartAt = 0;
        static constexpr uint32_t SAFETY_EVALUATION_INTERVAL_MS = 1000;
        void updateSafetyStatus();

        // Safety holds (specs/035-safety-holds, src/WebServerHolds.cpp). Set
        // and cleared from HTTP (AsyncTCP task) and MQTT (loop task); stored
        // in NVS on every change.
        Alpaca::SafetyHolds holds;
        SemaphoreHandle_t holdsMutex = xSemaphoreCreateMutex();
        ManualOverrideCallback manualOverrideCallback;
        struct HoldsView
        {
            std::vector<std::string> reasons; // for the evaluation
            std::vector<std::string> labels;  // for the history
        };
        void restoreHolds();
        static void storeHolds(const std::string &stored);
        void setupHoldRoutes();
        // Passwords for a paired device (specs/037-share-secrets, src/WebServerSecrets.cpp).
        SharedSecrets::LoginLock secretsLoginLock;
        void setupSecretsRoutes();
        void handleGetSecrets(AsyncWebServerRequest *request);
        void subscribeHoldCommands();
        void handleHold(AsyncWebServerRequest *request);
        Core::HoldOutcome runHoldCommand(const Core::HoldCommand &command);
        void recordHoldEvent(const Core::HoldCommand &command, const Core::HoldOutcome &outcome, const SafetyStatus &status);
        void applyManualOverride(bool forceUnsafe);
        void syncManualHold(bool forceUnsafe);
        // Lifts holds whose time has come; the holds as the evaluation needs them.
        HoldsView tickHolds(uint32_t now);

        // Alerts
        Alerts::AlertEngine alertEngine;
        bool alertEngineSeeded = false;

        // When alerts go out (specs/021): the send mode and the pause state
        // ("armed"), with why and since when. Saved in NVS. Pause/resume
        // requests come from HTTP (AsyncTCP task) and MQTT; the loop task
        // applies them, and Alpaca connects in the alert pass.
        Alerts::AlertSchedule alertSchedule;
        // -1 none, else source * 2 + (resume ? 1 : 0), source an Alerts::ScheduleReason.
        std::atomic<int8_t> pendingArm{-1};
        static int8_t encodeArm(bool resume, Alerts::ScheduleReason source)
        {
            return static_cast<int8_t>(static_cast<int>(source) * 2 + (resume ? 1 : 0));
        }
        // Whether the imaging app is still checking each Alpaca device.
        Alpaca::ClientWatch clientWatch;
        // Copies for the HTTP handlers, which run on the AsyncTCP task.
        Alerts::ScheduleState scheduleShared;
        Alpaca::ClientWatch clientWatchShared;
        mutable portMUX_TYPE scheduleLock = portMUX_INITIALIZER_UNLOCKED;
        void shareSchedule();
        Alerts::ScheduleState sharedSchedule() const; // with any pending pause/resume applied
        Alpaca::ClientWatch sharedClientWatch() const;
        uint32_t mqttArmedConnection = 0xFFFFFFFF;
        void applyPendingArm();
        void scheduleChanged(bool wasSending);
        void publishArmedState();
        std::unique_ptr<AlertDispatcher> alertDispatcher;
        // Set by the HTTP handler, sent from the loop task. event < 0 is the
        // plain channel test; otherwise an index into the sample events.
        struct PendingAlertTest
        {
            uint8_t mask = 0;
            const Core::SampleAlert *sample = nullptr; // nullptr: the generic test
            uint8_t level = 2;
            char sound[33] = {};
            char title[AlertsConfig::MAX_TEMPLATE_TITLE + 1] = {};
            char message[AlertsConfig::MAX_TEMPLATE_MESSAGE + 1] = {};
        };
        PendingAlertTest pendingAlertTest;
        portMUX_TYPE pendingAlertTestLock = portMUX_INITIALIZER_UNLOCKED;
        uint32_t mqttSafetyConnection = 0xFFFFFFFF;
        uint32_t mqttStatePublishedAt = 0;
        uint32_t mqttStateConnection = 0xFFFFFFFF;
        uint32_t mqttDeviceConnection = 0xFFFFFFFF; // spec 038: <base>/device sent on this connection
        bool mqttDeviceHadBootTime = false;
        std::string discoveryKey;
        uint32_t discoveryConnection = 0xFFFFFFFF;
        Readings::DiscoveryDevice discoveryDevice;
        bool discoveryWasOn = false;
        Readings::Snapshot buildReadings() const;
        void appendDiagnostics(JsonObject root, const SensorSnapshot &snapshot) const;
        void publishMqttReadings(uint32_t now);
        void publishMqttDevice();
        void publishDiscovery(const MQTTConfig &mqtt, const Readings::Groups &groups);
        bool mqttSafetyPublished = false;
        bool mqttLastPublishedSafe = false;
        uint32_t mqttSafetyPublishedAt = 0;
        static constexpr uint32_t MQTT_SAFETY_REPUBLISH_MS = 60000;
        void processAlerts(const SafetyStatus &status);
        void seedAlertEngine();
        void watchClients(Alerts::AlertInputs &inputs, const Config &cfg, const std::string &localTime);
        void updateBle(const Alerts::AlertInputs &inputs, const Core::AlertSources &sources);
        void sendAlerts(const Core::AlertStep &step, const Core::AlertSources &sources, const SensorSnapshot &snapshot, uint32_t epoch);
        void forwardBleAcks(const Config &cfg, const SensorSnapshot &snapshot);

        static Core::NightState computeNight(const SensorSnapshot &snapshot, const Config &cfg);
        // What the settings dependencies need to know (lib/SettingsDeps).
        Deps::Facts settingsFacts(const SensorSnapshot &snapshot) const;
        // Alert channels switched on but inactive, with the reason. Alerts
        // being off doesn't block: tests work while alerts are off.
        ChannelBlocks channelBlocks(const SensorSnapshot &snapshot) const;
        // "HH:MM" and "YYYY-MM-DD" in the device's time zone, or "--:--"/"--" before the clock is set.
        static void localClock(std::string &timeText, std::string &dateText);
        void publishMqttSafety(const SafetyStatus &status);
        void setupAlertRoutes();
        void handleAlertTest(AsyncWebServerRequest *request);
        void handleAlertsClear(AsyncWebServerRequest *request);
        void handleBleAck(AsyncWebServerRequest *request);
        void handleBleForgetBonds(AsyncWebServerRequest *request);
        void handleArm(AsyncWebServerRequest *request, bool armed);
        void handleAlertsArmed(AsyncWebServerRequest *request);
        void handleAlertsRecent(AsyncWebServerRequest *request);

        BleService ble;

        // Setup route handlers
        void setupStaticRoutes();
        void setupAPIRoutes();
        void setupWebSocket();
        void setupOTA();
        void handleFsUploadDone(AsyncWebServerRequest *request);
        void handleFirmwareUploadDone(AsyncWebServerRequest *request);
        void setupGithubUpdates();
        void handleUpdatesCheck(AsyncWebServerRequest *request);
        // One update check at a time, in its own task (see handleUpdatesCheck).
        struct UpdatesCheckJob
        {
            AsyncWebServerRequestPtr request;
            OtaUpdater *ota;
            std::string track;
        };
        static constexpr uint32_t UPDATES_CHECK_STACK_BYTES = 12288;
        static inline std::atomic<bool> updatesCheckRunning{false};
        static void runUpdatesCheck(void *arg);
        static std::string releasesJson(const std::vector<GithubRelease> &releases);
        void handleUpdatesApply(AsyncWebServerRequest *request, JsonVariant &json);
        void setupAlpacaRoutes();
        void handleAlpacaRequest(AsyncWebServerRequest *request);

        // API endpoint handlers
        void handleGetStatus(AsyncWebServerRequest *request);
        void handleGetSensors(AsyncWebServerRequest *request);
        void handleGetConfig(AsyncWebServerRequest *request);
        void handleRestart(AsyncWebServerRequest *request);
        void handleWiFiScan(AsyncWebServerRequest *request);
        void handleRG15Test(AsyncWebServerRequest *request);
        void handleTSL2591DarkCalibration(AsyncWebServerRequest *request);
        void handleRG15ResetTotal(AsyncWebServerRequest *request);
        void handleRG15Reboot(AsyncWebServerRequest *request);
        void handleMQTTTest(AsyncWebServerRequest *request, JsonVariant &json);
        void pollWiFiConnect();
        // setupAPIRoutes(), by group (registration order matters: more
        // specific paths first).
        void setupReadingRoutes();
        void setupSettingsRoutes();
        void setupNetworkRoutes();
        static void handleSafetyHistory(AsyncWebServerRequest *request);
        void handleSettingsEffective(AsyncWebServerRequest *request);
        void handleGetSafety(AsyncWebServerRequest *request);
        void handleSetConfig(AsyncWebServerRequest *request, JsonVariant &json);
        // Saves settings and applies what takes effect at once (a settings save and a restore).
        bool saveAndApply(const Config &next);

        // Settings backup and restore (specs/033-config-backup, src/WebServerBackup.cpp).
        struct BackupJob;
        struct StagedRestore
        {
            explicit StagedRestore(const Config &current)
                : preview(current)
            {
            }
            std::string token;
            Backup::Preview preview; // preview.candidate is what apply saves
            uint32_t revision = 0;
            uint32_t stagedAtMs = 0;
        };
        static inline std::atomic<bool> backupJobRunning{false};
        std::unique_ptr<StagedRestore> stagedRestore; // the previewed restore, until applied
        std::mutex stagedRestoreLock;
        void setupBackupRoutes();
        void handleBackupStart(AsyncWebServerRequest *request, bool preview);
        void handleBackupApply(AsyncWebServerRequest *request);
        static void runBackupJob(void *arg);
        static std::string makeBackupFile(BackupJob &job, int &status);
        std::string previewRestore(BackupJob &job, int &status);
        static Backup::DeviceInfo backupDevice();
        void handleWiFiConnect(AsyncWebServerRequest *request, JsonVariant &json);

        // WebSocket handlers
        void prepareWebSocketClient(std::map<uint32_t, uint32_t> &clients, AsyncWebSocketClient *client);
        void capWebSocketClients(AsyncWebSocket &socket);
        void noteWebSocketClosed(std::map<uint32_t, uint32_t> &clients, AsyncWebSocketClient *client);
        void closeStalledClients(AsyncWebSocket &socket, std::map<uint32_t, uint32_t> &clients, uint32_t now);
        // /api/status gets connections.tcp and connections.stalls; the
        // /ws/status pushes (every 2 s, nothing reads them there) don't.
        enum class StatusScope
        {
            Api,
            Live,
        };
        void appendConnections(JsonDocument &doc, StatusScope scope) const;
        void appendWebHealth(JsonObject connections) const;
        void restoreAlpacaConnections();
        void rememberAlpacaConnections();
        void onSensorWebSocketEvent(AsyncWebSocketClient *client, AwsEventType type);
        void onStatusWebSocketEvent(AsyncWebSocketClient *client, AwsEventType type);

        // The OLED (src/WebServerDisplay.cpp).
        OledDisplay *display = nullptr;
        void setupDisplayRoutes();
        void handleDisplayRequest(AsyncWebServerRequest *request, bool wake);
        void appendDisplayStatus(JsonDocument &doc) const;

        // Helper functions
        bool requireAuth(AsyncWebServerRequest *request) const;
        SensorSnapshot getSensorSnapshot() const;
        std::string createSensorDataJson() const;
        void appendSafetyStatus(JsonObject target) const;
        std::string createStatusJson(StatusScope scope) const;
        // createStatusJson() sections, in document order.
        void appendFirmware(JsonDocument &doc) const;
        void appendRuntime(JsonDocument &doc) const;
        void appendTime(JsonDocument &doc) const;
        void appendWifi(JsonDocument &doc) const;
        void appendMqttStatus(JsonDocument &doc) const;
        static std::string createErrorJson(const char *error);
        static uint32_t ageMs(uint32_t now, uint32_t timestamp);

        // Alpaca helpers
        Alpaca::SafetyInputs buildAlpacaSafetyInputs() const;
        static Alpaca::SafetyThresholds buildAlpacaSafetyThresholds(const Config &cfg);
        Alpaca::ObservingConditionsSnapshot buildAlpacaObservingConditionsSnapshot() const;
    };

} // namespace SQM
