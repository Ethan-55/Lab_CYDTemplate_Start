#include <Wire.h>

#include "board_config.h"
#include "hal.h"

namespace hal {
namespace {
constexpr uint8_t ADDRESS = 0x20; // A0-A2 = LOW
constexpr uint8_t OUTPUT_MASK = 0x0F;
uint8_t gLatch = 0xFF;
bool gPresent = false;
}

void pcfBegin()
{
    Wire.begin(cyd::I2C_PIN_SDA, cyd::I2C_PIN_SCL);
    Wire.setClock(100000);
    Wire.beginTransmission(ADDRESS);
    gPresent = Wire.endTransmission() == 0;
    if (gPresent) {
        // PCF8574 inputs must be written HIGH to release their quasi-bidirectional pins.
        gLatch = 0xFF;
        pcfWrite(gLatch);
    }
    Serial.printf("[PCF8574] address=0x%02X %s; P0-P3=output, P4-P7=input\n", ADDRESS, gPresent ? "found" : "not found");
}

bool pcfPresent() { return gPresent; }

bool pcfRead(uint8_t &value)
{
    if (!gPresent || Wire.requestFrom(ADDRESS, static_cast<uint8_t>(1)) != 1) return false;
    value = Wire.read();
    return true;
}

bool pcfWrite(uint8_t value)
{
    if (!gPresent) return false;
    // Preserve released HIGH state on input pins; only P0-P3 are driven low/high.
    gLatch = static_cast<uint8_t>((value & OUTPUT_MASK) | 0xF0);
    Wire.beginTransmission(ADDRESS);
    Wire.write(gLatch);
    return Wire.endTransmission() == 0;
}

uint8_t pcfOutputLatch() { return gLatch & OUTPUT_MASK; }
} // namespace hal
