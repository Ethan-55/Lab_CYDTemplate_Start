#include <Wire.h>
#include "board_config.h"
#include "hal.h"

namespace hal {
namespace { constexpr uint8_t ADDR = 0x20; bool present = false; }
void pcfBegin()
{
    Wire.begin(cyd::I2C_PIN_SDA, cyd::I2C_PIN_SCL);
    Wire.setClock(100000);
    Wire.beginTransmission(ADDR);
    present = Wire.endTransmission() == 0;
    if (present) pcfWrite(0xFF); // release P4-P7 for input; LEDs off on P0-P3
    Serial.printf("[PCF8574] 0x20 %s\n", present ? "found" : "not found");
}
bool pcfPresent() { return present; }
bool pcfRead(uint8_t &value)
{
    if (!present || Wire.requestFrom(ADDR, static_cast<uint8_t>(1)) != 1) return false;
    value = Wire.read(); return true;
}
bool pcfWrite(uint8_t portValues)
{
    if (!present) return false;
    Wire.beginTransmission(ADDR);
    Wire.write(static_cast<uint8_t>((portValues & 0x0F) | 0xF0));
    return Wire.endTransmission() == 0;
}
}
