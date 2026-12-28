#include "WebServer.h"

#include "EthernetLink.h"
#include "OledDisplay.h"

#include <cstring>

// The optional OLED (specs/031-oled-display): its view, its /api/status
// section and the wake/blank routes. The handlers only set requests the loop
// task applies (constitution IV).

namespace SQM
{
    void WebServer::feedDisplay(const Core::DisplayNetwork &network)
    {
        if (display == nullptr || !display->enabled())
            return;
        const Config &cfg = getConfigCallback();
        const SensorSnapshot snapshot = getSensorSnapshot();
        const Readings::Snapshot readings = Core::buildReadings(snapshot, cfg, millis(), static_cast<int64_t>(time(nullptr)));
        const Core::NightState nightState = computeNight(snapshot, cfg);
        display->setView(Core::displayView(snapshot, readings, getSafetyStatus(), cfg, network), {nightState.known, nightState.isNight});
    }

    StatusLed::Inputs WebServer::statusLedInputs() const
    {
        const Config &cfg = getConfigCallback();
        const SensorSnapshot snapshot = getSensorSnapshot();
        const Readings::Snapshot readings = Core::buildReadings(snapshot, cfg, millis(), static_cast<int64_t>(time(nullptr)));
        const Core::NightState night = computeNight(snapshot, cfg);
        const SafetyStatus safety = getSafetyStatus();
        StatusLed::Inputs in;
        in.nightKnown = night.known;
        in.isNight = night.isNight;
        // The first sensor not reading, in blink-count order; rain and wind only when on.
        const Readings::Status ok = Readings::Status::Ok;
        if (readings.light.status != ok)
            in.offline = StatusLed::Sensor::Sky;
        else if (readings.environment.status != ok)
            in.offline = StatusLed::Sensor::Environment;
        else if (readings.infrared.status != ok)
            in.offline = StatusLed::Sensor::Cloud;
        else if (readings.rain.present && readings.rain.status != ok)
            in.offline = StatusLed::Sensor::Rain;
        else if (readings.wind.present && readings.wind.status != ok)
            in.offline = StatusLed::Sensor::Wind;
        in.networkUp = networkOnline();
        // Weather only: a bright sky makes it "unsafe" all day, and missing or
        // faulty sensor data already shows as amber.
        constexpr uint32_t WEATHER = Alpaca::UnsafeCloudCover | Alpaca::UnsafeHumidity | Alpaca::UnsafeDewpoint | Alpaca::UnsafeRain |
                                     Alpaca::UnsafeWind | Alpaca::UnsafeWindGust;
        in.unsafeWeather = safety.evaluatedAtMs != 0 && !safety.isSafe && (safety.reasonFlags & WEATHER) != 0;
        return in;
    }

    void WebServer::appendDisplayStatus(JsonDocument &doc) const
    {
        const Core::DisplayStatus state = display != nullptr ? display->status() : Core::DisplayStatus{};
        Core::writeDisplayStatus(doc.as<JsonObject>(), getConfigCallback(), state);
    }

    void WebServer::setupDisplayRoutes()
    {
        server.on("/api/display/wake", HTTP_POST, [this](AsyncWebServerRequest *request) { handleDisplayRequest(request, true); });
        server.on("/api/display/blank", HTTP_POST, [this](AsyncWebServerRequest *request) { handleDisplayRequest(request, false); });
        // The status LED's test sequence (specs/040): the loop task plays it.
        server.on(
            "/api/led/test",
            HTTP_POST,
            [this](AsyncWebServerRequest *request)
            {
                if (!requireAuth(request))
                    return;
                if (std::strcmp(statusLedState.load(), "none") == 0)
                {
                    request->send(409, "application/json", createErrorJson("This board has no status LED").c_str());
                    return;
                }
                ledTestRequested = true;
                request->send(200, "application/json", "{\"success\":true}");
            });
    }

    void WebServer::handleDisplayRequest(AsyncWebServerRequest *request, bool wake)
    {
        if (!requireAuth(request))
            return;
        if (display == nullptr || !getConfigCallback().display.enabled)
        {
            request->send(409, "application/json", createErrorJson("Display is off in settings").c_str());
            return;
        }
        if (!display->detected())
        {
            request->send(409, "application/json", createErrorJson("Display not detected").c_str());
            return;
        }
        if (display->forcedOff())
        {
            request->send(409, "application/json", createErrorJson("Display is off to save power").c_str());
            return;
        }
        if (wake)
            display->requestWake();
        else
            display->requestBlank();
        request->send(200, "application/json", "{\"success\":true}");
    }
} // namespace SQM
