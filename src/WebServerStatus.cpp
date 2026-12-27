#include "WebServer.h"
#include "OledDisplay.h"
#include "ConnectionBudget.h"
#include "WebHealthJson.h"
#include "WebServerShared.h"
#include "Logger.h"
#include "version.h"
#include <WiFi.h>
#include "EthernetLink.h"
#include "BoardProfile.h"
#include <Update.h>
#include <ArduinoJson.h>
#include <LittleFS.h>
#include <AsyncJson.h>
#include <PubSubClient.h>
#include <esp_partition.h>
#include <esp_ota_ops.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <cstring>
#include <nvs.h>
#include <nvs_flash.h>
#include <ctime>
#include "calculations/CloudDetection.h"
#include "sensors/RG15Sensor.h"
#include "AlpacaDiscovery.h"
#include "Ipv6Network.h"
#include "DualStackClient.h"
#include "NetAddress.h"
#include "WiFiManager.h"
#include "HeapTrace.h"
#include "SunPosition.h"
#include "SafetyHistory.h"
#include "FirmwareMarker.h"
#include <Preferences.h>

extern uint32_t bootCount;

// Documents the device publishes: readings, /api/status, MQTT readings and Home Assistant discovery.

namespace SQM
{
    using namespace WebShared;

    void WebServer::appendDiagnostics(JsonObject root, const SensorSnapshot &snapshot) const
    {
        Core::writeDiagnostics(root, snapshot, getConfigCallback(), millis());
    }

    // MQTT <base>/state (+ /diagnostics) every publish interval, and Home
    // Assistant discovery whenever the connection or the settings change.
    void WebServer::publishMqttReadings(uint32_t now)
    {
        if (mqttClient == nullptr || !mqttClient->isConnected())
            return;
        publishMqttDevice();
        const MQTTConfig &mqtt = getConfigCallback().mqtt;
        Readings::Groups groups;
        groups.sky = mqtt.publish.sky;
        groups.environment = mqtt.publish.environment;
        groups.clouds = mqtt.publish.clouds;
        groups.gps = mqtt.publish.gps;
        groups.rain = mqtt.publish.rain;
        groups.wind = mqtt.publish.wind;
        groups.battery = mqtt.publish.battery;
        const Config &cfg = getConfigCallback();
        const BleAlarmStatus alarm = ble.alarmStatus();
        groups.alertsSwitch = cfg.alerts.enabled || (cfg.ble.enabled && alarm.serviceActive && alarm.bondedPhones > 0); // dep: D-13
        // Home Assistant's per-sensor sky entities follow the sensors switched on (spec 030).
        groups.skySqm = cfg.sky.sqmEnabled;
        groups.skySqml = cfg.sky.sqmlEnabled;
        // The battery's entities while a gauge is present (spec 032); republished when that changes.
        groups.batteryEntities = getSensorSnapshot().battery.present; // dep: D-49

        publishDiscovery(mqtt, groups);

        const bool reconnected = mqttClient->connectionCount() != mqttStateConnection;
        if (!reconnected && mqttStatePublishedAt != 0 && now - mqttStatePublishedAt < mqtt.publishIntervalMs)
            return;
        DynamicJsonDocument doc(Readings::DOC_CAPACITY);
        Readings::write(doc.to<JsonObject>(), buildReadings(), groups);
        std::string payload;
        serializeJson(doc, payload);
        if (!mqttClient->publishSubtopic("state", payload, true))
        {
            Logger::warn(TAG, "MQTT state publish failed (%u bytes)", static_cast<unsigned>(payload.size()));
            return;
        }
        mqttStatePublishedAt = now == 0 ? 1 : now;
        mqttStateConnection = mqttClient->connectionCount();

        if (mqtt.publish.diagnostics)
        {
            DynamicJsonDocument diag(2048); // +512 for the battery (spec 032)
            appendDiagnostics(diag.to<JsonObject>(), getSensorSnapshot());
            std::string diagPayload;
            serializeJson(diag, diagPayload);
            mqttClient->publishSubtopic("diagnostics", diagPayload, false);
        }
    }

    // Spec 038: why and when the device started, retained on <base>/device after
    // each connection, and once more when the clock first gives the boot time.
    void WebServer::publishMqttDevice()
    {
        Readings::DeviceInfo info;
        info.resetReason = static_cast<int>(esp_reset_reason());
        info.bootCount = ::bootCount;
        info.bootEpoch = static_cast<int64_t>(time(nullptr)) - static_cast<int64_t>(millis() / 1000);
        const bool hasBootTime = Readings::bootTimeKnown(info.bootEpoch);
        const bool reconnected = mqttClient->connectionCount() != mqttDeviceConnection;
        if (!reconnected && (mqttDeviceHadBootTime || !hasBootTime))
            return;
        DynamicJsonDocument doc(256);
        Readings::writeDevice(doc.to<JsonObject>(), info);
        std::string payload;
        serializeJson(doc, payload);
        if (!mqttClient->publishSubtopic("device", payload, true))
            return; // retried on the next publish tick
        mqttDeviceConnection = mqttClient->connectionCount();
        mqttDeviceHadBootTime = hasBootTime;
    }

    void WebServer::publishDiscovery(const MQTTConfig &mqtt, const Readings::Groups &groups)
    {
        // Rebuilt from scratch when anything it depends on changes.
        char mac[13];
        snprintf(mac, sizeof(mac), "%012llx", static_cast<unsigned long long>(ESP.getEfuseMac()));
        Readings::DiscoveryDevice device{
            std::string("sqmeter_") + mac, getConfigCallback().deviceName, FIRMWARE_VERSION, mqtt.topic, mqtt.discoveryPrefix};
        std::string key = std::to_string(mqtt.homeAssistant) + device.name + device.baseTopic + device.prefix;
        for (bool on :
             {groups.sky,
              groups.skySqm,
              groups.skySqml,
              groups.environment,
              groups.clouds,
              groups.rain,
              groups.wind,
              groups.battery && groups.batteryEntities,
              mqtt.publish.safety,
              groups.alertsSwitch})
            key += on ? '1' : '0';
        if (key == discoveryKey && mqttClient->connectionCount() == discoveryConnection)
            return;

        auto publish = [this](const std::string &topic, const std::string &payload) { mqttClient->publishTopic(topic, payload, true); };
        if (!discoveryKey.empty() && discoveryWasOn &&
            (!mqtt.homeAssistant || discoveryDevice.prefix != device.prefix || discoveryDevice.baseTopic != device.baseTopic))
        {
            // Remove what was announced under the old settings.
            Readings::forEachDiscovery(
                discoveryDevice, groups, true, [&](const std::string &topic, const std::string &) { publish(topic, ""); });
        }
        if (mqtt.homeAssistant)
            Readings::forEachDiscovery(device, groups, mqtt.publish.safety, publish);

        discoveryKey = key;
        discoveryConnection = mqttClient->connectionCount();
        discoveryDevice = device;
        discoveryWasOn = mqtt.homeAssistant;
    }

    Deps::Facts WebServer::settingsFacts(const SensorSnapshot &snapshot) const
    {
        Deps::Facts facts;
        Core::sensorFacts(
            facts, snapshot, Core::buildReadings(snapshot, getConfigCallback(), millis(), static_cast<int64_t>(time(nullptr))));
        facts.wifiConnected = networkOnline(); // Wi-Fi or Ethernet
        facts.mqttConnected = mqttClient != nullptr && mqttClient->isConnected();
        facts.clockSet = static_cast<int64_t>(time(nullptr)) >= Core::CLOCK_VALID_EPOCH;
        facts.bluetoothBuild = BleService::available();
        facts.bluetoothRunning = ble.isActive();
        const uint32_t phones = ble.alarmStatus().bondedPhones;
        facts.pairedPhones = static_cast<uint8_t>(phones > 255 ? 255 : phones);
        facts.languageInstalled = languagePack != nullptr && languagePack->installed();
        Core::displayFacts(facts, getConfigCallback(), display != nullptr && display->detected());
        return facts;
    }

    ChannelBlocks WebServer::channelBlocks(const SensorSnapshot &snapshot) const
    {
        const std::vector<Deps::Entry> entries = Deps::evaluate(getConfigCallback(), settingsFacts(snapshot));
        auto blocked = [&entries](const char *setting) -> const char *
        {
            const Deps::Reason *reason = Deps::reasonFor(entries, setting);
            return reason != nullptr && std::strcmp(reason->code, "alerts-off") != 0 ? reason->text : nullptr;
        };
        ChannelBlocks blocks{};
        blocks[static_cast<size_t>(AlertChannel::Mqtt)] = blocked("alerts.mqtt.enabled");         // dep: D-01 D-02
        blocks[static_cast<size_t>(AlertChannel::Pushover)] = blocked("alerts.pushover.enabled"); // dep: D-03
        blocks[static_cast<size_t>(AlertChannel::Ntfy)] = blocked("alerts.ntfy.enabled");
        blocks[static_cast<size_t>(AlertChannel::Webhook)] = blocked("alerts.webhook.enabled");
        return blocks;
    }

    void WebServer::appendSafetyStatus(JsonObject target) const
    {
        const SafetyStatus status = getSafetyStatus();
        // The holds' lock after the verdict's, never inside it (lock order).
        xSemaphoreTake(holdsMutex, portMAX_DELAY);
        const Core::HeldBy heldBy{holds, static_cast<int64_t>(time(nullptr))};
        Core::writeSafety(target, status, getConfigCallback(), millis(), &heldBy);
        xSemaphoreGive(holdsMutex);
    }

    Readings::Snapshot WebServer::buildReadings() const
    {
        return Core::buildReadings(getSensorSnapshot(), getConfigCallback(), millis(), static_cast<int64_t>(time(nullptr)));
    }

    std::string WebServer::createSensorDataJson() const
    {
        DynamicJsonDocument doc(Readings::DOC_CAPACITY + Readings::SAFETY_CAPACITY);
        Readings::write(doc.to<JsonObject>(), buildReadings());
        appendSafetyStatus(doc.createNestedObject("safety"));
        std::string json;
        serializeJson(doc, json);
        return json;
    }

    namespace
    {
        void appendMemory(JsonDocument &doc)
        {
            JsonArray heapStages = doc.createNestedArray("heapStages");
            for (size_t i = 0; i < HeapTrace::count(); ++i)
            {
                const HeapTrace::Checkpoint &checkpoint = HeapTrace::at(i);
                JsonObject stage = heapStages.createNestedObject();
                stage["stage"] = checkpoint.stage;
                stage["free"] = checkpoint.freeBytes;
                stage["largest"] = checkpoint.largestBlock;
            }
            doc["minFreeHeap"] = ESP.getMinFreeHeap();
            doc["maxAllocHeap"] = ESP.getMaxAllocHeap();
            doc["heapSize"] = ESP.getHeapSize();
            doc["cpuFreqMHz"] = ESP.getCpuFreqMHz();
            doc["chipModel"] = ESP.getChipModel(); // a string literal: stored by reference
            doc["chipRevision"] = ESP.getChipRevision();
            // The settings page checks pins against this list, not a fixed
            // classic-ESP32 one, so an S3 board's defaults save.
            JsonObject board = doc.createNestedObject("board");
            board["id"] = boardId(BUILD_BOARD);
            board["gpios"] = pinRanges(boardProfile(BUILD_BOARD).validGpios);
            board["wakeGpios"] = pinRanges(boardProfile(BUILD_BOARD).rtcGpios);
            // 0 on boards without PSRAM; the UI shows the row only when there is some.
            doc["psramSize"] = ESP.getPsramSize();
            doc["freePsram"] = ESP.getFreePsram();
            doc["flashSize"] = ESP.getFlashChipSize();
            doc["sketchSize"] = ESP.getSketchSize();
            doc["freeSketchSpace"] = ESP.getFreeSketchSpace();
            doc["resetReason"] = static_cast<int>(esp_reset_reason());
            doc["bootCount"] = ::bootCount;

            // Filesystem stats
            doc["fsTotal"] = LittleFS.totalBytes();
            doc["fsUsed"] = LittleFS.usedBytes();
        }

        void appendPartitions(JsonDocument &doc)
        {
            // Partition information
            JsonObject partitions = doc.createNestedObject("partitions");

            // Get running OTA partition
            const esp_partition_t *running = esp_ota_get_running_partition();
            const esp_partition_t *boot = esp_ota_get_boot_partition();

            if (running)
            {
                partitions["runningSlot"] = running->label;
                partitions["runningAddress"] = running->address;
                partitions["runningSize"] = running->size;
            }

            if (boot)
            {
                partitions["bootSlot"] = boot->label;
            }

            // Get next OTA partition info
            const esp_partition_t *next = esp_ota_get_next_update_partition(NULL);
            if (next)
            {
                partitions["nextSlot"] = next->label;
                partitions["nextSize"] = next->size;
            }

            // Get NVS partition stats
            nvs_stats_t nvs_stats;
            if (nvs_get_stats(NULL, &nvs_stats) == ESP_OK)
            {
                JsonObject nvs = partitions.createNestedObject("nvs");
                nvs["usedEntries"] = nvs_stats.used_entries;
                nvs["freeEntries"] = nvs_stats.free_entries;
                nvs["totalEntries"] = nvs_stats.total_entries;
                nvs["namespaceCount"] = nvs_stats.namespace_count;
            }

            // Get LittleFS partition info
            const esp_partition_t *fs_partition =
                esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, NULL);
            if (fs_partition)
            {
                partitions["fsAddress"] = fs_partition->address;
                partitions["fsSize"] = fs_partition->size;
            }
        }
    } // namespace

    void WebServer::appendFirmware(JsonDocument &doc) const
    {
        // Firmware version
        JsonObject firmware = doc.createNestedObject("firmware");
        firmware["name"] = FIRMWARE_NAME;
        firmware["version"] = FIRMWARE_VERSION;
        firmware["buildDate"] = FIRMWARE_BUILD_DATE;
        firmware["buildTime"] = FIRMWARE_BUILD_TIME;
        firmware["variant"] = BleService::available() ? "ble" : "standard";
        // Spec 027: "l2" (the whole-chip layout), or "legacy" when the device
        // still needs the one-time USB flash.
        firmware["layout"] = FirmwareMarker::layout();

        JsonObject bleStatus = doc.createNestedObject("ble");
        bleStatus["available"] = BleService::available();
        bleStatus["active"] = ble.isActive();
        bleStatus["clients"] = ble.connectedClients();
        const BleAlarmStatus bleAlarm = ble.alarmStatus();
        JsonObject bleAlarmJson = bleStatus.createNestedObject("alarm");
        bleAlarmJson["serviceActive"] = bleAlarm.serviceActive;
        bleAlarmJson["active"] = bleAlarm.alarmActive;
        bleAlarmJson["sequence"] = bleAlarm.sequence;
        bleAlarmJson["acknowledgedSequence"] = bleAlarm.acknowledgedSequence;
        bleAlarmJson["bondedPhones"] = bleAlarm.bondedPhones;
    }

    void WebServer::appendRuntime(JsonDocument &doc) const
    {
        // System stats
        doc["uptime"] = millis() / 1000;
        doc["configRevision"] = configRevision.load();
        doc["freeHeap"] = ESP.getFreeHeap();
        // Stack headroom (bytes never used). This handler runs on the
        // AsyncTCP task, so "asyncTcp" is that task's own high-water mark.
        JsonObject stacks = doc.createNestedObject("stackFree");
        stacks["asyncTcp"] = uxTaskGetStackHighWaterMark(nullptr);
        stacks["loop"] = loopTaskHandle != nullptr ? uxTaskGetStackHighWaterMark(loopTaskHandle) : 0;
        doc["sensorSnapshotBytes"] = sizeof(SensorSnapshot);
    }

    void WebServer::appendTime(JsonDocument &doc) const
    {
        // Current time: `epoch` in Unix seconds like every other timestamp
        // (0 until the clock is set, spec 013 FR-003); `iso` is the local time
        // with its offset, for display.
        JsonObject timeObj = doc.createNestedObject("time");
        const time_t epochNow = time(nullptr);
        timeObj["epoch"] = epochNow >= Core::CLOCK_VALID_EPOCH ? static_cast<uint32_t>(epochNow) : 0U;
        if (timeManager)
        {
            timeObj["iso"] = timeManager->getCurrentTimeISO();
            timeObj["timezone"] = getConfigCallback().ntp.timezone;
        }
        else
        {
            time_t now;
            time(&now);
            struct tm timeinfo;
            localtime_r(&now, &timeinfo);

            char buffer[32];
            strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%S%z", &timeinfo);
            timeObj["iso"] = buffer;
            timeObj["timezone"] = getConfigCallback().ntp.timezone;
        }

        // NTP/GPS Time status
        if (timeManager)
        {
            TimeStatus timeStatus = timeManager->getStatus();
            JsonObject ntp = doc.createNestedObject("ntp");
            ntp["enabled"] = timeStatus.ntpEnabled;
            ntp["synced"] = (timeStatus.syncStatus == NTPSyncStatus::SYNCED);
            ntp["status"] = static_cast<int>(timeStatus.syncStatus);
            ntp["lastSync"] = timeStatus.lastSyncMs;
            ntp["nextSync"] = timeStatus.nextSyncMs;
            ntp["drift"] = timeStatus.driftSeconds;
            ntp["server"] = timeStatus.server;
            ntp["activeSource"] = static_cast<int>(timeStatus.activeSource); // 0=None, 1=NTP, 2=GPS
            ntp["gpsEnabled"] = timeStatus.gpsEnabled;
            ntp["gpsHasFix"] = timeStatus.gpsHasFix;
            ntp["gpsTimeUTC"] = timeStatus.gpsTimeUTC;
            ntp["gpsSatellites"] = timeStatus.gpsSatellites;
        }
    }

    void WebServer::appendWifi(JsonDocument &doc) const
    {
        // WiFi status
        JsonObject wifi = doc.createNestedObject("wifi");
        wifi["connected"] = WiFi.isConnected();
        wifi["ssid"] = WiFi.SSID();
        wifi["ip"] = WiFi.localIP().toString();
        wifi["rssi"] = WiFi.RSSI();
        wifi["mac"] = WiFi.macAddress();
        wifi["connectPending"] = wifiConnectActive;
        wifi["apMode"] = (WiFi.getMode() & WIFI_AP) != 0;
        {
            const Config &cfg = getConfigCallback();
            wifi["hostname"] = cfg.wifi.hostname;
            wifi["mdns"] = cfg.wifi.mdns;
        }
        Ipv6Network::appendStatus(wifi);

        JsonObject ethernet = doc.createNestedObject("ethernet");
        ethernet["present"] = EthernetLink::present();
        ethernet["link"] = EthernetLink::linkUp();
        ethernet["connected"] = EthernetLink::online();
        ethernet["ip"] = EthernetLink::ip();
        ethernet["mac"] = EthernetLink::mac();
        ethernet["speedMbps"] = EthernetLink::speedMbps();
        ethernet["fullDuplex"] = EthernetLink::fullDuplex();
    }

    void WebServer::appendMqttStatus(JsonDocument &doc) const
    {
        if (!mqttClient)
            return;
        MQTTStatus mqttStatus = mqttClient->getStatus();
        JsonObject mqtt = doc.createNestedObject("mqtt");
        mqtt["enabled"] = mqttStatus.enabled;
        mqtt["connected"] = mqttStatus.connected;
        mqtt["state"] = mqttStatus.state;
        mqtt["lastPublish"] = mqttStatus.lastPublishMs;
        mqtt["lastReconnectAttempt"] = mqttStatus.lastReconnectAttemptMs;
        mqtt["broker"] = mqttStatus.broker; // std::string: copied into the doc (mqttStatus dies before serializing)
        mqtt["port"] = mqttStatus.port;
        mqtt["topic"] = mqttStatus.topic;
        mqtt["availabilityTopic"] = mqttStatus.availabilityTopic;
        mqtt["clientId"] = mqttStatus.clientId;
    }

    void WebServer::appendConnections(JsonDocument &doc, StatusScope scope) const
    {
        // Who holds the device's connections (spec 011 FR-008, 013 FR-012).
        JsonObject connections = doc.createNestedObject("connections");
        connections["tcpLimit"] = ConnectionBudget::TCP_CONNECTIONS;
        JsonObject live = connections.createNestedObject("liveUpdates");
        live["sensors"] = wsSensors.count();
        live["status"] = wsStatus.count();
        live["limitPerEndpoint"] = ConnectionBudget::WEBSOCKETS_PER_ENDPOINT;
        live["replaced"] = wsReplaced;
        live["stalledClosed"] = wsStalled;
        connections["alpacaRestoredAfterRestart"] = alpacaConnectionsRestored;
        if (scope == StatusScope::Api)
            appendWebHealth(connections);
    }

    std::string WebServer::createStatusJson(StatusScope scope) const
    {
        // Includes MQTT, partition, boot, sensor (both sky sensors), BLE and
        // alert-schedule diagnostics; sized by test_status_document_fits and
        // (the web-stall sections) test_web_health.
        DynamicJsonDocument doc(Core::STATUS_DOC_CAPACITY + (scope == StatusScope::Api ? WebHealth::DOC_CAPACITY : 0));
        const SensorSnapshot snapshot = getSensorSnapshot();
        appendFirmware(doc);
        appendRuntime(doc);
        Core::writeSky(doc.createNestedObject("sky"), computeNight(snapshot, getConfigCallback()));
        JsonObject alerts = doc.createNestedObject("alerts");
        Core::writeAlertSchedule(alerts, sharedSchedule(), getConfigCallback(), millis());
        alerts["recentRevision"] = alertDispatcher ? alertDispatcher->recentRevision() : 0;
        Core::writeClientWatch(doc.createNestedObject("alpaca"), sharedClientWatch(), getConfigCallback(), millis());
        appendMemory(doc);
        JsonObject board = doc["board"];
        board["statusLed"] = statusLedState.load(); // a string literal: stored by reference
        board["i2c"] = i2cDevices;                  // addresses found at boot, e.g. "29,5a,76"
        board["i2c2"] = i2c2Devices;
        appendPartitions(doc);
        appendTime(doc);
        appendWifi(doc);

        // Per-sensor health for present hardware, and bring-up diagnostics.
        // Readings themselves are in /api/sensors.
        const Readings::Snapshot readings = buildReadings();
        Core::writeSensorHealth(doc.createNestedObject("sensors"), readings, getConfigCallback());
        Core::writeSkySensorStatus(doc.as<JsonObject>(), snapshot, readings);
        Core::writeBatteryStatus(doc.as<JsonObject>(), snapshot, readings);
        JsonObject diagnostics = doc.createNestedObject("diagnostics");
        appendDiagnostics(diagnostics, snapshot);
        appendMqttStatus(doc);
        appendConnections(doc, scope);
        appendDisplayStatus(doc);
        // A full pool drops the trailing sections silently: say so.
        if (doc.overflowed())
            Logger::warn(TAG, "/api/status document overflowed %u bytes", static_cast<unsigned>(doc.capacity()));

        std::string json;
        serializeJson(doc, json);
        return json;
    }

} // namespace SQM
