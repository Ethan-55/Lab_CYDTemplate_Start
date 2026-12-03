#include "farm_control.h"
#include "hal.h"

namespace farm {
namespace {
int32_t values[SourceCount]={};
bool valueValid[SourceCount]={};
uint8_t outputMask=0, switchMask=0;
Rule activeRule;
uint16_t dryPoint=3000,wetPoint=1200;
void applyOutputs(){hal::pcfWrite(static_cast<uint8_t>((~outputMask)&0x0F));}
void evaluateRule()
{
    if(!activeRule.enabled||activeRule.channel>=SourceCount||activeRule.output>3)return;
    bool condition=valueValid[activeRule.channel]&&(activeRule.below?values[activeRule.channel]<=activeRule.threshold:values[activeRule.channel]>=activeRule.threshold);
    if(activeRule.requireSwitch)condition=condition&&((switchMask&(1U<<activeRule.switchIndex))!=0);
    const uint8_t bit=1U<<activeRule.output;
    const uint8_t before=outputMask;
    if(condition)outputMask|=bit;else outputMask&=~bit;
    if(before!=outputMask)applyOutputs();
}
}
void begin()
{
    activeRule.enabled=hal::prefs().getBool("farmEn",false);
    activeRule.channel=hal::prefs().getUChar("farmCh",0)%SourceCount;
    activeRule.output=hal::prefs().getUChar("farmOut",0)%4;
    activeRule.threshold=hal::prefs().getUShort("farmTh",1500);
    activeRule.below=hal::prefs().getBool("farmLow",true);
    activeRule.requireSwitch=hal::prefs().getBool("farmSwEn",false);
    activeRule.switchIndex=hal::prefs().getUChar("farmSw",0)%4;
    dryPoint=hal::prefs().getUShort("soilDry",3000);
    wetPoint=hal::prefs().getUShort("soilWet",1200);
}
uint16_t adcValue(uint8_t ch){return ch<4?static_cast<uint16_t>(values[ch]):0;}
void setAdcValue(uint8_t ch,uint16_t mv){if(ch<4){setMetric(ch,mv);if(ch==0){const int span=static_cast<int>(wetPoint)-dryPoint;int pct=span?((static_cast<int>(mv)-dryPoint)*100/span):0;pct=constrain(pct,0,100);setMetric(SoilMoisture,pct*10,true);}}}
int32_t metricValue(uint8_t source){return source<SourceCount?values[source]:0;}
bool metricValid(uint8_t source){return source<SourceCount&&valueValid[source];}
void setMetric(uint8_t source,int32_t value,bool valid){if(source<SourceCount){values[source]=value;valueValid[source]=valid;evaluateRule();}}
uint8_t outputs(){return outputMask;}
void setOutput(uint8_t ch,bool on){if(ch>3)return;if(activeRule.enabled&&activeRule.output==ch){activeRule.enabled=false;hal::prefs().putBool("farmEn",false);}const uint8_t bit=1U<<ch;if(on)outputMask|=bit;else outputMask&=~bit;applyOutputs();}
uint8_t switchesPressed(){return switchMask;}
void setSwitchesPressed(uint8_t mask){switchMask=mask&0x0F;evaluateRule();}
Rule rule(){return activeRule;}
void setRule(const Rule &r)
{
    const Rule old=activeRule;
    activeRule=r;activeRule.channel%=SourceCount;activeRule.output%=4;
    if(old.enabled&&activeRule.enabled&&old.output!=activeRule.output){outputMask&=static_cast<uint8_t>(~(1U<<old.output));applyOutputs();}
    hal::prefs().putBool("farmEn",activeRule.enabled);hal::prefs().putUChar("farmCh",activeRule.channel);
    hal::prefs().putUChar("farmOut",activeRule.output);hal::prefs().putUShort("farmTh",activeRule.threshold);hal::prefs().putBool("farmLow",activeRule.below);
    hal::prefs().putBool("farmSwEn",activeRule.requireSwitch);hal::prefs().putUChar("farmSw",activeRule.switchIndex);
    evaluateRule();
}
bool ruleCondition(){if(activeRule.channel>=SourceCount||!valueValid[activeRule.channel])return false;bool c=activeRule.below?values[activeRule.channel]<=activeRule.threshold:values[activeRule.channel]>=activeRule.threshold;return c&&(!activeRule.requireSwitch||((switchMask&(1U<<activeRule.switchIndex))!=0));}
uint8_t soilPercent(){return static_cast<uint8_t>(constrain(values[SoilMoisture]/10,0,100));}
uint16_t soilDryPoint(){return dryPoint;}
uint16_t soilWetPoint(){return wetPoint;}
void setSoilDryPoint(uint16_t mv){dryPoint=mv;hal::prefs().putUShort("soilDry",dryPoint);if(valueValid[ADC0])setAdcValue(0,static_cast<uint16_t>(values[ADC0]));}
void setSoilWetPoint(uint16_t mv){wetPoint=mv;hal::prefs().putUShort("soilWet",wetPoint);if(valueValid[ADC0])setAdcValue(0,static_cast<uint16_t>(values[ADC0]));}
}
