#include "StatusLedDriver.h"

#include <Arduino.h>

#include "BoardProfile.h"
#include "Logger.h"

namespace SQM
{
    uint8_t StatusLedDriver::pinFor(const Config &cfg)
    {
        const uint8_t pin = boardProfile(BUILD_BOARD).statusLed;
        const SensorConfig &s = cfg.sensor;
        const uint8_t used[] = {
            s.i2cSDA,
            s.i2cSCL,
            s.i2c2SDA,
            s.i2c2SCL,
            cfg.gps.rxPin,
            cfg.gps.txPin,
            cfg.rain.rxPin,
            cfg.rain.txPin,
            cfg.wind.speedPin,
            cfg.display.buttonPin};
        for (uint8_t p : used)
        {
            if (p == pin)
            {
                Logger::warn("StatusLed", "GPIO%u is used by a sensor: status LED off", pin);
                return NONE_PIN;
            }
        }
        return pin;
    }

    void StatusLedDriver::begin(uint8_t ledPin)
    {
        if (ledPin == NONE_PIN)
            return;
        pin = ledPin;
        // The DIN pull-down holds the LED dark until now; send an all-off frame.
        pinMode(pin, OUTPUT);
        digitalWrite(pin, LOW);
        rgbLedWrite(pin, 0, 0, 0);
        Logger::info("StatusLed", "Status LED on GPIO%u", pin);
    }

    void StatusLedDriver::startTest(uint32_t nowMs)
    {
        if (!active())
            return;
        testing = true;
        testStartMs = nowMs;
        lastFrameMs = nowMs - FRAME_MS; // draw the first colour now
        Logger::info("StatusLed", "Test sequence");
    }

    void StatusLedDriver::tick(uint32_t nowMs, const StatusLed::Inputs &in)
    {
        if (!active() || nowMs - lastFrameMs < FRAME_MS)
            return;
        lastFrameMs = nowMs;
        code = StatusLed::code(in);
        StatusLed::Rgb next;
        // The test colour wins while the sequence runs.
        if (testing)
            testing = StatusLed::testColour(nowMs - testStartMs, in.settings.brightness, next);
        if (!testing)
            next = StatusLed::colour(code, nowMs, in.settings.brightness);
        if (next.r == shown.r && next.g == shown.g && next.b == shown.b)
            return;
        rgbLedWrite(pin, next.r, next.g, next.b);
        shown = next;
    }
} // namespace SQM
