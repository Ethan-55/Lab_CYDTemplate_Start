#include "hal.h"
#include "ui.h"

namespace {
constexpr uint16_t HISTORY=60;
const lv_color_t COLORS[4]={lv_color_hex(0x35D9FF),lv_color_hex(0x42E6A0),lv_color_hex(0xFFB84D),lv_color_hex(0xC38BFF)};
lv_obj_t *chart,*statusLabel,*pauseButton,*pauseText;
lv_obj_t *gauges[4],*valueLabels[4];
lv_chart_series_t *series[4];
bool paused=false, converting=false;
uint8_t channel=0;
uint32_t startedAt=0;
uint16_t millivolts[4]={};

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
    lv_obj_set_style_bg_color(pauseButton,paused?lv_color_hex(0xB56A30):lv_color_hex(0x176C78),0);
    lv_label_set_text(statusLabel,paused?"Acquisition paused":"Live acquisition | 4 channels");
    hal::soundTone(paused?520:1180,55);
}
void clearGraph(lv_event_t *)
{
    for(uint8_t c=0;c<4;++c){lv_chart_set_all_value(chart,series[c],0); millivolts[c]=0; setGauge(c,0);}
    lv_chart_refresh(chart); hal::soundTone(760,50);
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
    millivolts[channel]=static_cast<uint16_t>(mv);
    lv_chart_set_next_value(chart,series[channel],static_cast<lv_coord_t>(mv));
    setGauge(channel,static_cast<uint16_t>(mv));
    channel=(channel+1)&3; converting=false;
    lv_label_set_text_fmt(statusLabel,"ADS1115 0x48 | live | A%u sampled",(channel+3)&3);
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
    lv_obj_t *card=ui_card(tab,"ADS1115 | 4-channel analog monitor");
    statusLabel=ui_label(card,hal::adsPresent()?"ADS1115 0x48 | live":"ADS1115 not found at 0x48",nullptr,lv_palette_main(LV_PALETTE_CYAN));
    lv_obj_t *row=ui_row(card);
    pauseButton=ui_btn(row,"PAUSE",togglePause); pauseText=lv_obj_get_child(pauseButton,0);
    ui_btn(row,"CLEAR GRAPH",clearGraph);

    card=ui_card(tab,"LIVE TREND | A0-A3 (mV)");
    chart=lv_chart_create(card); lv_obj_set_size(chart,LV_PCT(100),118); lv_chart_set_type(chart,LV_CHART_TYPE_LINE);
    lv_chart_set_range(chart,LV_CHART_AXIS_PRIMARY_Y,0,3300); lv_chart_set_point_count(chart,HISTORY);
    lv_chart_set_div_line_count(chart,4,5); lv_obj_set_style_bg_color(chart,lv_color_hex(0x0B1421),0);
    lv_obj_set_style_line_color(chart,lv_color_hex(0x34465B),LV_PART_MAIN);
    lv_obj_set_style_size(chart,0,LV_PART_INDICATOR);
    for(uint8_t i=0;i<4;++i){series[i]=lv_chart_add_series(chart,COLORS[i],LV_CHART_AXIS_PRIMARY_Y); lv_chart_set_all_value(chart,series[i],0);}

    card=ui_card(tab,"CHANNEL GAUGES | 0.000-3.300V"); row=ui_row(card);
    for(uint8_t i=0;i<4;++i) makeGauge(row,i);
    card=ui_card(tab,"Wiring");
    ui_label(card,"ADDR to GND = 0x48 | VDD=3.3V | A0-A3 max 3.3V\nSDA=GPIO27 | SCL=GPIO22 | graph in mV, gauges in V");
    if(!hal::adsPresent()) lv_label_set_text(statusLabel,"Check power, shared SDA/SCL, and ADDR=GND");
    lv_timer_create(animateRead,15,nullptr);
}
