#pragma once

#include <cstdint>

// The ETH-THT board's addressable status LED (WS2812B on GPIO38). It sits on
// the SQM mast, so any light it gives can leak into the sky reading: it is
// only lit for a few minutes after boot and in daylight, always dim.
// Colours: green slow pulse = healthy, amber = a sensor offline,
// red = unsafe for the weather (rain, cloud, wind, humidity, dew point) or a
// power-loss restart.

namespace SQM
{
    namespace StatusLed
    {
        constexpr uint32_t BOOT_SHOW_MS = 5UL * 60UL * 1000UL; // lit after every boot
        constexpr uint8_t MAX_LEVEL = 32;                      // of 255: about 12 %
        constexpr uint8_t MIN_LEVEL = 4;                       // bottom of the healthy pulse
        constexpr uint32_t PULSE_PERIOD_MS = 4000;

        enum class Code : uint8_t
        {
            Off,
            Healthy,
            SensorOffline,
            Fault,
        };

        struct Inputs
        {
            uint32_t uptimeMs = 0;
            bool nightKnown = false;
            bool isNight = false;
            bool sensorsOk = false;
            bool unsafeWeather = false; // unsafe for rain, cloud, wind, humidity or dew point
            bool powerLossBoot = false; // the last restart was a brownout
        };

        struct Rgb
        {
            uint8_t r = 0;
            uint8_t g = 0;
            uint8_t b = 0;
        };

        // Lit only after boot or in known daylight; never at night or when it
        // can't tell (no location set).
        bool visible(const Inputs &in);
        Code code(const Inputs &in);
        const char *codeName(Code code); // "off", "healthy", "sensorOffline", "fault"
        Rgb colour(Code code, uint32_t nowMs);
        inline Rgb frame(const Inputs &in, uint32_t nowMs)
        {
            return colour(code(in), nowMs);
        }
    } // namespace StatusLed
} // namespace SQM
