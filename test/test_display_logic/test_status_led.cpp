#include <unity.h>

#include <initializer_list>

#include "StatusLed.h"

using namespace SQM::StatusLed;

namespace
{
    Inputs healthyDay()
    {
        Inputs in;
        in.uptimeMs = BOOT_SHOW_MS + 1;
        in.nightKnown = true;
        in.isNight = false;
        in.sensorsOk = true;
        in.ready = true;
        return in;
    }
} // namespace

void test_led_lit_after_boot_even_at_night(void)
{
    Inputs in = healthyDay();
    in.isNight = true;
    in.uptimeMs = 1000;
    TEST_ASSERT_TRUE(code(in) == Code::Healthy);
    in.uptimeMs = BOOT_SHOW_MS;
    TEST_ASSERT_TRUE(code(in) == Code::Off);
}

void test_led_off_when_night_unknown(void)
{
    Inputs in = healthyDay();
    in.nightKnown = false;
    TEST_ASSERT_TRUE(code(in) == Code::Off);
}

void test_led_modes(void)
{
    Inputs in = healthyDay();
    in.isNight = true;
    in.settings.mode = Mode::On;
    TEST_ASSERT_TRUE(code(in) == Code::Healthy);
    in.isNight = false;
    in.uptimeMs = 1000;
    in.settings.mode = Mode::Off;
    TEST_ASSERT_TRUE(code(in) == Code::Off);
}

void test_led_mode_names_round_trip(void)
{
    for (Mode m : {Mode::Auto, Mode::On, Mode::Off})
    {
        Mode parsed = Mode::Auto;
        TEST_ASSERT_TRUE(parseMode(modeName(m), parsed));
        TEST_ASSERT_TRUE(parsed == m);
    }
    Mode parsed = Mode::On;
    TEST_ASSERT_FALSE(parseMode("bright", parsed));
    TEST_ASSERT_FALSE(parseMode(nullptr, parsed));
    TEST_ASSERT_TRUE(parsed == Mode::On);
}

void test_led_codes_by_priority(void)
{
    Inputs in = healthyDay();
    TEST_ASSERT_TRUE(code(in) == Code::Healthy);
    in.sensorsOk = false;
    TEST_ASSERT_TRUE(code(in) == Code::SensorOffline);
    in.unsafeWeather = true;
    TEST_ASSERT_TRUE(code(in) == Code::Fault);
}

void test_led_power_loss_only_in_boot_window(void)
{
    Inputs in = healthyDay();
    in.powerLossBoot = true;
    TEST_ASSERT_TRUE(code(in) == Code::Healthy);
    in.uptimeMs = 2000;
    TEST_ASSERT_TRUE(code(in) == Code::Fault);
}

void test_led_brightness_levels(void)
{
    TEST_ASSERT_EQUAL_UINT8(3, level(1)); // rounded; never 0
    TEST_ASSERT_EQUAL_UINT8(31, level(12));
    TEST_ASSERT_EQUAL_UINT8(255, level(100));
    TEST_ASSERT_EQUAL_UINT8(255, level(200));
    TEST_ASSERT_EQUAL_UINT8(0, level(0));
}

void test_led_colours_follow_brightness(void)
{
    const uint8_t top = level(12);
    for (uint32_t t = 0; t < PULSE_PERIOD_MS; t += 50)
    {
        const Rgb c = colour(Code::Healthy, t, 12);
        TEST_ASSERT_EQUAL_UINT8(0, c.r);
        TEST_ASSERT_TRUE(c.g >= 1 && c.g <= top);
    }
    TEST_ASSERT_EQUAL_UINT8(top, colour(Code::Healthy, PULSE_PERIOD_MS / 2, 12).g);
    TEST_ASSERT_EQUAL_UINT8(255, colour(Code::Fault, 0, 100).r);
    TEST_ASSERT_TRUE(colour(Code::Healthy, 0, 1).g >= 1); // dimmest still lit
    const Rgb amber = colour(Code::SensorOffline, 0, 12);
    TEST_ASSERT_EQUAL_UINT8(top, amber.r);
    TEST_ASSERT_TRUE(amber.g > 0 && amber.g < amber.r);
    const Rgb off = colour(Code::Off, 0, 100);
    TEST_ASSERT_EQUAL_UINT8(0, off.r + off.g + off.b);
}

void test_led_test_sequence(void)
{
    Rgb c;
    TEST_ASSERT_TRUE(testColour(0, 100, c));
    TEST_ASSERT_TRUE(c.r == 0 && c.g == 255 && c.b == 0); // green
    TEST_ASSERT_TRUE(testColour(TEST_STEP_MS * 2, 100, c));
    TEST_ASSERT_TRUE(c.r == 255 && c.g == 0); // red
    TEST_ASSERT_TRUE(testColour(TEST_STEP_MS * 3, 100, c));
    TEST_ASSERT_TRUE(c.b == 255 && c.r == 0); // blue
    TEST_ASSERT_TRUE(testColour(TEST_STEP_MS * 5 - 1, 100, c));
    TEST_ASSERT_TRUE(c.r == 255 && c.g == 255 && c.b == 255); // white
    TEST_ASSERT_FALSE(testColour(TEST_STEP_MS * 5, 100, c));
}

void test_led_starting_until_first_check(void)
{
    Inputs in = healthyDay();
    in.uptimeMs = 500;
    in.ready = false;
    in.sensorsOk = false;
    TEST_ASSERT_TRUE(code(in) == Code::Starting); // blue, never a false amber
    const Rgb c = colour(Code::Starting, 0, 12);
    TEST_ASSERT_TRUE(c.r == 0 && c.g == 0 && c.b == level(12));
    in.settings.mode = Mode::Off;
    TEST_ASSERT_TRUE(code(in) == Code::Off);
}

void test_led_code_names(void)
{
    TEST_ASSERT_EQUAL_STRING("starting", codeName(Code::Starting));
    TEST_ASSERT_EQUAL_STRING("off", codeName(Code::Off));
    TEST_ASSERT_EQUAL_STRING("healthy", codeName(Code::Healthy));
    TEST_ASSERT_EQUAL_STRING("sensorOffline", codeName(Code::SensorOffline));
    TEST_ASSERT_EQUAL_STRING("fault", codeName(Code::Fault));
}

void run_status_led_tests(void)
{
    RUN_TEST(test_led_code_names);
    RUN_TEST(test_led_starting_until_first_check);
    RUN_TEST(test_led_lit_after_boot_even_at_night);
    RUN_TEST(test_led_off_when_night_unknown);
    RUN_TEST(test_led_modes);
    RUN_TEST(test_led_mode_names_round_trip);
    RUN_TEST(test_led_codes_by_priority);
    RUN_TEST(test_led_power_loss_only_in_boot_window);
    RUN_TEST(test_led_brightness_levels);
    RUN_TEST(test_led_colours_follow_brightness);
    RUN_TEST(test_led_test_sequence);
}
