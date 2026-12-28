#pragma once

#include <cstdint>

// The ETH-THT board's addressable status LED (WS2812B on GPIO38, specs/040).
// It sits on the SQM mast, so any light it gives can leak into the sky
// reading: in Auto it is only lit for a few minutes after boot and in
// daylight, and it is dim by default.
// Patterns (one LED, so colour and rhythm both carry meaning):
//   blue fast pulse    starting (until the first sensor check)
//   green slow pulse   healthy
//   amber N blinks     sensor offline: 1 sky, 2 temperature/humidity, 3 cloud,
//                      4 rain, 5 wind (the first one missing), then a pause
//   purple slow blink  no network (no WiFi and no cable)
//   red steady         unsafe weather (rain, cloud, wind, humidity, dew point)
//   red fast blink     restarted after a power loss (first 5 minutes)

namespace SQM
{
    namespace StatusLed
    {
        constexpr uint32_t BOOT_SHOW_MS = 5UL * 60UL * 1000UL; // Auto: lit after every boot
        constexpr uint32_t PULSE_PERIOD_MS = 4000;             // healthy
        constexpr uint32_t STARTING_PERIOD_MS = 1000;          // starting
        constexpr uint32_t BLINK_MS = 250;                     // each amber blink, on then off
        constexpr uint32_t BLINK_PAUSE_MS = 1500;              // after the amber blinks
        constexpr uint32_t SLOW_BLINK_MS = 1000;               // no network, on then off
        constexpr uint32_t FAST_BLINK_MS = 150;                // power loss, on then off
        constexpr uint32_t TEST_STEP_MS = 1200;                // each colour of the test sequence
        constexpr uint8_t TEST_STEPS = 5;                      // green, amber, red, blue, white

        enum class Mode : uint8_t
        {
            Auto, // after boot and in known daylight
            On,
            Off,
        };

        // The owner's settings (config "statusLed").
        struct Settings
        {
            static constexpr uint8_t MIN_BRIGHTNESS = 1;
            static constexpr uint8_t MAX_BRIGHTNESS = 100;
            static constexpr uint8_t DEFAULT_BRIGHTNESS = 12;
            Mode mode = Mode::Auto;
            uint8_t brightness = DEFAULT_BRIGHTNESS; // % of full scale
        };

        const char *modeName(Mode mode); // "auto", "on", "off"
        bool parseMode(const char *name, Mode &mode);

        enum class Code : uint8_t
        {
            Off,
            Starting, // booted, first sensor check not done yet
            Healthy,
            SensorOffline,
            NoNetwork,
            Unsafe,
            PowerLoss,
        };

        // Which sensor the amber blinks count (the first one offline).
        enum class Sensor : uint8_t
        {
            None = 0,
            Sky = 1,
            Environment = 2,
            Cloud = 3,
            Rain = 4,
            Wind = 5,
        };

        struct Inputs
        {
            Settings settings;
            uint32_t uptimeMs = 0;
            bool ready = false; // the first sensor check has run since boot
            bool nightKnown = false;
            bool isNight = false;
            Sensor offline = Sensor::None; // the first sensor not reading
            bool networkUp = false;        // WiFi joined or the cable has an address
            bool unsafeWeather = false;    // unsafe for rain, cloud, wind, humidity or dew point
            bool powerLossBoot = false;    // the last restart was a brownout
        };

        struct Rgb
        {
            uint8_t r = 0;
            uint8_t g = 0;
            uint8_t b = 0;
        };

        // Off: never. On: always. Auto: after boot or in known daylight; never
        // at night or when it can't tell (no location set).
        bool visible(const Inputs &in);
        Code code(const Inputs &in);
        // "off", "starting", "healthy", "sensorOffline", "noNetwork", "unsafe", "powerLoss"
        const char *codeName(Code code);
        // The top channel level for a brightness in % (never 0 for 1 %).
        uint8_t level(uint8_t brightnessPercent);
        // The frame at nowMs; blinks is the amber count (1-5) for SensorOffline.
        Rgb colour(Code code, uint32_t nowMs, uint8_t brightnessPercent, uint8_t blinks = 1);
        // The test sequence, elapsedMs after it started: false once it is over.
        bool testColour(uint32_t elapsedMs, uint8_t brightnessPercent, Rgb &out);
    } // namespace StatusLed
} // namespace SQM
