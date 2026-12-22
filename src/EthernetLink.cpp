#include "EthernetLink.h"
#include <WiFi.h>

#if defined(SQM_HAS_ETHERNET)
#include <ETH.h>
#include "Logger.h"
#endif

namespace SQM
{
    bool networkOnline()
    {
        return WiFi.status() == WL_CONNECTED || EthernetLink::online();
    }

    namespace EthernetLink
    {
#if defined(SQM_HAS_ETHERNET)
        namespace
        {
            constexpr const char *TAG = "Ethernet";
            // Waveshare ESP32-S3-ETH: W5500 on its own SPI bus (BoardProfile
            // keeps GPIO 9-14 out of the pin choices).
            constexpr int CS = 14, IRQ = 10, RST = 9, SCK = 13, MISO = 12, MOSI = 11;
            bool started = false;

            void onEvent(arduino_event_id_t event, arduino_event_info_t)
            {
                switch (event)
                {
                case ARDUINO_EVENT_ETH_CONNECTED:
                    Logger::info(TAG, "Cable connected (%u Mbit/s, %s duplex)", ETH.linkSpeed(), ETH.fullDuplex() ? "full" : "half");
                    break;
                case ARDUINO_EVENT_ETH_GOT_IP:
                    Logger::info(TAG, "Got IP address: %s", ETH.localIP().toString().c_str());
                    ETH.setDefault(); // the wire first; Wi-Fi is the fallback
                    break;
                case ARDUINO_EVENT_ETH_LOST_IP:
                case ARDUINO_EVENT_ETH_DISCONNECTED:
                    Logger::warn(TAG, event == ARDUINO_EVENT_ETH_LOST_IP ? "Lost IP address" : "Cable disconnected");
                    if (WiFi.STA.hasIP())
                        WiFi.STA.setDefault();
                    break;
                default:
                    break;
                }
            }
        } // namespace

        void begin(const std::string &hostname)
        {
            started = ETH.begin(ETH_PHY_W5500, 1, CS, IRQ, RST, SPI3_HOST, SCK, MISO, MOSI);
            if (!started)
            {
                Logger::warn(TAG, "No Ethernet chip found");
                return;
            }
            // The interface exists now; DHCP starts when a cable links, with this name.
            ETH.setHostname(hostname.c_str());
            Network.onEvent(onEvent);
            Logger::info(TAG, "Started (MAC %s)", ETH.macAddress().c_str());
        }

        bool present()
        {
            return started;
        }
        bool linkUp()
        {
            return started && ETH.linkUp();
        }
        bool online()
        {
            return started && ETH.linkUp() && ETH.hasIP();
        }
        std::string ip()
        {
            return online() ? std::string(ETH.localIP().toString().c_str()) : std::string();
        }
        std::string mac()
        {
            return started ? std::string(ETH.macAddress().c_str()) : std::string();
        }
        uint16_t speedMbps()
        {
            return linkUp() ? ETH.linkSpeed() : 0;
        }
        bool fullDuplex()
        {
            return linkUp() && ETH.fullDuplex();
        }
#else
        void begin(const std::string &) {}
        bool present()
        {
            return false;
        }
        bool linkUp()
        {
            return false;
        }
        bool online()
        {
            return false;
        }
        std::string ip()
        {
            return {};
        }
        std::string mac()
        {
            return {};
        }
        uint16_t speedMbps()
        {
            return 0;
        }
        bool fullDuplex()
        {
            return false;
        }
#endif
    } // namespace EthernetLink
} // namespace SQM
