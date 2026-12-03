#include <Wire.h>
#include "hal.h"

namespace hal {
namespace {
constexpr uint8_t ADDR = 0x48, CONFIG = 1, CONVERSION = 0;
bool present = false;
bool writeReg(uint8_t reg, uint16_t data)
{
    Wire.beginTransmission(ADDR); Wire.write(reg); Wire.write(data >> 8); Wire.write(data);
    return Wire.endTransmission() == 0;
}
bool readReg(uint8_t reg, uint16_t &data)
{
    Wire.beginTransmission(ADDR); Wire.write(reg);
    if (Wire.endTransmission(false) || Wire.requestFrom(ADDR, static_cast<uint8_t>(2)) != 2) return false;
    data = static_cast<uint16_t>(Wire.read()) << 8; data |= Wire.read(); return true;
}
}
bool adsBegin()
{
    Wire.beginTransmission(ADDR); present = Wire.endTransmission() == 0;
    Serial.printf("[ADS1115] 0x48 %s\n", present ? "found" : "not found"); return present;
}
bool adsPresent() { return present; }
bool adsStart(uint8_t ch)
{
    if (!present || ch > 3) return false;
    // Start, AINx-to-GND, +/-4.096V, single shot, 128 SPS, comparator disabled.
    const uint16_t cfg = static_cast<uint16_t>(0xC383 | (static_cast<uint16_t>(4 + ch) << 12));
    return writeReg(CONFIG, cfg);
}
bool adsRead(int16_t &raw)
{
    uint16_t v; if (!present || !readReg(CONVERSION, v)) return false;
    raw = static_cast<int16_t>(v); return true;
}
}
