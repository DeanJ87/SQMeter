#pragma once

#include <cstdint>

#include "Config.h"
#include "StatusLed.h"

namespace SQM
{
    // Drives the board's WS2812 status LED from the loop task (the colour
    // policy is StatusLed in DisplayLogic).
    class StatusLedDriver
    {
    public:
        // The board's LED pin, or 255 when the settings put a sensor on it.
        static uint8_t pinFor(const Config &cfg);
        // pin 255 (none) leaves the driver off. Shows "starting" (blue) at once
        // unless the LED is set to off.
        void begin(uint8_t ledPin, const StatusLed::Settings &settings);
        // With each sensor snapshot: night, sensor health and weather safety.
        void refresh(const StatusLed::Inputs &fresh);
        // Every loop pass: the next frame, starting the test sequence when asked.
        void tick(uint32_t nowMs, const StatusLed::Settings &settings, bool testRequested);
        bool active() const { return pin != NONE_PIN; }
        // Plays the test sequence (green, amber, red, blue, white) whatever the mode.
        void startTest(uint32_t nowMs);
        StatusLed::Code shownCode() const { return code; }

    private:
        static constexpr uint8_t NONE_PIN = 255;
        static constexpr uint32_t FRAME_MS = 40;
        uint8_t pin = NONE_PIN;
        uint32_t lastFrameMs = 0;
        StatusLed::Rgb shown;
        StatusLed::Code code = StatusLed::Code::Off;
        StatusLed::Inputs health; // ready once the first refresh arrives
        bool testing = false;
        uint32_t testStartMs = 0;
    };
} // namespace SQM
