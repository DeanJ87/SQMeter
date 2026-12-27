#include <Arduino.h>
#include <Wire.h>
#include <esp_task_wdt.h>
#include <LittleFS.h>
#include <ArduinoOTA.h>
#include <esp_ota_ops.h>
#include <ESPmDNS.h>
#include <Update.h>
#include "Logger.h"
#include "SafetyHistory.h"
#include "HeapTrace.h"
#include "Config.h"
#include "WiFiManager.h"
#include "WebServer.h"
#include "MQTTClient.h"
#include "TimeManager.h"
#include "sensors/TSL2591Sensor.h"
#include "sensors/BME280Sensor.h"
#include "sensors/MLX90614Sensor.h"
#include "sensors/GPSSensor.h"
#include "sensors/RG15Sensor.h"
#include "sensors/WindSensor.h"
#include "sensors/MAX17048Sensor.h"
#include "FirmwareMarker.h"
#include "OledDisplay.h"
#include "PowerManager.h"
#include "EthernetLink.h"
#include "StatusLedDriver.h"
#include "I2cScan.h"

using namespace SQM;

// Global objects
static Config config;
static std::unique_ptr<WiFiManager> wifiManager;
static std::unique_ptr<TSL2591Sensor> tslSensor;  // SQM, I2C-1 (Wire)
static std::unique_ptr<TSL2591Sensor> tslSensorL; // SQM-L, I2C-2 (Wire1), spec 030
static bool i2c2Started = false;
static std::unique_ptr<BME280Sensor> bmeSensor;
static std::unique_ptr<MLX90614Sensor> mlxSensor;
static std::unique_ptr<GPSSensor> gpsSensor;
static std::unique_ptr<RG15Sensor> rg15Sensor;
static std::unique_ptr<WindSensor> windSensor;
static std::unique_ptr<MAX17048Sensor> batteryGauge; // spec 032; probed once, read only with monitoring on
static std::unique_ptr<PowerManager> powerManager;   // spec 032: power saving and the battery sleep
static std::unique_ptr<TimeManager> timeManager;
static std::unique_ptr<WebServer> webServer;
static std::unique_ptr<MQTTClient> mqttClient;
static std::unique_ptr<OledDisplay> oled;      // spec 031; framebuffer and bus traffic only while enabled
static SQM::StatusLedDriver statusLed;         // the ETH-THT carrier's WS2812 (spare pins only)
static SQM::StatusLed::Inputs statusLedHealth; // refreshed with the sensor snapshot
static bool arduinoOTAEnabled = false;
RTC_DATA_ATTR uint32_t bootCount = 0;

// Default is 8 KB, which left only ~1.5 KB spare at peak (alert processing,
// config saves). 4 KB more heap is cheap insurance against a stack-overflow reboot.
SET_LOOP_TASK_STACK_SIZE(12 * 1024);

// Timing
static uint32_t lastSensorUpdate = 0;

static WindSensorSettings toWindSettings(const WindConfig &wind)
{
    WindSensorSettings settings;
    settings.enabled = wind.enabled;
    settings.speedPin = wind.speedPin;
    settings.directionEnabled = wind.directionEnabled;
    settings.kmhPerHz = wind.kmhPerHz;
    settings.directionOffsetDeg = wind.directionOffsetDeg;
    return settings;
}

// Callbacks for WebServer
const Config &getConfigCallback()
{
    return config;
}

bool saveConfigCallback(const Config &newConfig)
{
    config = newConfig;
    bool saved = config.save();

    if (saved)
    {
        // Update MQTT config if changed
        if (mqttClient)
        {
            mqttClient->updateConfig(config.mqtt);
        }

        // Update time manager config if changed
        if (timeManager)
        {
            timeManager->updateConfig(config.ntp, config.gps, config.primaryTimeSource, config.secondaryTimeSource);
        }

        if (!config.ota.enabled || config.ota.password.empty())
        {
            arduinoOTAEnabled = false;
        }
        else if (!arduinoOTAEnabled)
        {
            Logger::warn("Main", "ArduinoOTA config saved; restart required to start command-line OTA");
        }

        // Reconfigure RG-15 in-place so WebServer's reference stays valid
        if (rg15Sensor)
        {
            if (config.rain.enabled)
            {
                rg15Sensor->reconfigure(config.rain);
            }
            else
            {
                rg15Sensor->stop();
            }
        }

        if (windSensor)
        {
            windSensor->configure(toWindSettings(config.wind));
        }

        if (oled)
            oled->requestReconfigure(); // applied by the loop task, no restart
        if (batteryGauge)
            batteryGauge->requestReconfigure();
    }

    return saved;
}

// Spec 027 FR-021: tell the Arduino core not to mark a new firmware valid at
// start-up; setup() does it once the device is up (see the end of setup()).
extern "C" bool verifyRollbackLater()
{
    return true;
}

void setupWatchdog()
{
    Logger::info("Main", "Configuring watchdog timer (30s)");
    // IDF 5: the task watchdog is already initialised by the core; reconfigure it.
    const esp_task_wdt_config_t wdtConfig = {.timeout_ms = 30000, .idle_core_mask = 0, .trigger_panic = true};
    esp_task_wdt_reconfigure(&wdtConfig);
    esp_task_wdt_add(NULL);
}

static String i2cFound;
static String i2c2Found;

void setupI2C()
{
    Logger::info("Main", "Initializing I2C (SDA:%d, SCL:%d, %dHz)", config.sensor.i2cSDA, config.sensor.i2cSCL, config.sensor.i2cFrequency);

    Wire.begin(config.sensor.i2cSDA, config.sensor.i2cSCL);
    Wire.setClock(config.sensor.i2cFrequency);
    i2cFound = SQM::scanI2c(Wire, "I2C");

    // The second bus only carries the SQM-L: started when it is on and wired.
    if (config.sky.sqmlEnabled && config.sensor.i2c2Configured())
    {
        Logger::info("Main", "Initializing I2C-2 (SDA:%d, SCL:%d)", config.sensor.i2c2SDA, config.sensor.i2c2SCL);
        i2c2Started = Wire1.begin(config.sensor.i2c2SDA, config.sensor.i2c2SCL);
        if (i2c2Started)
        {
            Wire1.setClock(config.sensor.i2cFrequency);
            i2c2Found = SQM::scanI2c(Wire1, "I2C-2");
        }
        else
            Logger::error("Main", "I2C-2 failed to start");
    }
}

// Whether a sky sensor is read: on in the settings and its bus running.
static bool skySensorActive(SkyRole role)
{
    return config.skyEnabled(role) && (role == SkyRole::Sqm || i2c2Started);
}

// GPS and the RG-15 (UART, not I2C): created switched off when disabled,
// so the web server always has an object to report on.
void setupSerialSensors()
{
    if (config.gps.enabled)
    {
        gpsSensor = std::make_unique<GPSSensor>(config.gps.rxPin, config.gps.txPin, config.gps.baudRate);
        if (!gpsSensor->begin())
            Logger::warn("Main", "GPS initialization failed");
    }
    else
    {
        gpsSensor = std::make_unique<GPSSensor>();
        Logger::info("Main", "GPS disabled in configuration");
    }

    if (config.rain.enabled)
    {
        rg15Sensor = std::make_unique<RG15Sensor>(config.rain);
        if (!rg15Sensor->begin())
            Logger::warn("Main", "RG-15 initialization failed");
    }
    else
    {
        rg15Sensor = std::make_unique<RG15Sensor>();
        Logger::info("Main", "RG-15 rain sensor disabled in configuration");
    }
}

void setupSensors()
{
    Logger::info("Main", "Initializing sensors");

    // Both sky sensors always exist (the web server reports on both); one
    // that is off is never begun or read.
    tslSensor = std::make_unique<TSL2591Sensor>(Wire, SkyRole::Sqm);
    tslSensorL = std::make_unique<TSL2591Sensor>(Wire1, SkyRole::Sqml);
    bmeSensor = std::make_unique<BME280Sensor>();
    mlxSensor = std::make_unique<MLX90614Sensor>();

    for (TSL2591Sensor *sky : {tslSensor.get(), tslSensorL.get()})
    {
        sky->configureSkyMeasurement(config.averaging(sky->role()), config.calibration(sky->role()));
        if (skySensorActive(sky->role()) && !sky->begin())
            Logger::error("Main", "Failed to initialize %s", skyRoleLabel(sky->role()));
    }
    if (!bmeSensor->begin())
        Logger::warn("Main", "BME280 not detected (optional sensor)");
    if (!mlxSensor->begin())
        Logger::warn("Main", "MLX90614 not detected (optional sensor)");

    setupSerialSensors();

    windSensor = std::make_unique<WindSensor>(Wire);
    windSensor->configure(toWindSettings(config.wind));
    windSensor->begin();
}

void loadConfig()
{
    if (Config::load(config))
    {
        Logger::info("Main", "Configuration loaded");
    }
    else
    {
        config = Config::createDefault();
        Logger::warn("Main", "Using default configuration");
    }
    HeapTrace::mark("config loaded");
}

void mountFilesystem()
{
    if (!LittleFS.begin(false))
        Logger::error("Main", "Failed to mount LittleFS; filesystem not formatted automatically");
    else
        Logger::info("Main", "LittleFS mounted successfully");
}

// Join the saved network, or open the setup hotspot (captive portal).
void startWifi()
{
    wifiManager = std::make_unique<WiFiManager>(config.wifi);
    wifiManager->begin();

    // Give the saved network a moment so most boots start fully connected. If
    // it isn't joined yet, start anyway: WiFiManager keeps trying, and opens
    // the setup hotspot only if it still hasn't joined after
    // CaptivePortal::FALLBACK_AFTER_MS (spec 014). A saved network that
    // isn't in range (the scan didn't find it) ends the wait at once, so the
    // display shows the sky within seconds in the field (spec 031 SC-001).
    int attempts = 0;
    while (!wifiManager->isConnected() && !wifiManager->isInAPMode() && attempts < 20)
    {
        if (WiFi.status() == WL_NO_SSID_AVAIL)
        {
            Logger::warn("Main", "Saved network not in range");
            break;
        }
        delay(500);
        attempts++;
    }
    // A cable that has a link gets a few seconds for its DHCP address, so
    // time, OTA and mDNS start on it at boot.
    for (int wait = 0; wait < 20 && EthernetLink::linkUp() && !EthernetLink::online(); ++wait)
        delay(250);
    if (!wifiManager->isConnected() && !wifiManager->isInAPMode())
        Logger::warn("Main", "WiFi not joined yet; still trying");
    wifiManager->startMdns();
    HeapTrace::mark("wifi");
}

void onArduinoOtaStart()
{
    String type;
    if (ArduinoOTA.getCommand() == U_FLASH)
    {
        type = "firmware";
    }
    else
    { // U_SPIFFS
        type = "filesystem";
        LittleFS.end(); // Unmount filesystem
    }
    Logger::info("OTA", "Start updating %s", type.c_str());
}

void onArduinoOtaProgress(unsigned int progress, unsigned int total)
{
    static int lastPercent = -1;
    int percent = (progress / (total / 100));
    if (percent != lastPercent && percent % 10 == 0)
    {
        Logger::info("OTA", "Progress: %u%%", percent);
        lastPercent = percent;
    }
}

void onArduinoOtaError(ota_error_t error)
{
    Logger::error("OTA", "Error[%u]: ", error);
    if (error == OTA_AUTH_ERROR)
        Logger::error("OTA", "Auth Failed");
    else if (error == OTA_BEGIN_ERROR)
        Logger::error("OTA", "Begin Failed");
    else if (error == OTA_CONNECT_ERROR)
        Logger::error("OTA", "Connect Failed");
    else if (error == OTA_RECEIVE_ERROR)
        Logger::error("OTA", "Receive Failed");
    else if (error == OTA_END_ERROR)
        Logger::error("OTA", "End Failed");
}

// ArduinoOTA for command-line firmware uploads, only when configured securely.
void startArduinoOta()
{
    if (!wifiManager->isConnected())
        return;
    if (!config.ota.enabled || config.ota.password.empty())
    {
        Logger::warn("Main", "ArduinoOTA disabled; configure ota.enabled and ota.password to enable command-line OTA");
        return;
    }
    ArduinoOTA.setHostname(config.wifi.hostname.c_str());
    ArduinoOTA.setPassword(config.ota.password.c_str());
    ArduinoOTA.setMdnsEnabled(false); // WiFiManager owns mDNS (and it can be off)
    ArduinoOTA.onStart(onArduinoOtaStart);
    ArduinoOTA.onEnd([]() { Logger::info("OTA", "Update complete"); });
    ArduinoOTA.onProgress(onArduinoOtaProgress);
    ArduinoOTA.onError(onArduinoOtaError);
    ArduinoOTA.begin();
    if (wifiManager->isMdnsRunning())
        MDNS.enableArduino(3232, true);
    arduinoOTAEnabled = true;
    Logger::info("Main", "ArduinoOTA enabled with password authentication");
}

// The OLED on the main I2C bus (spec 031). Always created (it's small), but
// it only allocates its framebuffer and touches the bus while enabled.
// The fuel gauge on the main I2C bus (spec 032): one probe at boot, so
// Settings can say whether one is fitted, then reads only with monitoring on.
void setupBattery()
{
    batteryGauge = std::make_unique<MAX17048Sensor>(Wire);
    batteryGauge->begin(config.battery);
    powerManager = std::make_unique<PowerManager>(*batteryGauge);
}

void setupDisplay()
{
    oled = std::make_unique<OledDisplay>(Wire);
    oled->configure(config.display);
}

// The display's view: the readings, the verdict and the network, after each refresh.
static void feedDisplay()
{
    Core::DisplayNetwork network;
    network.connected = wifiManager->isConnected();
    network.apMode = wifiManager->isInAPMode();
    network.ip = wifiManager->getIPAddress();
    network.apName = WiFiManager::apName();
    webServer->feedDisplay(network);
}

// Time (GPS/NTP priority), MQTT, then the web server, which needs them all.
// NTP needs its servers set once a network is up. At boot that's usually
// done here; a network that comes up later (a cable's DHCP lease, WiFi
// joining late) starts it from the loop instead.
static bool timeStarted = false;
void startTimeOnceOnline()
{
    if (timeStarted || !timeManager || !wifiManager->isConnected())
        return;
    timeManager->begin();
    timeStarted = true;
}

void startServices()
{
    timeManager =
        std::make_unique<TimeManager>(config.ntp, config.gps, config.primaryTimeSource, config.secondaryTimeSource, gpsSensor.get());
    startTimeOnceOnline();
    HeapTrace::mark("ota + time");

    mqttClient = std::make_unique<MQTTClient>(config.mqtt);
    mqttClient->begin();
    HeapTrace::mark("mqtt");

    const WebServer::Sensors sensors{*tslSensor, *tslSensorL, *bmeSensor, *mlxSensor, *gpsSensor, *rg15Sensor, *windSensor, *batteryGauge};
    webServer = std::make_unique<WebServer>(sensors, timeManager.get(), mqttClient.get(), getConfigCallback, saveConfigCallback);
    webServer->setDisplay(oled.get());
    webServer->setPowerManager(powerManager.get());
    webServer->setI2cDevices(i2cFound, i2c2Found);
    // The manual safety hold set or cleared over the API (spec 035): just the
    // setting, saved without re-applying the rest.
    webServer->setManualOverrideCallback(
        [](bool forceUnsafe)
        {
            config.alpaca.manualOverrideUnsafe = forceUnsafe;
            return config.save();
        });
    webServer->begin();
    webServer->refreshSensorSnapshot(lastSensorUpdate);
    feedDisplay();
    HeapTrace::mark("setup complete");
}

void setup()
{
    Serial.begin(115200);
    delay(100);
    bootCount++;
    SQM::SafetyHistory::begin(static_cast<uint8_t>(esp_reset_reason()));

    Logger::init();
    Logger::info("Main", "=== SQMeter Starting ===");
    Logger::info("Main", "ESP32 Chip: %s Rev %d", ESP.getChipModel(), ESP.getChipRevision());
    Logger::info("Main", "Flash: %d bytes", ESP.getFlashChipSize());
    // Spec 027: the image's own marker and the partition layout it runs on.
    Logger::info("Main", "Firmware %s partitions %s", SQM::FirmwareMarker::fields(), SQM::FirmwareMarker::layout().c_str());
    if (SQM::FirmwareMarker::layout() == SQM::FirmwareImage::LEGACY_LAYOUT)
        Logger::warn("Main", "Old partition layout: this device needs the one-time USB flash (sqmeter.dev)");
    HeapTrace::mark("boot");

    setupWatchdog();
    loadConfig();
    statusLed.begin(SQM::StatusLedDriver::pinFor(config));
    statusLedHealth.powerLossBoot = esp_reset_reason() == ESP_RST_BROWNOUT;
    mountFilesystem();
    setupI2C();
    // After a battery sleep woken by the hourly timer: back to sleep if still empty (spec 032).
    PowerManager::bootCheck(Wire, config.battery);
    // Before the sensors, so the cable's link negotiates while they start.
    EthernetLink::begin(config.wifi.hostname);
    setupSensors();
    setupBattery();
    setupDisplay();
    HeapTrace::mark("sensors");
    startWifi();
    startArduinoOta();
    startServices();

#ifdef SQM_TEST_BOOT_CRASH
    // Rollback test build only (spec 027 device check): a firmware that dies
    // while starting must fall back to the previous one.
    abort();
#endif
    Logger::info("Main", "=== Setup complete ===");
    Logger::info("Main", "IP Address: %s", wifiManager->getIPAddress().c_str());
    Logger::info("Main", "MAC Address: %s", wifiManager->getMACAddress().c_str());
}

// WiFi upkeep (spec 014), and the restarts it asks for.
void handleWifi()
{
    wifiManager->setRetryPaused(webServer->isWifiConnectPending());
    wifiManager->setUpdateRunning(Update.isRunning());
    wifiManager->handle();

    // Off the saved network for 15 minutes despite retries and WiFi resets,
    // with nobody on the setup hotspot: a restart has always brought it back.
    static bool restartingForWifi = false;
    if (!restartingForWifi && wifiManager->recoveryRestartDue())
    {
        Logger::error("Main", "Restarting: the saved WiFi network could not be rejoined");
        restartingForWifi = WebServer::scheduleRestart(1000);
    }

    // Joined a network from the setup hotspot: restart so time, MQTT, Alpaca
    // discovery and OTA start normally. The delay lets the setup screen show
    // the new address first.
    static bool restartingFromHotspot = false;
    if (!restartingFromHotspot && wifiManager->connectedFromHotspotFor(15000))
    {
        Logger::info("Main", "Connected to WiFi from the setup hotspot; restarting");
        restartingFromHotspot = WebServer::scheduleRestart(1000);
    }
}

void loop()
{
    // Feed watchdog
    esp_task_wdt_reset();

    handleWifi();

    // Handle ArduinoOTA
    if (arduinoOTAEnabled)
    {
        ArduinoOTA.handle();
    }

    // Handle time manager
    if (timeManager)
    {
        startTimeOnceOnline();
        timeManager->handle();
    }

    // Handle web server
    webServer->handle();

    // Spec 027 FR-021: a new firmware is only kept once it has started
    // properly, Bluetooth included (it starts a few seconds after setup);
    // one that fails before this point rolls back on its next boot.
    static bool firmwareConfirmed = false;
    if (!firmwareConfirmed && !webServer->isBleStartPending())
    {
        esp_ota_mark_app_valid_cancel_rollback();
        firmwareConfirmed = true;
    }

    // Handle MQTT
    if (mqttClient)
    {
        mqttClient->handle();
    }

    // Anemometer samples itself once a second.
    windSensor->update();

    // Both sky sensors integrate side by side on their own ~650 ms cadence
    // (dark-sky rolling averages are based on 600 ms samples); tick() never
    // waits for an integration.
    const uint32_t now = millis();
    for (TSL2591Sensor *sky : {tslSensor.get(), tslSensorL.get()})
    {
        if (skySensorActive(sky->role()))
            sky->tick(now);
    }

    // The gauge every 5 s and the charger lines every 500 ms; the power
    // policy slows reads, turns the display off and sleeps when empty (spec 032).
    batteryGauge->tick(now, config.battery);
    const Battery::PowerState powerBefore = powerManager->state();
    powerManager->tick(now, config.battery, webServer->alertsIdle(), wifiManager->isConnected());
    oled->setForcedOff(powerManager->saving());
    // A change of power state reaches the verdict at once, not at the next (slow) read.
    const bool powerChanged = powerManager->state() != powerBefore;

    // NMEA arrives continuously; drain it every pass, not only at the sensor read.
    gpsSensor->poll();

    // Update slower sensors and publish periodically.
    if (powerChanged || now - lastSensorUpdate >= powerManager->sensorIntervalMs(config))
    {
        bmeSensor->update();
        mlxSensor->update();
        gpsSensor->update();
        rg15Sensor->update();
        lastSensorUpdate = now;
        webServer->refreshSensorSnapshot(lastSensorUpdate); // also feeds MQTT <base>/state
        feedDisplay();
        const bool powerLossBoot = statusLedHealth.powerLossBoot;
        statusLedHealth = webServer->statusLedInputs();
        statusLedHealth.powerLossBoot = powerLossBoot;
    }
    statusLedHealth.uptimeMs = now;
    statusLedHealth.settings = config.statusLed;
    if (webServer->takeLedTestRequest())
        statusLed.startTest(now);
    statusLed.tick(now, statusLedHealth);
    if (statusLed.active())
        webServer->setStatusLedState(SQM::StatusLed::codeName(statusLed.shownCode()));

    // At most one framebuffer page per pass (spec 031): the loop never waits on the display.
    oled->tick(now, config.display);

    // Small delay to prevent tight loop
    delay(10);
}
