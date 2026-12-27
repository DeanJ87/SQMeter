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
        in.sensorsOk = true;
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

void test_led_colours_are_capped(void)
{
    for (uint32_t t = 0; t < PULSE_PERIOD_MS; t += 50)
    {
        const Rgb c = colour(Code::Healthy, t);
        TEST_ASSERT_EQUAL_UINT8(0, c.r);
        TEST_ASSERT_TRUE(c.g >= MIN_LEVEL && c.g <= MAX_LEVEL);
    }
    TEST_ASSERT_EQUAL_UINT8(MIN_LEVEL, colour(Code::Healthy, 0).g);
    TEST_ASSERT_EQUAL_UINT8(MAX_LEVEL, colour(Code::Healthy, PULSE_PERIOD_MS / 2).g);
    const Rgb amber = colour(Code::SensorOffline, 0);
    TEST_ASSERT_EQUAL_UINT8(MAX_LEVEL, amber.r);
    TEST_ASSERT_TRUE(amber.g > 0 && amber.g < amber.r);
    const Rgb off = colour(Code::Off, 0);
    TEST_ASSERT_EQUAL_UINT8(0, off.r + off.g + off.b);
}

void test_led_code_names(void)
{
    TEST_ASSERT_EQUAL_STRING("off", codeName(Code::Off));
    TEST_ASSERT_EQUAL_STRING("healthy", codeName(Code::Healthy));
    TEST_ASSERT_EQUAL_STRING("sensorOffline", codeName(Code::SensorOffline));
    TEST_ASSERT_EQUAL_STRING("fault", codeName(Code::Fault));
}

void run_status_led_tests(void)
{
    RUN_TEST(test_led_code_names);
    RUN_TEST(test_led_lit_after_boot_even_at_night);
    RUN_TEST(test_led_off_when_night_unknown);
    RUN_TEST(test_led_codes_by_priority);
    RUN_TEST(test_led_power_loss_only_in_boot_window);
    RUN_TEST(test_led_colours_are_capped);
}
