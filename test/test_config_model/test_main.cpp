#include <unity.h>

#include <ArduinoJson.h>

#include <cstring>

#include "Config.h"

using namespace SQM;

namespace
{
    std::string rejectReason(const std::string &json)
    {
        const Config base = Config::createDefault();
        std::string error;
        const auto cfg = Config::fromJson(json, &base, &error);
        return cfg ? std::string() : error;
    }
} // namespace

void setUp() {}
void tearDown() {}

void test_defaults_are_valid_and_round_trip()
{
    const Config defaults = Config::createDefault();
    std::string error;
    TEST_ASSERT_TRUE_MESSAGE(defaults.validate(&error), error.c_str());
    TEST_ASSERT_EQUAL_STRING("sqmeter", defaults.wifi.hostname.c_str());
    TEST_ASSERT_TRUE(defaults.wifi.mdns);
    TEST_ASSERT_TRUE(defaults.wifi.ipv6);
    TEST_ASSERT_EQUAL_STRING("sqmeter", defaults.mqtt.topic.c_str());

    // Loading normalises (e.g. the backup time source when GPS is off);
    // after that, a save/load round trip changes nothing.
    const auto loaded = Config::fromJson(defaults.toJson());
    TEST_ASSERT_TRUE(loaded.has_value());
    const auto again = Config::fromJson(loaded->toJson());
    TEST_ASSERT_TRUE(again.has_value());
    TEST_ASSERT_EQUAL_STRING(loaded->toJson().c_str(), again->toJson().c_str());
}

void test_secrets_redacted_and_kept()
{
    Config cfg = Config::createDefault();
    cfg.wifi.ssid = "Home";
    cfg.wifi.password = "hunter22";
    const std::string redacted = cfg.toJson(true);
    TEST_ASSERT_TRUE(redacted.find("hunter22") == std::string::npos);
    TEST_ASSERT_TRUE(redacted.find("********") != std::string::npos);

    // Sending the mask back keeps the stored password.
    const auto updated = Config::fromJson(redacted, &cfg);
    TEST_ASSERT_TRUE(updated.has_value());
    TEST_ASSERT_EQUAL_STRING("hunter22", updated->wifi.password.c_str());
}

void test_partial_json_merges_onto_base()
{
    Config base = Config::createDefault();
    base.deviceName = "Observatory";
    const auto cfg = Config::fromJson("{\"gps\":{\"enabled\":true}}", &base);
    TEST_ASSERT_TRUE(cfg.has_value());
    TEST_ASSERT_TRUE(cfg->gps.enabled);
    TEST_ASSERT_EQUAL_STRING("Observatory", cfg->deviceName.c_str());
}

void test_rejections_say_why()
{
    TEST_ASSERT_EQUAL_STRING("Device name is required", rejectReason("{\"deviceName\":\"\"}").c_str());
    TEST_ASSERT_TRUE(rejectReason("{\"wifi\":{\"hostname\":\"-bad\"}}").find("Hostname") == 0);
    TEST_ASSERT_TRUE(rejectReason("{\"mqtt\":{\"enabled\":true,\"broker\":\"b\",\"topic\":\"a/#\"}}").find("MQTT topic") == 0);
    TEST_ASSERT_TRUE(rejectReason("{\"sensor\":{\"readIntervalMs\":50}}").size() > 0);
    TEST_ASSERT_TRUE(rejectReason("{not json").find("couldn't be read") != std::string::npos);
    TEST_ASSERT_EQUAL_STRING("", rejectReason("{\"sensor\":{\"readIntervalMs\":100}}").c_str());
}

// Constraints (specs/020-settings-dependencies): combinations that can never
// work stay rejected with the device's message - D-27 time sources, D-33
// MQTT broker and topic, D-34 HTTP auth password. The web UI shows the same
// messages before saving (web/src/__tests__/configSchema.test.ts).
void test_constraints_rejected_with_messages()
{
    struct
    {
        const char *json;
        const char *message;
    } cases[] = {
        {R"({"ntp":{"enabled":false},"gps":{"enabled":false}})", "At least one time source must be enabled"},                      // D-27
        {R"({"mqtt":{"enabled":true,"broker":"","topic":"sqmeter"}})", "MQTT broker and topic are required when MQTT is enabled"}, // D-33
        {R"({"auth":{"enabled":true,"username":"admin","password":""}})", "HTTP auth password is required when auth is enabled"},  // D-34
    };
    for (const auto &c : cases)
    {
        std::string error;
        TEST_ASSERT_FALSE_MESSAGE(Config::fromJson(c.json, nullptr, &error).has_value(), c.json);
        TEST_ASSERT_EQUAL_STRING_MESSAGE(c.message, error.c_str(), c.json);
    }
}

// D-32 is a dependency, not a constraint: command-line uploads without a
// password are kept (devices in the field store this) and reported inactive.
void test_ota_without_password_is_kept()
{
    auto cfg = Config::fromJson(R"({"ota":{"enabled":true,"password":""}})");
    TEST_ASSERT_TRUE(cfg.has_value());
    TEST_ASSERT_TRUE(cfg->ota.enabled);
}

void test_read_interval_boundaries()
{
    TEST_ASSERT_EQUAL_STRING("", rejectReason("{\"sensor\":{\"readIntervalMs\":3600000}}").c_str());
    TEST_ASSERT_TRUE(rejectReason("{\"sensor\":{\"readIntervalMs\":99}}").size() > 0);
    TEST_ASSERT_TRUE(rejectReason("{\"sensor\":{\"readIntervalMs\":3600001}}").size() > 0);
}

void test_mqtt_interval_and_hostname_boundaries()
{
    TEST_ASSERT_EQUAL_STRING("", rejectReason("{\"mqtt\":{\"publishIntervalMs\":86400000}}").c_str());
    TEST_ASSERT_TRUE(rejectReason("{\"mqtt\":{\"publishIntervalMs\":86400001}}").size() > 0);
    TEST_ASSERT_EQUAL_STRING("", rejectReason("{\"wifi\":{\"hostname\":\"a-32-character-hostname-ok-12345\"}}").c_str());
    TEST_ASSERT_TRUE(rejectReason("{\"wifi\":{\"hostname\":\"a-33-character-hostname-ok-123456\"}}").size() > 0);
}

// --- When to send and the imaging-app events (specs/021) ---

void test_alert_schedule_defaults()
{
    const Config cfg = Config::createDefault();
    TEST_ASSERT_TRUE(cfg.alerts.sendMode == AlertsConfig::SendMode::Any);
    TEST_ASSERT_EQUAL_UINT32(120, cfg.alerts.clientSilentSafetySeconds);
    TEST_ASSERT_EQUAL_UINT32(600, cfg.alerts.clientSilentWeatherSeconds);
    TEST_ASSERT_EQUAL_UINT8(3, cfg.alerts.clientLost.level);
    TEST_ASSERT_EQUAL_UINT8(1, cfg.alerts.clientBack.level);
    TEST_ASSERT_EQUAL_UINT8(0, cfg.alerts.clientDisconnected.level);
    DynamicJsonDocument doc(16384);
    deserializeJson(doc, cfg.toJson());
    TEST_ASSERT_EQUAL_STRING("any", doc["alerts"]["sendMode"]);
    TEST_ASSERT_FALSE(doc["alerts"]["armWithAlpaca"].as<bool>());
    TEST_ASSERT_EQUAL(3, doc["alerts"]["events"]["client_lost"]["level"].as<int>());
}

void test_arm_with_alpaca_migrates_and_is_still_written()
{
    const Config base = Config::createDefault();
    auto cfg = Config::fromJson("{\"alerts\":{\"armWithAlpaca\":true}}", &base);
    TEST_ASSERT_TRUE(cfg.has_value());
    TEST_ASSERT_TRUE(cfg->alerts.sendMode == AlertsConfig::SendMode::WhileConnected);
    TEST_ASSERT_TRUE(cfg->alerts.armWithAlpaca);
    cfg = Config::fromJson("{\"alerts\":{\"armWithAlpaca\":false}}", &*cfg);
    TEST_ASSERT_TRUE(cfg->alerts.sendMode == AlertsConfig::SendMode::Any);

    // sendMode wins over a stale armWithAlpaca (the new UI sends both).
    cfg = Config::fromJson("{\"alerts\":{\"sendMode\":\"whileConnected\",\"armWithAlpaca\":false}}", &base);
    TEST_ASSERT_TRUE(cfg->alerts.sendMode == AlertsConfig::SendMode::WhileConnected);
    // Older firmware reads armWithAlpaca from the main stored part.
    DynamicJsonDocument main(8192);
    deserializeJson(main, cfg->alertsToJson(false, Config::AlertsPart::Main));
    TEST_ASSERT_TRUE(main["armWithAlpaca"].as<bool>());
    TEST_ASSERT_TRUE(main["sendMode"].isNull());
    TEST_ASSERT_TRUE(main["events"]["client_lost"].isNull());

    TEST_ASSERT_EQUAL_STRING(
        "Alerts: when to send must be any or whileConnected", rejectReason("{\"alerts\":{\"sendMode\":\"sometimes\"}}").c_str());
}

void test_client_silence_boundaries()
{
    TEST_ASSERT_EQUAL_STRING(
        "", rejectReason("{\"alerts\":{\"clientSilentSafetySeconds\":30,\"clientSilentWeatherSeconds\":3600}}").c_str());
    TEST_ASSERT_EQUAL_STRING(
        "Alerts: silence times must be between 30 and 3600 seconds",
        rejectReason("{\"alerts\":{\"clientSilentSafetySeconds\":29}}").c_str());
    TEST_ASSERT_TRUE(rejectReason("{\"alerts\":{\"clientSilentWeatherSeconds\":3601}}").size() > 0);
}

void test_sensor_fault_delay_bounds_and_stored_part()
{
    TEST_ASSERT_EQUAL_UINT32(120, Config::createDefault().alerts.sensorFaultDelaySeconds);
    TEST_ASSERT_EQUAL_STRING("", rejectReason("{\"alerts\":{\"sensorFaultDelaySeconds\":0}}").c_str());
    TEST_ASSERT_EQUAL_STRING("", rejectReason("{\"alerts\":{\"sensorFaultDelaySeconds\":600}}").c_str());
    TEST_ASSERT_EQUAL_STRING(
        "Alerts: sensor fault delay must be between 0 and 600 seconds",
        rejectReason("{\"alerts\":{\"sensorFaultDelaySeconds\":601}}").c_str());
    // Kept in the main stored part (NVS), which every firmware reads.
    Config cfg = Config::createDefault();
    cfg.alerts.sensorFaultDelaySeconds = 45;
    const auto loaded = Config::fromJson(std::string("{\"alerts\":") + cfg.alertsToJson(false, Config::AlertsPart::Main) + "}");
    TEST_ASSERT_TRUE(loaded.has_value());
    TEST_ASSERT_EQUAL_UINT32(45, loaded->alerts.sensorFaultDelaySeconds);
}

void test_stored_parts_round_trip()
{
    Config cfg = Config::createDefault();
    cfg.alerts.sendMode = AlertsConfig::SendMode::WhileConnected;
    cfg.alerts.clientSilentSafetySeconds = 90;
    cfg.alerts.clientLost = {4, "siren", "Lost {device}", "Gone for {silent_for}"};
    // As ConfigStore loads them: the main document with both parts spliced in.
    const std::string stored = std::string("{\"alerts\":") + cfg.alertsToJson(false, Config::AlertsPart::Main) +
                               ",\"alertsClient\":" + cfg.alertsToJson(false, Config::AlertsPart::Client) + "}";
    const auto loaded = Config::fromJson(stored);
    TEST_ASSERT_TRUE(loaded.has_value());
    TEST_ASSERT_TRUE(loaded->alerts.sendMode == AlertsConfig::SendMode::WhileConnected);
    TEST_ASSERT_EQUAL_UINT32(90, loaded->alerts.clientSilentSafetySeconds);
    TEST_ASSERT_EQUAL_UINT8(4, loaded->alerts.clientLost.level);
    TEST_ASSERT_EQUAL_STRING("Gone for {silent_for}", loaded->alerts.clientLost.message.c_str());
    // First boot after the update: no client part yet - armWithAlpaca decides.
    const auto upgraded = Config::fromJson(std::string("{\"alerts\":") + cfg.alertsToJson(false, Config::AlertsPart::Main) + "}");
    TEST_ASSERT_TRUE(upgraded->alerts.sendMode == AlertsConfig::SendMode::WhileConnected);
    TEST_ASSERT_EQUAL_UINT32(120, upgraded->alerts.clientSilentSafetySeconds);
}

void test_full_client_templates_fit_and_add_nothing_to_main()
{
    Config cfg = Config::createDefault();
    const std::string mainBefore = cfg.alertsToJson(false, Config::AlertsPart::Main);
    const std::string title(AlertsConfig::MAX_TEMPLATE_TITLE, 'T');
    const std::string message(AlertsConfig::MAX_TEMPLATE_MESSAGE, 'M');
    for (AlertsConfig::EventSetting *event : {&cfg.alerts.clientLost, &cfg.alerts.clientBack, &cfg.alerts.clientDisconnected})
        *event = {4, "persistent", title, message};
    cfg.alerts.sendMode = AlertsConfig::SendMode::WhileConnected;
    std::string error;
    TEST_ASSERT_TRUE_MESSAGE(cfg.validate(&error), error.c_str());
    TEST_ASSERT_TRUE(cfg.alertsToJson(false, Config::AlertsPart::Client).size() <= Config::MAX_ALERTS_JSON_BYTES);
    // The main part (what was stored before this feature) only changes by
    // the armWithAlpaca value it already had.
    std::string mainAfter = cfg.alertsToJson(false, Config::AlertsPart::Main);
    const size_t at = mainAfter.find("\"armWithAlpaca\":true");
    TEST_ASSERT_TRUE(at != std::string::npos);
    mainAfter.replace(at, std::strlen("\"armWithAlpaca\":true"), "\"armWithAlpaca\":false");
    TEST_ASSERT_EQUAL_STRING(mainBefore.c_str(), mainAfter.c_str());
}

// The limits count characters, like the web UI: 80 Japanese characters are
// 240 bytes but still fit; 81 don't.
void test_alert_wording_limits_count_characters_not_bytes()
{
    const char *rain = "\xE9\x9B\xA8"; // 雨, 3 bytes in UTF-8
    const char *meem = "\xD9\x85";     // م, 2 bytes in UTF-8
    std::string title;
    for (size_t i = 0; i < AlertsConfig::MAX_TEMPLATE_TITLE; ++i)
        title += rain;
    Config cfg = Config::createDefault();
    cfg.alerts.rainStarted.title = title;
    std::string error;
    TEST_ASSERT_TRUE_MESSAGE(cfg.validate(&error), error.c_str());
    TEST_ASSERT_TRUE(AlertsConfig::templateFits(title, ""));
    cfg.alerts.rainStarted.title += rain;
    TEST_ASSERT_FALSE(cfg.validate(&error));
    TEST_ASSERT_FALSE(AlertsConfig::templateFits(cfg.alerts.rainStarted.title, ""));
    std::string message;
    for (size_t i = 0; i < AlertsConfig::MAX_TEMPLATE_MESSAGE; ++i)
        message += meem;
    cfg.alerts.rainStarted.title = "x";
    cfg.alerts.rainStarted.message = message;
    TEST_ASSERT_TRUE_MESSAGE(cfg.validate(&error), error.c_str());
}

void test_ipv6_setting_defaults_on_and_round_trips()
{
    const Config base = Config::createDefault();
    // Older saved config has no "ipv6": on.
    const auto old = Config::fromJson(R"({"wifi":{"ssid":"Home","mdns":true}})");
    TEST_ASSERT_TRUE(old.has_value());
    TEST_ASSERT_TRUE(old->wifi.ipv6);
    const auto off = Config::fromJson(R"({"wifi":{"ipv6":false}})", &base);
    TEST_ASSERT_TRUE(off.has_value());
    TEST_ASSERT_FALSE(off->wifi.ipv6);
    const auto again = Config::fromJson(off->toJson());
    TEST_ASSERT_FALSE(again->wifi.ipv6);
}

void test_ipv6_broker_and_webhook_forms()
{
    // Accepted: bare and bracketed IPv6, bracketed with a port, http with a bracketed IPv6.
    TEST_ASSERT_EQUAL_STRING("", rejectReason(R"({"mqtt":{"enabled":true,"broker":"fd00::10","topic":"sqm"}})").c_str());
    TEST_ASSERT_EQUAL_STRING("", rejectReason(R"({"mqtt":{"enabled":true,"broker":"[fd00::10]:1883","topic":"sqm"}})").c_str());
    TEST_ASSERT_EQUAL_STRING("", rejectReason(R"({"alerts":{"webhook":{"enabled":true,"url":"http://[fd00::10]:8080/hook"}}})").c_str());

    TEST_ASSERT_EQUAL_STRING(
        "MQTT broker: Put the port in the Port field",
        rejectReason(R"({"mqtt":{"enabled":true,"broker":"broker.local:1883","topic":"sqm"}})").c_str());
    TEST_ASSERT_EQUAL_STRING(
        "MQTT broker: Not a valid IPv6 address", rejectReason(R"({"mqtt":{"enabled":true,"broker":"fd00::zz","topic":"sqm"}})").c_str());
    TEST_ASSERT_EQUAL_STRING(
        "Alerts: webhook URL: https to an IPv6 address isn't supported yet - use a host name, or http",
        rejectReason(R"({"alerts":{"webhook":{"enabled":true,"url":"https://[fd00::10]/hook"}}})").c_str());

    TEST_ASSERT_EQUAL_STRING(
        "Alerts: ntfy server: https to an IPv6 address isn't supported yet - use a host name, or http",
        rejectReason(R"({"alerts":{"ntfy":{"enabled":true,"server":"https://[fd00::10]","topic":"t"}}})").c_str());
    TEST_ASSERT_EQUAL_STRING(
        "", rejectReason(R"({"alerts":{"ntfy":{"enabled":true,"server":"http://[fd00::10]:8080","topic":"t"}}})").c_str());
    TEST_ASSERT_EQUAL_STRING(
        "NTP server: NTP over IPv6 isn't supported yet - use a host name or an IPv4 address",
        rejectReason(R"({"ntp":{"server2":"2001:db8::123"}})").c_str());

    // Saved config isn't held to the new forms, so it always loads.
    const auto stored = Config::fromJson(R"({"mqtt":{"enabled":true,"broker":"broker.local:1883","topic":"sqm"}})");
    TEST_ASSERT_TRUE(stored.has_value());
}

// A settings save never takes the device off its network (spec 011 FR-009):
// an empty WiFi network is refused while one is set; WiFi setup changes it.
void test_masked_mqtt_password_round_trips_through_a_save()
{
    // Settings out masks the password; saving the form back unchanged must keep it.
    Config base = Config::createDefault();
    base.mqtt.broker = "broker.local";
    base.mqtt.username = "sqm";
    base.mqtt.password = "real-secret";
    const std::string shown = base.toJson(true);
    TEST_ASSERT_TRUE(shown.find("real-secret") == std::string::npos);
    std::string error;
    const auto saved = Config::fromJson(shown, &base, &error);
    TEST_ASSERT_TRUE_MESSAGE(saved.has_value(), error.c_str());
    TEST_ASSERT_EQUAL_STRING("real-secret", saved->mqtt.password.c_str());
    const auto again = Config::fromJson(saved->toJson(true), &*saved, &error);
    TEST_ASSERT_TRUE_MESSAGE(again.has_value(), error.c_str());
    TEST_ASSERT_EQUAL_STRING("real-secret", again->mqtt.password.c_str());
}

void test_mqtt_test_uses_the_saved_password_only_for_the_saved_broker()
{
    MQTTConfig saved = Config::createDefault().mqtt;
    saved.broker = "broker.local";
    saved.port = 1883;
    saved.username = "sqm";
    saved.password = "real-secret";
    const auto tryWith = [&](const char *broker, uint16_t port, const char *user, const char *password)
    { return Config::mqttTestPassword(saved, {broker, port, user, password}); };

    // The mask (or a blank field) for the saved broker tests with the saved password.
    TEST_ASSERT_EQUAL_STRING("real-secret", tryWith("broker.local", 1883, "sqm", "********").value().c_str());
    TEST_ASSERT_EQUAL_STRING("real-secret", tryWith("broker.local", 1883, "sqm", "").value().c_str());

    // A typed password is always used as typed.
    TEST_ASSERT_EQUAL_STRING("typed", tryWith("other.host", 1883, "sqm", "typed").value().c_str());

    // The mask for another broker, port or user never sends the saved password.
    TEST_ASSERT_FALSE(tryWith("evil.host", 1883, "sqm", "********").has_value());
    TEST_ASSERT_FALSE(tryWith("broker.local", 8883, "sqm", "********").has_value());
    TEST_ASSERT_FALSE(tryWith("broker.local", 1883, "admin", "********").has_value());

    // A blank password for another broker is a test without a password, not a refusal.
    TEST_ASSERT_EQUAL_STRING("", tryWith("other.host", 1883, "", "").value().c_str());

    // Nothing saved: what was sent is what's tried.
    saved.password.clear();
    TEST_ASSERT_EQUAL_STRING("********", tryWith("evil.host", 1883, "sqm", "********").value().c_str());
}

void test_settings_save_cannot_blank_the_wifi_network()
{
    Config base = Config::createDefault();
    base.wifi.ssid = "HomeNet";
    base.wifi.password = "secret-wifi";
    std::string error;
    TEST_ASSERT_FALSE(Config::fromJson("{\"wifi\":{\"ssid\":\"\"}}", &base, &error).has_value());
    TEST_ASSERT_EQUAL_STRING("WiFi network can't be blank; use WiFi setup to change networks", error.c_str());
    TEST_ASSERT_FALSE(Config::fromJson("{\"wifi\":{\"ssid\":\"  \"}}", &base, &error).has_value());

    // A missing ssid keeps the network; another network is still allowed.
    const auto kept = Config::fromJson("{\"wifi\":{\"hostname\":\"garden\"}}", &base, &error);
    TEST_ASSERT_TRUE_MESSAGE(kept.has_value(), error.c_str());
    TEST_ASSERT_EQUAL_STRING("HomeNet", kept->wifi.ssid.c_str());
    TEST_ASSERT_EQUAL_STRING("secret-wifi", kept->wifi.password.c_str());
    const auto moved = Config::fromJson("{\"wifi\":{\"ssid\":\"Observatory\"}}", &base, &error);
    TEST_ASSERT_TRUE_MESSAGE(moved.has_value(), error.c_str());
    TEST_ASSERT_EQUAL_STRING("Observatory", moved->wifi.ssid.c_str());

    // With no network yet (setup hotspot) other settings still save.
    const Config fresh = Config::createDefault();
    TEST_ASSERT_TRUE(Config::fromJson("{\"wifi\":{\"ssid\":\"\"},\"deviceName\":\"Roof\"}", &fresh).has_value());
}

// A wrong-typed value is refused, naming the field, never swapped for a
// default (the old `value | fallback` turned a null ssid into "").
void test_wrong_types_are_rejected_not_defaulted()
{
    Config base = Config::createDefault();
    base.wifi.ssid = "HomeNet";
    base.deviceName = "Observatory";
    std::string error;
    auto reason = [&](const char *json)
    {
        error.clear();
        return Config::fromJson(json, &base, &error).has_value() ? std::string("accepted") : error;
    };
    TEST_ASSERT_EQUAL_STRING("Settings: wifi.ssid must be a string", reason("{\"wifi\":{\"ssid\":null}}").c_str());
    TEST_ASSERT_EQUAL_STRING("Settings: wifi.ssid must be a string", reason("{\"wifi\":{\"ssid\":42}}").c_str());
    TEST_ASSERT_EQUAL_STRING("Settings: deviceName must be a string", reason("{\"deviceName\":7}").c_str());
    TEST_ASSERT_EQUAL_STRING("Settings: deviceName must be a string", reason("{\"deviceName\":null}").c_str());
    TEST_ASSERT_EQUAL_STRING("Settings: wifi.mdns must be true or false", reason("{\"wifi\":{\"mdns\":\"yes\"}}").c_str());
    TEST_ASSERT_EQUAL_STRING("Settings: gps.rxPin must be a whole number in range", reason("{\"gps\":{\"rxPin\":300}}").c_str());
    TEST_ASSERT_EQUAL_STRING("Settings: location.latitude must be a number", reason("{\"location\":{\"latitude\":\"51\"}}").c_str());
    TEST_ASSERT_EQUAL_STRING("Settings: mqtt.publish.sky must be true or false", reason("{\"mqtt\":{\"publish\":{\"sky\":1}}}").c_str());
    TEST_ASSERT_EQUAL_STRING(
        "Settings: alerts.events.unsafe.level must be a whole number in range",
        reason("{\"alerts\":{\"events\":{\"unsafe\":{\"level\":\"4\"}}}}").c_str());
    TEST_ASSERT_EQUAL_STRING("Settings: mqtt.password must be a string", reason("{\"mqtt\":{\"password\":123}}").c_str());
    TEST_ASSERT_EQUAL_STRING(
        "Settings: primaryTimeSource must be a whole number in range", reason("{\"primaryTimeSource\":\"gps\"}").c_str());
    TEST_ASSERT_EQUAL_STRING("Settings: wifi must be an object", reason("{\"wifi\":\"HomeNet\"}").c_str());
    TEST_ASSERT_EQUAL_STRING("Settings: wifi must be an object", reason("{\"wifi\":null}").c_str());
    TEST_ASSERT_EQUAL_STRING("Settings must be a JSON object", reason("[]").c_str());

    // Null still clears a secret, as documented.
    base.mqtt.password = "broker-secret";
    const auto cleared = Config::fromJson("{\"mqtt\":{\"password\":null}}", &base, &error);
    TEST_ASSERT_TRUE_MESSAGE(cleared.has_value(), error.c_str());
    TEST_ASSERT_EQUAL_STRING("", cleared->mqtt.password.c_str());
}

// Stored settings keep loading: a wrong-typed stored value keeps the current
// value rather than failing the whole load (which would drop the device into
// its setup hotspot) or turning into a hard-coded default.
void test_stored_wrong_type_keeps_current_value()
{
    Config cfg = Config::createDefault();
    std::string error;
    TEST_ASSERT_TRUE_MESSAGE(
        Config::applyJson("{\"deviceName\":5,\"wifi\":{\"ssid\":\"HomeNet\",\"hostname\":null}}", cfg, false, &error), error.c_str());
    TEST_ASSERT_EQUAL_STRING("HomeNet", cfg.wifi.ssid.c_str());
    TEST_ASSERT_EQUAL_STRING(Config::createDefault().deviceName.c_str(), cfg.deviceName.c_str());
    TEST_ASSERT_EQUAL_STRING("sqmeter", cfg.wifi.hostname.c_str());
}

void test_sky_defaults();
void test_sky_json_round_trip();
void test_sky_validation_messages();
void test_sky_worst_case_config_fits();
void test_display_defaults();
void test_display_brightness_percent_and_legacy_names();
void test_display_json_round_trip();
void test_display_partial_update_keeps_other_keys();
void test_display_page_validation();
void test_display_range_validation();
void test_display_button_pin_validation();
void test_display_worst_case_config_fits();
void test_battery_defaults();
void test_battery_json_round_trip();
void test_battery_level_validation();
void test_battery_pin_validation();
void test_battery_alerts_part();
void test_status_led_defaults_auto_twelve_percent();
void test_status_led_round_trips();
void test_status_led_missing_from_older_config_keeps_defaults();
void test_status_led_bad_mode_rejected();
void test_status_led_brightness_range();
void test_battery_worst_cases_fit();
void test_battery_rule_limit_follows_critical();
void test_rain_needs_cloud_defaults_off_at_ten_percent();
void test_rain_needs_cloud_round_trips();
void test_rain_needs_cloud_missing_from_older_config_loads_off();
void test_rain_needs_cloud_level_range();
void test_sharing_secrets_defaults_off();
void test_sharing_secrets_round_trips_unmasked();
void test_sharing_secrets_missing_from_older_config_loads_off();
void test_sharing_secrets_saves_without_a_device_password();
void test_sharing_secrets_must_be_a_switch();

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_defaults_are_valid_and_round_trip);
    RUN_TEST(test_secrets_redacted_and_kept);
    RUN_TEST(test_partial_json_merges_onto_base);
    RUN_TEST(test_rejections_say_why);
    RUN_TEST(test_read_interval_boundaries);
    RUN_TEST(test_constraints_rejected_with_messages);
    RUN_TEST(test_ota_without_password_is_kept);
    RUN_TEST(test_mqtt_interval_and_hostname_boundaries);
    RUN_TEST(test_alert_schedule_defaults);
    RUN_TEST(test_arm_with_alpaca_migrates_and_is_still_written);
    RUN_TEST(test_client_silence_boundaries);
    RUN_TEST(test_sensor_fault_delay_bounds_and_stored_part);
    RUN_TEST(test_stored_parts_round_trip);
    RUN_TEST(test_full_client_templates_fit_and_add_nothing_to_main);
    RUN_TEST(test_alert_wording_limits_count_characters_not_bytes);
    RUN_TEST(test_ipv6_setting_defaults_on_and_round_trips);
    RUN_TEST(test_ipv6_broker_and_webhook_forms);
    RUN_TEST(test_settings_save_cannot_blank_the_wifi_network);
    RUN_TEST(test_masked_mqtt_password_round_trips_through_a_save);
    RUN_TEST(test_mqtt_test_uses_the_saved_password_only_for_the_saved_broker);
    RUN_TEST(test_wrong_types_are_rejected_not_defaulted);
    RUN_TEST(test_stored_wrong_type_keeps_current_value);
    RUN_TEST(test_sky_defaults);
    RUN_TEST(test_sky_json_round_trip);
    RUN_TEST(test_sky_validation_messages);
    RUN_TEST(test_sky_worst_case_config_fits);
    RUN_TEST(test_display_defaults);
    RUN_TEST(test_display_brightness_percent_and_legacy_names);
    RUN_TEST(test_display_json_round_trip);
    RUN_TEST(test_display_partial_update_keeps_other_keys);
    RUN_TEST(test_display_page_validation);
    RUN_TEST(test_display_range_validation);
    RUN_TEST(test_display_button_pin_validation);
    RUN_TEST(test_display_worst_case_config_fits);
    RUN_TEST(test_battery_defaults);
    RUN_TEST(test_battery_json_round_trip);
    RUN_TEST(test_battery_level_validation);
    RUN_TEST(test_battery_pin_validation);
    RUN_TEST(test_status_led_defaults_auto_twelve_percent);
    RUN_TEST(test_status_led_round_trips);
    RUN_TEST(test_status_led_missing_from_older_config_keeps_defaults);
    RUN_TEST(test_status_led_bad_mode_rejected);
    RUN_TEST(test_status_led_brightness_range);
    RUN_TEST(test_battery_alerts_part);
    RUN_TEST(test_battery_worst_cases_fit);
    RUN_TEST(test_battery_rule_limit_follows_critical);
    RUN_TEST(test_rain_needs_cloud_defaults_off_at_ten_percent);
    RUN_TEST(test_rain_needs_cloud_round_trips);
    RUN_TEST(test_rain_needs_cloud_missing_from_older_config_loads_off);
    RUN_TEST(test_rain_needs_cloud_level_range);
    RUN_TEST(test_sharing_secrets_defaults_off);
    RUN_TEST(test_sharing_secrets_round_trips_unmasked);
    RUN_TEST(test_sharing_secrets_missing_from_older_config_loads_off);
    RUN_TEST(test_sharing_secrets_saves_without_a_device_password);
    RUN_TEST(test_sharing_secrets_must_be_a_switch);
    return UNITY_END();
}
