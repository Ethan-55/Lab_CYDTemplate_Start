#include <Wire.h>
#include "hal.h"

namespace hal {
namespace {
constexpr uint8_t SHT_ADDR_A=0x44, SHT_ADDR_B=0x45, BH_ADDR_A=0x23, BH_ADDR_B=0x5C;
Environment data;
uint8_t bhAddress=0, shtAddress=0;
bool shtWaiting=false;
uint32_t shtReadAt=0, shtNextAt=0, bhNextAt=0;

bool probe(uint8_t addr){Wire.beginTransmission(addr);return Wire.endTransmission()==0;}
bool shtWriteCommand(uint16_t cmd)
{
    Wire.beginTransmission(shtAddress);Wire.write(cmd>>8);Wire.write(cmd&0xFF);return Wire.endTransmission()==0;
}
uint8_t crc8(const uint8_t *bytes)
{
    uint8_t crc=0xFF;
    for(uint8_t n=0;n<2;++n){crc^=bytes[n];for(uint8_t b=0;b<8;++b)crc=(crc&0x80)?static_cast<uint8_t>((crc<<1)^0x31):static_cast<uint8_t>(crc<<1);}
    return crc;
}
}
void envBegin()
{
    if(probe(SHT_ADDR_A)){data.shtPresent=true;shtAddress=SHT_ADDR_A;}
    else if(probe(SHT_ADDR_B)){data.shtPresent=true;shtAddress=SHT_ADDR_B;}
    data.lightPresent=probe(BH_ADDR_A);
    if(data.lightPresent)bhAddress=BH_ADDR_A;
    else if(probe(BH_ADDR_B)){data.lightPresent=true;bhAddress=BH_ADDR_B;}
    if(data.lightPresent){Wire.beginTransmission(bhAddress);Wire.write(0x10);data.lightPresent=Wire.endTransmission()==0;bhNextAt=millis()+180;}
    if(data.shtPresent){shtWaiting=shtWriteCommand(0x2400);shtReadAt=millis()+20;shtNextAt=millis()+2000;}
    Serial.printf("[ENV] SHT31 %s | BH1750 %s (0x%02X)\n",data.shtPresent?"found":"not found",data.lightPresent?"found":"not found",bhAddress);
}
void envUpdate(uint32_t now)
{
    if(data.shtPresent){
        if(shtWaiting&&static_cast<int32_t>(now-shtReadAt)>=0){
            uint8_t b[6];
            if(Wire.requestFrom(shtAddress,static_cast<uint8_t>(6))==6){
                for(uint8_t i=0;i<6;++i)b[i]=Wire.read();
                if(crc8(b)==b[2]&&crc8(b+3)==b[5]){
                    const uint16_t tr=(static_cast<uint16_t>(b[0])<<8)|b[1];
                    const uint16_t hr=(static_cast<uint16_t>(b[3])<<8)|b[4];
                    data.temperatureC=-45.0f+175.0f*tr/65535.0f;
                    data.humidityPct=100.0f*hr/65535.0f;data.shtValid=true;
                }else data.shtValid=false;
            }else data.shtValid=false;
            shtWaiting=false;
        }
        if(!shtWaiting&&static_cast<int32_t>(now-shtNextAt)>=0){shtWaiting=shtWriteCommand(0x2400);shtReadAt=now+20;shtNextAt=now+2000;}
    }
    if(data.lightPresent&&static_cast<int32_t>(now-bhNextAt)>=0){
        if(Wire.requestFrom(bhAddress,static_cast<uint8_t>(2))==2){
            const uint16_t raw=(static_cast<uint16_t>(Wire.read())<<8)|Wire.read();data.lux=raw/1.2f;data.lightValid=true;
        }else data.lightValid=false;
        bhNextAt=now+500;
    }
}
const Environment &environment(){return data;}
}
