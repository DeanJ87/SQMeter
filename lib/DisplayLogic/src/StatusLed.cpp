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
            if (in.unsafeWeather || (in.powerLossBoot && in.uptimeMs < BOOT_SHOW_MS))
                return Code::Fault;
            if (!in.sensorsOk)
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
            case Code::Fault:
                return "fault";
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

        Rgb colour(Code code, uint32_t nowMs, uint8_t brightnessPercent)
        {
            const uint8_t top = level(brightnessPercent);
            switch (code)
            {
            case Code::Fault:
                return {top, 0, 0};
            case Code::Starting:
                return {0, 0, top};
            case Code::SensorOffline:
                return {top, static_cast<uint8_t>(top / 3), 0};
            case Code::Healthy:
            {
                // Triangle wave bottom..top..bottom over one period.
                const uint8_t bottom = top / 8 > 0 ? top / 8 : (top > 0 ? 1 : 0);
                const uint32_t phase = nowMs % PULSE_PERIOD_MS;
                const uint32_t half = PULSE_PERIOD_MS / 2;
                const uint32_t ramp = phase < half ? phase : PULSE_PERIOD_MS - phase;
                return {0, static_cast<uint8_t>(bottom + (top - bottom) * ramp / half), 0};
            }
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
