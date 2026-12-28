#include <initializer_list>

#include <unity.h>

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
        in.networkUp = true;
        in.ready = true;
        return in;
    }

    uint32_t onFrames(Code c, uint8_t blinks, uint32_t fromMs, uint32_t toMs)
    {
        uint32_t lit = 0;
        bool wasOn = false;
        for (uint32_t t = fromMs; t < toMs; t += 10)
        {
            const Rgb rgb = colour(c, t, 100, blinks);
            const bool on = rgb.r + rgb.g + rgb.b > 0;
            if (on && !wasOn)
                lit++;
            wasOn = on;
        }
        return lit;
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

// Power loss, then unsafe weather, then no network, then a sensor offline.
void test_led_codes_by_priority(void)
{
    Inputs in = healthyDay();
    TEST_ASSERT_TRUE(code(in) == Code::Healthy);
    in.offline = Sensor::Cloud;
    TEST_ASSERT_TRUE(code(in) == Code::SensorOffline);
    in.networkUp = false;
    TEST_ASSERT_TRUE(code(in) == Code::NoNetwork);
    in.unsafeWeather = true;
    TEST_ASSERT_TRUE(code(in) == Code::Unsafe);
    in.powerLossBoot = true;
    TEST_ASSERT_TRUE(code(in) == Code::Unsafe); // power loss only shows after boot
    in.uptimeMs = 2000;
    TEST_ASSERT_TRUE(code(in) == Code::PowerLoss);
}

void test_led_starting_until_first_check(void)
{
    Inputs in = healthyDay();
    in.uptimeMs = 500;
    in.ready = false;
    in.offline = Sensor::Sky;
    TEST_ASSERT_TRUE(code(in) == Code::Starting); // never a false amber
    in.settings.mode = Mode::Off;
    TEST_ASSERT_TRUE(code(in) == Code::Off);
}

void test_led_brightness_levels(void)
{
    TEST_ASSERT_EQUAL_UINT8(3, level(1)); // rounded; never 0
    TEST_ASSERT_EQUAL_UINT8(31, level(12));
    TEST_ASSERT_EQUAL_UINT8(255, level(100));
    TEST_ASSERT_EQUAL_UINT8(255, level(200));
    TEST_ASSERT_EQUAL_UINT8(0, level(0));
}

void test_led_pulses(void)
{
    const uint8_t top = level(12);
    for (uint32_t t = 0; t < PULSE_PERIOD_MS; t += 50)
    {
        const Rgb g = colour(Code::Healthy, t, 12);
        TEST_ASSERT_TRUE(g.r == 0 && g.b == 0 && g.g >= 1 && g.g <= top);
        const Rgb b = colour(Code::Starting, t, 12);
        TEST_ASSERT_TRUE(b.r == 0 && b.g == 0 && b.b >= 1 && b.b <= top);
    }
    TEST_ASSERT_EQUAL_UINT8(top, colour(Code::Healthy, PULSE_PERIOD_MS / 2, 12).g);
    TEST_ASSERT_EQUAL_UINT8(top, colour(Code::Starting, STARTING_PERIOD_MS / 2, 12).b);
}

void test_led_amber_blink_count_names_the_sensor(void)
{
    for (uint8_t n = 1; n <= 5; ++n)
    {
        const uint32_t cycle = n * 2 * BLINK_MS + BLINK_PAUSE_MS;
        TEST_ASSERT_EQUAL_UINT32(n, onFrames(Code::SensorOffline, n, 0, cycle));
        const Rgb amber = colour(Code::SensorOffline, 0, 100, n);
        TEST_ASSERT_TRUE(amber.r == 255 && amber.g > 0 && amber.g < amber.r && amber.b == 0);
        TEST_ASSERT_EQUAL_UINT8(0, colour(Code::SensorOffline, cycle - 1, 100, n).r); // the pause
    }
}

void test_led_blinks(void)
{
    const Rgb purple = colour(Code::NoNetwork, 0, 100);
    TEST_ASSERT_TRUE(purple.r == 255 && purple.g == 0 && purple.b == 255);
    TEST_ASSERT_EQUAL_UINT8(0, colour(Code::NoNetwork, SLOW_BLINK_MS, 100).b);
    TEST_ASSERT_EQUAL_UINT32(2, onFrames(Code::PowerLoss, 1, 0, FAST_BLINK_MS * 4));
    TEST_ASSERT_EQUAL_UINT32(1, onFrames(Code::Unsafe, 1, 0, 3000)); // steady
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

void test_led_code_names(void)
{
    TEST_ASSERT_EQUAL_STRING("off", codeName(Code::Off));
    TEST_ASSERT_EQUAL_STRING("starting", codeName(Code::Starting));
    TEST_ASSERT_EQUAL_STRING("healthy", codeName(Code::Healthy));
    TEST_ASSERT_EQUAL_STRING("sensorOffline", codeName(Code::SensorOffline));
    TEST_ASSERT_EQUAL_STRING("noNetwork", codeName(Code::NoNetwork));
    TEST_ASSERT_EQUAL_STRING("unsafe", codeName(Code::Unsafe));
    TEST_ASSERT_EQUAL_STRING("powerLoss", codeName(Code::PowerLoss));
}

void run_status_led_tests(void)
{
    RUN_TEST(test_led_code_names);
    RUN_TEST(test_led_lit_after_boot_even_at_night);
    RUN_TEST(test_led_off_when_night_unknown);
    RUN_TEST(test_led_modes);
    RUN_TEST(test_led_mode_names_round_trip);
    RUN_TEST(test_led_codes_by_priority);
    RUN_TEST(test_led_starting_until_first_check);
    RUN_TEST(test_led_brightness_levels);
    RUN_TEST(test_led_pulses);
    RUN_TEST(test_led_amber_blink_count_names_the_sensor);
    RUN_TEST(test_led_blinks);
    RUN_TEST(test_led_test_sequence);
}
