#pragma once

#include <Arduino.h>
#include <Wire.h>

namespace SQM
{
    // The addresses that answer on a bus, as hex ("29,5a,76"), logged; for
    // /api/status, so a wiring fault shows without a serial cable.
    String scanI2c(TwoWire &bus, const char *name);
} // namespace SQM
