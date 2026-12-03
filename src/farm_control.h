#pragma once
#include <Arduino.h>

namespace farm {
struct Rule { bool enabled=false; uint8_t channel=0, output=0, switchIndex=0; uint16_t threshold=1500; bool below=true, requireSwitch=false; };
enum Source : uint8_t { ADC0=0, ADC1, ADC2, ADC3, Temperature, Humidity, Light, LDR, SoilMoisture, SourceCount };
void begin();
uint16_t adcValue(uint8_t channel);
void setAdcValue(uint8_t channel,uint16_t millivolts);
int32_t metricValue(uint8_t source);
bool metricValid(uint8_t source);
void setMetric(uint8_t source,int32_t value,bool valid=true);
uint8_t soilPercent();
uint16_t soilDryPoint();
uint16_t soilWetPoint();
void setSoilDryPoint(uint16_t mv);
void setSoilWetPoint(uint16_t mv);
uint8_t outputs();
void setOutput(uint8_t output,bool on);
uint8_t switchesPressed();
void setSwitchesPressed(uint8_t mask);
Rule rule();
void setRule(const Rule &rule);
bool ruleCondition();
}
