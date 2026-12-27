#include "I2cScan.h"

#include "Logger.h"

namespace SQM
{
    String scanI2c(TwoWire &bus, const char *name)
    {
        String found;
        for (uint8_t address = 0x08; address < 0x78; address++)
        {
            bus.beginTransmission(address);
            if (bus.endTransmission() == 0)
                found += String(found.isEmpty() ? "" : ",") + String(address, HEX);
        }
        Logger::info("Main", "%s devices (hex): %s", name, found.isEmpty() ? "none" : found.c_str());
        return found;
    }
} // namespace SQM
