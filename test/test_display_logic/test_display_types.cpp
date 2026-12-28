#include <unity.h>

#include "DisplayTypes.h"

using namespace SQM::Display;

void test_page_names_round_trip(void)
{
    const char *expected[] = {"sky", "environment", "cloud", "safety", "gps", "battery", "network"};
    TEST_ASSERT_EQUAL(7, PAGE_COUNT);
    for (size_t i = 0; i < PAGE_COUNT; ++i)
    {
        const Page page = static_cast<Page>(i);
        TEST_ASSERT_EQUAL_STRING(expected[i], pageName(page));
        Page parsed = Page::Network;
        TEST_ASSERT_TRUE(parsePage(expected[i], parsed));
        TEST_ASSERT_EQUAL(static_cast<int>(page), static_cast<int>(parsed));
    }
}

void test_parse_page_exact_names_only(void)
{
    Page page = Page::Gps;
    TEST_ASSERT_FALSE(parsePage("Sky", page));
    TEST_ASSERT_FALSE(parsePage("sky ", page));
    TEST_ASSERT_FALSE(parsePage("", page));
    TEST_ASSERT_FALSE(parsePage(nullptr, page));
    TEST_ASSERT_FALSE(parsePage("wind", page));
    TEST_ASSERT_EQUAL(static_cast<int>(Page::Gps), static_cast<int>(page));
}

void test_brightness_names(void)
{
    uint8_t percent = 0;
    TEST_ASSERT_TRUE(parseLegacyBrightness("low", percent));
    TEST_ASSERT_EQUAL_UINT8(6, percent);
    TEST_ASSERT_TRUE(parseLegacyBrightness("medium", percent));
    TEST_ASSERT_EQUAL_UINT8(50, percent);
    TEST_ASSERT_TRUE(parseLegacyBrightness("high", percent));
    TEST_ASSERT_EQUAL_UINT8(100, percent);
    TEST_ASSERT_FALSE(parseLegacyBrightness("max", percent));
    TEST_ASSERT_FALSE(parseLegacyBrightness("High", percent));
    TEST_ASSERT_FALSE(parseLegacyBrightness(nullptr, percent));
    TEST_ASSERT_EQUAL_UINT8(100, percent);
    TEST_ASSERT_EQUAL_UINT8(0, contrastFor(0));
    TEST_ASSERT_EQUAL_UINT8(0x80, contrastFor(50));
    TEST_ASSERT_EQUAL_UINT8(0xFF, contrastFor(100));
    TEST_ASSERT_EQUAL_UINT8(0xFF, contrastFor(150));
}

void run_display_types_tests(void)
{
    RUN_TEST(test_page_names_round_trip);
    RUN_TEST(test_parse_page_exact_names_only);
    RUN_TEST(test_brightness_names);
}
