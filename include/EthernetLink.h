#pragma once

#include <cstdint>
#include <string>

namespace SQM
{
    // Wired Ethernet on boards that have it (the ESP32-S3-ETH's W5500, built
    // with SQM_HAS_ETHERNET). DHCP, with the device's hostname. While it has an
    // address it is the default route and the device's main address; Wi-Fi is
    // the fallback. On other boards every call is a no-op that reports "none".
    namespace EthernetLink
    {
        void begin(const std::string &hostname);
        bool present();   // the chip answered at start-up
        bool linkUp();    // cable to a live port
        bool online();    // link up with an IPv4 address
        std::string ip(); // empty while offline
        std::string mac();
        uint16_t speedMbps(); // 0 without a link
        bool fullDuplex();
    } // namespace EthernetLink

    // Joined a network by either route (not just the setup hotspot).
    bool networkOnline();
} // namespace SQM
