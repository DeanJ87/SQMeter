#include <unity.h>

#include <string>

#include "Config.h"

// The status LED's settings (specs/040); D-54 (mode and brightness ranges).

using namespace SQM;

void test_status_led_defaults_auto_twelve_percent()
{
    const Config c = Config::createDefault();
    TEST_ASSERT_TRUE(c.statusLed.mode == StatusLed::Mode::Auto);
    TEST_ASSERT_EQUAL_UINT8(12, c.statusLed.brightness);
    TEST_ASSERT_TRUE(c.toJson(false).find("\"statusLed\":{\"mode\":\"auto\",\"brightness\":12}") != std::string::npos);
}

void test_status_led_round_trips()
{
    Config c = Config::createDefault();
    std::string error;
    TEST_ASSERT_TRUE_MESSAGE(Config::applyJson("{\"statusLed\":{\"mode\":\"off\",\"brightness\":55}}", c, false, &error), error.c_str());
    const auto loaded = Config::fromJson(c.toJson(false), nullptr, &error);
    TEST_ASSERT_TRUE_MESSAGE(loaded.has_value(), error.c_str());
    TEST_ASSERT_TRUE(loaded->statusLed.mode == StatusLed::Mode::Off);
    TEST_ASSERT_EQUAL_UINT8(55, loaded->statusLed.brightness);
}

void test_status_led_missing_from_older_config_keeps_defaults()
{
    Config c = Config::createDefault();
    std::string error;
    TEST_ASSERT_TRUE(Config::applyJson("{\"deviceName\":\"old\"}", c, false, &error));
    TEST_ASSERT_TRUE(c.statusLed.mode == StatusLed::Mode::Auto);
    TEST_ASSERT_EQUAL_UINT8(12, c.statusLed.brightness);
}

void test_status_led_bad_mode_rejected()
{
    Config c = Config::createDefault();
    std::string error;
    TEST_ASSERT_FALSE(Config::applyJson("{\"statusLed\":{\"mode\":\"bright\"}}", c, false, &error));
    TEST_ASSERT_EQUAL_STRING("Status LED: mode must be auto, on or off", error.c_str());
}

void test_status_led_brightness_range()
{
    Config c = Config::createDefault();
    std::string error;
    for (uint8_t ok : {1, 100})
    {
        c.statusLed.brightness = ok;
        TEST_ASSERT_TRUE_MESSAGE(c.validate(&error), error.c_str());
    }
    for (uint8_t bad : {0, 101})
    {
        c.statusLed.brightness = bad;
        TEST_ASSERT_FALSE(c.validate(&error));
        TEST_ASSERT_EQUAL_STRING("Status LED: brightness must be 1 to 100%", error.c_str());
    }
}
