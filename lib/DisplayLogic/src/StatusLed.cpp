#include "StatusLed.h"

#include <cstring>
#include <initializer_list>

namespace SQM
{
    namespace StatusLed
    {
        const char *modeName(Mode mode)
        {
            switch (mode)
            {
            case Mode::On:
                return "on";
            case Mode::Off:
                return "off";
            case Mode::Auto:
            default:
                return "auto";
            }
        }

        bool parseMode(const char *name, Mode &mode)
        {
            if (name == nullptr)
                return false;
            for (Mode m : {Mode::Auto, Mode::On, Mode::Off})
            {
                if (std::strcmp(name, modeName(m)) == 0)
                {
                    mode = m;
                    return true;
                }
            }
            return false;
        }

        bool visible(const Inputs &in)
        {
            switch (in.settings.mode)
            {
            case Mode::On:
                return true;
            case Mode::Off:
                return false;
            case Mode::Auto:
            default:
                return in.uptimeMs < BOOT_SHOW_MS || (in.nightKnown && !in.isNight);
            }
        }

        Code code(const Inputs &in)
        {
            if (!visible(in))
                return Code::Off;
            if (!in.ready)
                return Code::Starting;
            if (in.powerLossBoot && in.uptimeMs < BOOT_SHOW_MS)
                return Code::PowerLoss;
            if (in.unsafeWeather)
                return Code::Unsafe;
            if (!in.networkUp)
                return Code::NoNetwork;
            if (in.offline != Sensor::None)
                return Code::SensorOffline;
            return Code::Healthy;
        }

        const char *codeName(Code code)
        {
            switch (code)
            {
            case Code::Starting:
                return "starting";
            case Code::Healthy:
                return "healthy";
            case Code::SensorOffline:
                return "sensorOffline";
            case Code::NoNetwork:
                return "noNetwork";
            case Code::Unsafe:
                return "unsafe";
            case Code::PowerLoss:
                return "powerLoss";
            case Code::Off:
            default:
                return "off";
            }
        }

        uint8_t level(uint8_t brightnessPercent)
        {
            const uint8_t percent = brightnessPercent > Settings::MAX_BRIGHTNESS ? Settings::MAX_BRIGHTNESS : brightnessPercent;
            const uint32_t value = (255U * percent + 50U) / 100U;
            return static_cast<uint8_t>(value == 0 && percent > 0 ? 1 : value);
        }

        namespace
        {
            // Triangle wave bottom..top..bottom over one period.
            uint8_t pulse(uint8_t top, uint32_t nowMs, uint32_t period)
            {
                const uint8_t bottom = top / 8 > 0 ? top / 8 : (top > 0 ? 1 : 0);
                const uint32_t phase = nowMs % period;
                const uint32_t half = period / 2;
                const uint32_t ramp = phase < half ? phase : period - phase;
                return static_cast<uint8_t>(bottom + (top - bottom) * ramp / half);
            }

            bool blinkOn(uint32_t nowMs, uint32_t halfPeriod)
            {
                return (nowMs / halfPeriod) % 2 == 0;
            }

            // N short blinks, then a pause.
            bool countOn(uint32_t nowMs, uint8_t blinks)
            {
                const uint32_t n = blinks < 1 ? 1 : (blinks > 5 ? 5 : blinks);
                const uint32_t cycle = n * 2 * BLINK_MS + BLINK_PAUSE_MS;
                const uint32_t phase = nowMs % cycle;
                return phase < n * 2 * BLINK_MS && blinkOn(phase, BLINK_MS);
            }
        } // namespace

        Rgb colour(Code code, uint32_t nowMs, uint8_t brightnessPercent, uint8_t blinks)
        {
            const uint8_t top = level(brightnessPercent);
            const Rgb red{top, 0, 0};
            switch (code)
            {
            case Code::Starting:
                return {0, 0, pulse(top, nowMs, STARTING_PERIOD_MS)};
            case Code::Healthy:
                return {0, pulse(top, nowMs, PULSE_PERIOD_MS), 0};
            case Code::SensorOffline:
                return countOn(nowMs, blinks) ? Rgb{top, static_cast<uint8_t>(top / 3), 0} : Rgb{};
            case Code::NoNetwork:
                return blinkOn(nowMs, SLOW_BLINK_MS) ? Rgb{top, 0, top} : Rgb{};
            case Code::Unsafe:
                return red;
            case Code::PowerLoss:
                return blinkOn(nowMs, FAST_BLINK_MS) ? red : Rgb{};
            case Code::Off:
            default:
                return {};
            }
        }

        bool testColour(uint32_t elapsedMs, uint8_t brightnessPercent, Rgb &out)
        {
            const uint32_t step = elapsedMs / TEST_STEP_MS;
            if (step >= TEST_STEPS)
                return false;
            const uint8_t top = level(brightnessPercent);
            const Rgb steps[TEST_STEPS] = {{0, top, 0}, {top, static_cast<uint8_t>(top / 3), 0}, {top, 0, 0}, {0, 0, top}, {top, top, top}};
            out = steps[step];
            return true;
        }
    } // namespace StatusLed
} // namespace SQM
