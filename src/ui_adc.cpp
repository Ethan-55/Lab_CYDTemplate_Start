#include "hal.h"
#include "ui.h"
#include "farm_control.h"
#include <math.h>

namespace {
constexpr uint16_t HISTORY=60;
const lv_color_t COLORS[4]={lv_color_hex(0x49E780),lv_color_hex(0x9BE15D),lv_color_hex(0xFFC857),lv_color_hex(0x42D6B5)};
lv_obj_t *chart,*statusLabel,*pauseButton,*pauseText;
lv_obj_t *gauges[4],*valueLabels[4];
lv_obj_t *climateValues[4],*climateState,*soilValue,*soilStatus,*soilBar;
lv_obj_t *ruleEnable,*ruleChannelText,*ruleOutputText,*ruleGateText,*ruleThreshold,*ruleThresholdText,*ruleMode,*ruleModeText,*ruleStatus;
uint8_t selectedSource=0,selectedOutput=0,selectedGate=0;
const char *GATE_NAMES[5]={"NONE","P4 / SW0","P5 / SW1","P6 / SW2","P7 / SW3"};
lv_chart_series_t *series[4];
bool paused=false, converting=false;
uint8_t channel=0;
uint32_t startedAt=0;
uint16_t millivolts[4]={};
const char *SOURCE_NAMES[9]={"ADC A0","ADC A1","ADC A2","ADC A3","Temperature","Humidity","Light lux","Board LDR","Soil moisture"};
const int32_t SOURCE_MAX[9]={3300,3300,3300,3300,8000,10000,50000,4095,1000};

void setThresholdLabel()
{
    const uint8_t src=selectedSource;const int32_t v=lv_slider_get_value(ruleThreshold);
    if(src<4)lv_label_set_text_fmt(ruleThresholdText,"Threshold: %ld.%03ld V",static_cast<long>(v/1000),static_cast<long>(v%1000));
    else if(src==farm::Temperature)lv_label_set_text_fmt(ruleThresholdText,"Threshold: %ld.%01ld C",static_cast<long>(v/100),static_cast<long>((v%100)/10));
    else if(src==farm::Humidity)lv_label_set_text_fmt(ruleThresholdText,"Threshold: %ld.%01ld%%",static_cast<long>(v/100),static_cast<long>((v%100)/10));
    else if(src==farm::Light)lv_label_set_text_fmt(ruleThresholdText,"Threshold: %ld lux",static_cast<long>(v));
    else if(src==farm::LDR)lv_label_set_text_fmt(ruleThresholdText,"Threshold: LDR raw %ld",static_cast<long>(v));
    else lv_label_set_text_fmt(ruleThresholdText,"Threshold: %ld.%01ld%% soil",static_cast<long>(v/10),static_cast<long>(v%10));
}
void refreshRuleStatus()
{
    if(!ruleStatus)return;const farm::Rule r=farm::rule();
    if(!r.enabled){if(lv_obj_has_state(ruleEnable,LV_STATE_CHECKED)){lv_obj_clear_state(ruleEnable,LV_STATE_CHECKED);lv_label_set_text(ruleStatus,"Manual override | automation paused");}return;}
    if(!farm::metricValid(r.channel)){lv_label_set_text_fmt(ruleStatus,"WAITING FOR %s SENSOR",SOURCE_NAMES[r.channel]);return;}
    if(r.channel<4)lv_label_set_text_fmt(ruleStatus,"AUTO LED%u | %s %s %u.%03uV | %s",r.output,SOURCE_NAMES[r.channel],r.below?"<=":">=",r.threshold/1000,r.threshold%1000,farm::ruleCondition()?"ACTIVE":"STANDBY");
    else if(r.channel==farm::Temperature)lv_label_set_text_fmt(ruleStatus,"AUTO LED%u | TEMP %s %u.%01u C | %s",r.output,r.below?"<=":">=",r.threshold/100,r.threshold%100/10,farm::ruleCondition()?"ACTIVE":"STANDBY");
    else if(r.channel==farm::Humidity)lv_label_set_text_fmt(ruleStatus,"AUTO LED%u | RH %s %u.%01u%% | %s",r.output,r.below?"<=":">=",r.threshold/100,r.threshold%100/10,farm::ruleCondition()?"ACTIVE":"STANDBY");
    else if(r.channel==farm::Light)lv_label_set_text_fmt(ruleStatus,"AUTO LED%u | LIGHT %s %u lux | %s",r.output,r.below?"<=":">=",r.threshold,farm::ruleCondition()?"ACTIVE":"STANDBY");
    else if(r.channel==farm::LDR)lv_label_set_text_fmt(ruleStatus,"AUTO LED%u | LDR %s %u raw | %s",r.output,r.below?"<=":">=",r.threshold,farm::ruleCondition()?"ACTIVE":"STANDBY");
    else lv_label_set_text_fmt(ruleStatus,"AUTO LED%u | SOIL %s %u.%01u%% | %s",r.output,r.below?"<=":">=",r.threshold/10,r.threshold%10,farm::ruleCondition()?"ACTIVE":"STANDBY");
}
void saveRule(lv_event_t *);
void updateSourceSelection()
{
    const uint8_t src=selectedSource;lv_label_set_text(ruleChannelText,SOURCE_NAMES[src]);lv_slider_set_range(ruleThreshold,0,SOURCE_MAX[src]);
    if(lv_slider_get_value(ruleThreshold)>SOURCE_MAX[src])lv_slider_set_value(ruleThreshold,SOURCE_MAX[src],LV_ANIM_OFF);
    setThresholdLabel();saveRule(nullptr);
}
void sourcePrevious(lv_event_t *){selectedSource=(selectedSource+8)%9;updateSourceSelection();hal::soundTone(850,35);}
void sourceNext(lv_event_t *){selectedSource=(selectedSource+1)%9;updateSourceSelection();hal::soundTone(1150,35);}
void outputPrevious(lv_event_t *){selectedOutput=(selectedOutput+3)%4;lv_label_set_text_fmt(ruleOutputText,"LED%u",selectedOutput);saveRule(nullptr);hal::soundTone(850,35);}
void outputNext(lv_event_t *){selectedOutput=(selectedOutput+1)%4;lv_label_set_text_fmt(ruleOutputText,"LED%u",selectedOutput);saveRule(nullptr);hal::soundTone(1150,35);}
void gatePrevious(lv_event_t *){selectedGate=(selectedGate+4)%5;lv_label_set_text(ruleGateText,GATE_NAMES[selectedGate]);saveRule(nullptr);hal::soundTone(850,35);}
void gateNext(lv_event_t *){selectedGate=(selectedGate+1)%5;lv_label_set_text(ruleGateText,GATE_NAMES[selectedGate]);saveRule(nullptr);hal::soundTone(1150,35);}

void arcExec(void *obj,int32_t v){lv_arc_set_value(static_cast<lv_obj_t *>(obj),v);}
void setGauge(uint8_t ch,uint16_t mv)
{
    lv_anim_t a; lv_anim_init(&a); lv_anim_set_var(&a,gauges[ch]);
    lv_anim_set_values(&a,lv_arc_get_value(gauges[ch]),mv); lv_anim_set_time(&a,180);
    lv_anim_set_exec_cb(&a,arcExec); lv_anim_start(&a);
    lv_label_set_text_fmt(valueLabels[ch],"%u.%03uV",mv/1000,mv%1000);
}
void togglePause(lv_event_t *)
{
    paused=!paused; lv_label_set_text(pauseText,paused?"RESUME":"PAUSE");
    lv_obj_set_style_bg_color(pauseButton,paused?lv_color_hex(0xA66A27):lv_color_hex(0x287A45),0);
    lv_label_set_text(statusLabel,paused?"Acquisition paused":"Live acquisition | 4 channels");
    hal::soundTone(paused?520:1180,55);
}
void clearGraph(lv_event_t *)
{
    for(uint8_t c=0;c<4;++c){lv_chart_set_all_value(chart,series[c],0); millivolts[c]=0; setGauge(c,0);}
    lv_chart_refresh(chart); hal::soundTone(760,50);
}
farm::Rule readRuleWidgets()
{
    farm::Rule r=farm::rule();
    r.enabled=lv_obj_has_state(ruleEnable,LV_STATE_CHECKED);
    r.channel=selectedSource;
    r.output=selectedOutput;
    r.requireSwitch=selectedGate!=0; r.switchIndex=selectedGate?selectedGate-1:0;
    r.threshold=lv_slider_get_value(ruleThreshold);
    r.below=!lv_obj_has_state(ruleMode,LV_STATE_CHECKED);
    return r;
}
void saveRule(lv_event_t *)
{
    const farm::Rule r=readRuleWidgets(); farm::setRule(r);
    if(r.enabled)refreshRuleStatus();
    else lv_label_set_text(ruleStatus,r.requireSwitch?"RULE OFF | SW interlock configured":"RULE OFF | manual LED control");
    hal::soundTone(r.enabled?1260:600,45);
}
void thresholdChanged(lv_event_t *e)
{
    setThresholdLabel();
    if(lv_event_get_code(e)==LV_EVENT_RELEASED)saveRule(e);
}
void ruleModeChanged(lv_event_t *)
{
    const bool above=lv_obj_has_state(ruleMode,LV_STATE_CHECKED);
    lv_label_set_text(ruleModeText,above?"ON ABOVE":"ON BELOW"); saveRule(nullptr);
}
void climateTileClicked(lv_event_t *e)
{
    const uint8_t source=static_cast<uint8_t>(reinterpret_cast<uintptr_t>(lv_event_get_user_data(e)));
    selectedSource=source;updateSourceSelection();hal::soundTone(1120+source*90,40);
}
void refreshSoil();
void soilCalDry(lv_event_t *)
{
    if(!farm::metricValid(farm::ADC0)){lv_label_set_text(soilStatus,"No A0 reading yet");return;}
    farm::setSoilDryPoint(farm::adcValue(0));hal::soundTone(900,50);refreshSoil();
}
void soilCalWet(lv_event_t *)
{
    if(!farm::metricValid(farm::ADC0)){lv_label_set_text(soilStatus,"No A0 reading yet");return;}
    farm::setSoilWetPoint(farm::adcValue(0));hal::soundTone(1300,50);refreshSoil();
}
void refreshSoil()
{
    if(!soilValue)return;
    if(!farm::metricValid(farm::ADC0)){lv_label_set_text(soilValue,"-- %");lv_label_set_text(soilStatus,"Connect soil probe to ADS1115 A0");lv_bar_set_value(soilBar,0,LV_ANIM_OFF);return;}
    const uint8_t pct=farm::soilPercent();lv_label_set_text_fmt(soilValue,"%u%%",pct);lv_bar_set_value(soilBar,pct,LV_ANIM_ON);
    lv_label_set_text_fmt(soilStatus,"A0 %u mV | dry %u mV | wet %u mV | press DRY/WET to calibrate",farm::adcValue(0),farm::soilDryPoint(),farm::soilWetPoint());
}
void updateEnvironment(lv_timer_t *)
{
    hal::envUpdate(millis());const hal::Environment &env=hal::environment();
    farm::setMetric(farm::Temperature,static_cast<int32_t>(lroundf(env.temperatureC*100)),env.shtValid);
    farm::setMetric(farm::Humidity,static_cast<int32_t>(lroundf(env.humidityPct*100)),env.shtValid);
    farm::setMetric(farm::Light,static_cast<int32_t>(lroundf(env.lux)),env.lightValid);
    const int ldr=hal::ldrRaw();farm::setMetric(farm::LDR,ldr,true);
    if(env.shtValid)lv_label_set_text_fmt(climateValues[0],"%.1f C",env.temperatureC);else lv_label_set_text(climateValues[0],"--.- C");
    if(env.shtValid)lv_label_set_text_fmt(climateValues[1],"%.0f%% RH",env.humidityPct);else lv_label_set_text(climateValues[1],"-- % RH");
    if(env.lightValid)lv_label_set_text_fmt(climateValues[2],"%.0f lx",env.lux);else lv_label_set_text(climateValues[2],"-- lx");
    lv_label_set_text_fmt(climateValues[3],"%d%%",100-ldr*100/4095);
    lv_label_set_text_fmt(climateState,"SHT31 %s | BH1750 %s | board LDR online",env.shtValid?"ONLINE":"OFFLINE",env.lightValid?"ONLINE":"OFFLINE");
    refreshSoil();
    refreshRuleStatus();
}
lv_obj_t *makeClimateTile(lv_obj_t *parent,const char *title,const char *value,uint8_t source,lv_color_t color)
{
    lv_obj_t *tile=lv_btn_create(parent);lv_obj_set_size(tile,64,52);
    lv_obj_set_style_bg_color(tile,lv_color_hex(0x173322),0);lv_obj_set_style_border_color(tile,color,0);
    lv_obj_set_style_border_width(tile,1,0);lv_obj_set_style_radius(tile,10,0);
    lv_obj_add_event_cb(tile,climateTileClicked,LV_EVENT_CLICKED,reinterpret_cast<void *>(static_cast<uintptr_t>(source)));
    lv_obj_t *name=lv_label_create(tile);lv_label_set_text(name,title);lv_obj_set_style_text_color(name,color,0);lv_obj_align(name,LV_ALIGN_TOP_MID,0,0);lv_obj_clear_flag(name,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *reading=lv_label_create(tile);lv_label_set_text(reading,value);lv_obj_align(reading,LV_ALIGN_BOTTOM_MID,0,-1);lv_obj_clear_flag(reading,LV_OBJ_FLAG_CLICKABLE);
    climateValues[source-4]=reading;return tile;
}
void animateRead(lv_timer_t *)
{
    if(paused||!hal::adsPresent()) return;
    const uint32_t now=millis();
    if(!converting){
        if(!hal::adsStart(channel)){lv_label_set_text(statusLabel,"ADS1115 I2C start failed");return;}
        startedAt=now; converting=true; return;
    }
    if(now-startedAt<12) return;
    int16_t raw;
    if(!hal::adsRead(raw)){lv_label_set_text(statusLabel,"ADS1115 conversion read failed");converting=false;return;}
    // +/-4.096V full scale: one bit is 125uV. Display 0..3.300V for CYD-safe inputs.
    int32_t mv=(static_cast<int32_t>(raw)*125)/1000;
    if(mv<0)mv=0; if(mv>3300)mv=3300;
    const uint8_t sampledChannel=channel;
    millivolts[sampledChannel]=static_cast<uint16_t>(mv);
    farm::setAdcValue(sampledChannel,static_cast<uint16_t>(mv));
    lv_chart_set_next_value(chart,series[sampledChannel],static_cast<lv_coord_t>(mv));
    setGauge(sampledChannel,static_cast<uint16_t>(mv));
    if(sampledChannel==0)refreshSoil();
    channel=(channel+1)&3; converting=false;
    lv_label_set_text_fmt(statusLabel,"ADS1115 0x48 | live | A%u sampled",(channel+3)&3);
    const farm::Rule current=farm::rule();
    if(current.enabled&&sampledChannel==current.channel)lv_label_set_text_fmt(ruleStatus,"AUTO LED%u | A%u %s %u.%03uV | %s",current.output,current.channel,current.below?"<=":">=",current.threshold/1000,current.threshold%1000,farm::ruleCondition()?"ACTIVE":"STANDBY");
    else if(!current.enabled&&lv_obj_has_state(ruleEnable,LV_STATE_CHECKED)){lv_obj_clear_state(ruleEnable,LV_STATE_CHECKED);lv_label_set_text(ruleStatus,"Manual override | automation paused");}
}

lv_obj_t *makeGauge(lv_obj_t *parent,uint8_t ch)
{
    lv_obj_t *tile=lv_obj_create(parent); lv_obj_remove_style_all(tile); lv_obj_set_size(tile,60,83);
    lv_obj_set_style_bg_color(tile,lv_color_hex(0x142236),0); lv_obj_set_style_bg_opa(tile,LV_OPA_COVER,0);
    lv_obj_set_style_radius(tile,10,0); lv_obj_set_style_border_width(tile,1,0); lv_obj_set_style_border_color(tile,COLORS[ch],0);
    lv_obj_t *arc=lv_arc_create(tile); lv_obj_set_size(arc,52,52); lv_obj_align(arc,LV_ALIGN_TOP_MID,0,-1);
    lv_arc_set_bg_angles(arc,135,45); lv_arc_set_rotation(arc,0); lv_arc_set_range(arc,0,3300); lv_arc_set_value(arc,0);
    lv_obj_set_style_arc_color(arc,lv_color_hex(0x29394E),LV_PART_MAIN);
    lv_obj_set_style_arc_color(arc,COLORS[ch],LV_PART_INDICATOR);
    lv_obj_set_style_arc_width(arc,5,LV_PART_MAIN); lv_obj_set_style_arc_width(arc,5,LV_PART_INDICATOR);
    lv_obj_set_style_opa(arc,LV_OPA_TRANSP,LV_PART_KNOB); lv_obj_clear_flag(arc,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *name=lv_label_create(tile); lv_label_set_text_fmt(name,"A%u",ch); lv_obj_set_style_text_color(name,COLORS[ch],0); lv_obj_align(name,LV_ALIGN_TOP_MID,0,14);
    lv_obj_t *value=lv_label_create(tile); lv_label_set_text(value,"0.000V"); lv_obj_set_style_text_font(value,&font_th_16,0); lv_obj_align(value,LV_ALIGN_BOTTOM_MID,0,-1);
    gauges[ch]=arc; valueLabels[ch]=value; return tile;
}
}

void ui_adc_tab(lv_obj_t *tab)
{
    lv_obj_t *card=ui_card(tab,"SMART FARM | GREENHOUSE OVERVIEW");
    statusLabel=ui_label(card,hal::adsPresent()?"Sensors online | ADS1115 0x48":"Sensor offline | check ADS1115 0x48",nullptr,lv_color_hex(0x9BE15D));
    lv_obj_t *row=ui_row(card);
    pauseButton=ui_btn(row,"PAUSE",togglePause); pauseText=lv_obj_get_child(pauseButton,0);
    ui_btn(row,"CLEAR GRAPH",clearGraph);

    card=ui_card(tab,"CLIMATE | tap a tile to use it in an automation rule");
    row=ui_row(card);
    makeClimateTile(row,"TEMP","--.- C",farm::Temperature,lv_color_hex(0xFFC857));
    makeClimateTile(row,"HUMIDITY","-- % RH",farm::Humidity,lv_color_hex(0x49E780));
    makeClimateTile(row,"AMBIENT LIGHT","-- lx",farm::Light,lv_color_hex(0x9BE15D));
    makeClimateTile(row,"BOARD LDR","-- %",farm::LDR,lv_color_hex(0x42D6B5));
    climateState=ui_label(card,"Checking SHT31 and BH1750...",nullptr,lv_color_hex(0x94B99B));

    card=ui_card(tab,"SOIL MOISTURE | capacitive probe on ADS A0");
    soilValue=ui_label(card,"-- %",&font_th_24,lv_color_hex(0x9BE15D));
    soilBar=lv_bar_create(card);lv_obj_set_width(soilBar,LV_PCT(96));lv_obj_set_height(soilBar,10);lv_bar_set_range(soilBar,0,100);lv_bar_set_value(soilBar,0,LV_ANIM_OFF);
    lv_obj_set_style_bg_color(soilBar,lv_color_hex(0x294832),LV_PART_MAIN);lv_obj_set_style_bg_color(soilBar,lv_color_hex(0x49E780),LV_PART_INDICATOR);
    soilStatus=ui_label(card,"Connect probe to ADS1115 A0",nullptr,lv_color_hex(0x94B99B));
    row=ui_row(card);ui_btn(row,"CALIBRATE DRY",soilCalDry);ui_btn(row,"CALIBRATE WET",soilCalWet);

    card=ui_card(tab,"ANALOG SENSOR TREND | A0-A3 (mV)");
    chart=lv_chart_create(card); lv_obj_set_size(chart,LV_PCT(100),118); lv_chart_set_type(chart,LV_CHART_TYPE_LINE);
    lv_chart_set_range(chart,LV_CHART_AXIS_PRIMARY_Y,0,3300); lv_chart_set_point_count(chart,HISTORY);
    lv_chart_set_div_line_count(chart,4,5); lv_obj_set_style_bg_color(chart,lv_color_hex(0x0B1B11),0);
    lv_obj_set_style_line_color(chart,lv_color_hex(0x294832),LV_PART_MAIN);
    lv_obj_set_style_size(chart,0,LV_PART_INDICATOR);
    for(uint8_t i=0;i<4;++i){series[i]=lv_chart_add_series(chart,COLORS[i],LV_CHART_AXIS_PRIMARY_Y); lv_chart_set_all_value(chart,series[i],0);}
    row=ui_row(card);
    for(uint8_t i=0;i<4;++i){lv_obj_t *legend=ui_label(row,"",nullptr,COLORS[i]);lv_label_set_text_fmt(legend,"A%u",i);lv_obj_set_style_text_color(legend,COLORS[i],0);}

    card=ui_card(tab,"LIVE SENSOR GAUGES | 0.000-3.300V"); row=ui_row(card);
    for(uint8_t i=0;i<4;++i) makeGauge(row,i);

    card=ui_card(tab,"AUTOMATION | environment / ADC + SW gate -> LED");
    lv_obj_t *ruleRow=ui_row(card);
    ui_label(ruleRow,"MONITOR");ui_btn(ruleRow,"PREV",sourcePrevious);ruleChannelText=ui_label(ruleRow,"ADC A0",nullptr,lv_color_hex(0x9BE15D));ui_btn(ruleRow,"NEXT",sourceNext);
    ruleRow=ui_row(card);ui_label(ruleRow,"DRIVE");ui_btn(ruleRow,"PREV",outputPrevious);ruleOutputText=ui_label(ruleRow,"LED0",nullptr,lv_color_hex(0x9BE15D));ui_btn(ruleRow,"NEXT",outputNext);
    lv_obj_t *thresholdRow=ui_row(card);
    ruleThresholdText=ui_label(thresholdRow,"Threshold: 1.500 V");
    ruleThreshold=lv_slider_create(card); lv_obj_set_width(ruleThreshold,LV_PCT(95)); lv_slider_set_range(ruleThreshold,0,3300); lv_slider_set_value(ruleThreshold,1500,LV_ANIM_OFF);
    lv_obj_set_style_bg_color(ruleThreshold,lv_color_hex(0x31513B),LV_PART_INDICATOR); lv_obj_set_style_bg_color(ruleThreshold,lv_color_hex(0x64D98A),LV_PART_KNOB);
    lv_obj_add_event_cb(ruleThreshold,thresholdChanged,LV_EVENT_VALUE_CHANGED,nullptr); lv_obj_add_event_cb(ruleThreshold,thresholdChanged,LV_EVENT_RELEASED,nullptr);
    ruleRow=ui_row(card); ui_label(ruleRow,"Comparator");
    ruleMode=lv_switch_create(ruleRow); lv_obj_set_size(ruleMode,48,25); lv_obj_add_event_cb(ruleMode,ruleModeChanged,LV_EVENT_VALUE_CHANGED,nullptr);
    ruleModeText=ui_label(ruleRow,"ON BELOW");
    ruleRow=ui_row(card); ui_label(ruleRow,"SW GATE");ui_btn(ruleRow,"PREV",gatePrevious);ruleGateText=ui_label(ruleRow,"NONE",nullptr,lv_color_hex(0x9BE15D));ui_btn(ruleRow,"NEXT",gateNext);
    ruleEnable=lv_switch_create(ruleRow); lv_obj_set_size(ruleEnable,48,25); lv_obj_add_event_cb(ruleEnable,saveRule,LV_EVENT_VALUE_CHANGED,nullptr);
    ui_label(ruleRow,"Automation");
    ruleStatus=ui_label(card,"RULE OFF | manual LED control",nullptr,lv_color_hex(0x95DFA9));
    farm::Rule saved=farm::rule();
    selectedSource=saved.channel;selectedOutput=saved.output;
    lv_label_set_text(ruleChannelText,SOURCE_NAMES[selectedSource]);lv_label_set_text_fmt(ruleOutputText,"LED%u",selectedOutput);
    selectedGate=saved.requireSwitch?saved.switchIndex+1:0;lv_label_set_text(ruleGateText,GATE_NAMES[selectedGate]);
    lv_slider_set_range(ruleThreshold,0,SOURCE_MAX[saved.channel]);
    lv_slider_set_value(ruleThreshold,saved.threshold,LV_ANIM_OFF);setThresholdLabel();
    if(!saved.below)lv_obj_add_state(ruleMode,LV_STATE_CHECKED);
    if(saved.enabled)lv_obj_add_state(ruleEnable,LV_STATE_CHECKED);
    lv_label_set_text_fmt(ruleModeText,"ON %s",saved.below?"BELOW":"ABOVE");
    card=ui_card(tab,"SENSOR BUS / SAFE INPUT RANGE");
    ui_label(card,"SHT31: temperature + humidity | BH1750: lux | onboard LDR\nADS A0: calibrated soil moisture; A1-A3: tank / analog sensors\nShared I2C GPIO27/22. Keep ADS inputs at or below 3.3V.");
    if(!hal::adsPresent()) lv_label_set_text(statusLabel,"Check power, shared SDA/SCL, and ADDR=GND");
    updateEnvironment(nullptr);
    lv_timer_create(animateRead,15,nullptr);
    lv_timer_create(updateEnvironment,250,nullptr);
}
