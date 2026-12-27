#include "StatusLed.h"

namespace SQM
{
    namespace StatusLed
    {
        bool visible(const Inputs &in)
        {
            return in.uptimeMs < BOOT_SHOW_MS || (in.nightKnown && !in.isNight);
        }

        Code code(const Inputs &in)
        {
            if (!visible(in))
                return Code::Off;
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

        Rgb colour(Code code, uint32_t nowMs)
        {
            switch (code)
            {
            case Code::Fault:
                return {MAX_LEVEL, 0, 0};
            case Code::SensorOffline:
                return {MAX_LEVEL, MAX_LEVEL / 3, 0};
            case Code::Healthy:
            {
                // Triangle wave MIN..MAX..MIN over one period.
                const uint32_t phase = nowMs % PULSE_PERIOD_MS;
                const uint32_t half = PULSE_PERIOD_MS / 2;
                const uint32_t ramp = phase < half ? phase : PULSE_PERIOD_MS - phase;
                const uint8_t level = static_cast<uint8_t>(MIN_LEVEL + (MAX_LEVEL - MIN_LEVEL) * ramp / half);
                return {0, level, 0};
            }
            case Code::Off:
            default:
                return {};
            }
        }
    } // namespace StatusLed
} // namespace SQM
