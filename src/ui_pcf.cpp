#include "hal.h"
#include "ui.h"
#include "farm_control.h"

namespace {
lv_obj_t *statusLabel;
lv_obj_t *ledDot[4];
lv_obj_t *switchStatus[4];
void renderLeds()
{
    static uint8_t lastRendered=0xFF;
    const uint8_t logicalOn=farm::outputs();
    if(lastRendered==logicalOn)return;
    lastRendered=logicalOn;
    for (uint8_t i=0; i<4; ++i) {
        const bool on = (logicalOn & (1U<<i)) != 0;
        lv_obj_set_style_bg_color(ledDot[i], on ? lv_color_hex(0x49E780) : lv_color_hex(0x20352B), 0);
        lv_obj_set_style_shadow_width(ledDot[i], on ? 14 : 0, 0);
    }
}
void ledEvent(lv_event_t *e)
{
    const uint8_t i = static_cast<uint8_t>(reinterpret_cast<uintptr_t>(lv_event_get_user_data(e)));
    farm::setOutput(i,(farm::outputs()&(1U<<i))==0); renderLeds(); hal::soundTone(900 + i*160, 40);
}
void allOn(lv_event_t *) { for(uint8_t i=0;i<4;++i)farm::setOutput(i,true); renderLeds(); hal::soundPlay(hal::Melody::Success); }
void allOff(lv_event_t *) { for(uint8_t i=0;i<4;++i)farm::setOutput(i,false); renderLeds(); hal::soundTone(500,100); }
void poll(lv_timer_t *)
{
    renderLeds();
    if (!hal::pcfPresent()) { lv_label_set_text(statusLabel,"PCF8574 not found at 0x20"); return; }
    uint8_t value;
    if (!hal::pcfRead(value)) { lv_label_set_text(statusLabel,"I2C read error"); return; }
    const uint8_t pressed=static_cast<uint8_t>((~(value>>4))&0x0F);
    farm::setSwitchesPressed(pressed);
    for(uint8_t i=0;i<4;++i){
        lv_obj_set_style_bg_color(switchStatus[i],(pressed&(1U<<i))?lv_color_hex(0x8BC34A):lv_color_hex(0x20352B),0);
        lv_obj_set_style_shadow_width(switchStatus[i],(pressed&(1U<<i))?12:0,0);
        lv_label_set_text_fmt(lv_obj_get_child(switchStatus[i],0),"P%u\n%s",i+4,(pressed&(1U<<i))?"LOW":"READY");
    }
    lv_label_set_text_fmt(statusLabel,"PCF8574 0x20 | input 0x%02X", value >> 4);
}
}

void ui_pcf_tab(lv_obj_t *tab)
{
    lv_obj_t *card=ui_card(tab,"PCF8574 | I2C address 0x20");
    statusLabel=ui_label(card,"Checking I2C...",nullptr,lv_palette_main(LV_PALETTE_CYAN));
    card=ui_card(tab,"LED outputs P0-P3 | Isink active LOW");
    lv_obj_t *row=ui_row(card);
    for(uint8_t i=0;i<4;++i){
        lv_obj_t *b=lv_btn_create(row); lv_obj_set_size(b,62,62);
        lv_obj_add_event_cb(b,ledEvent,LV_EVENT_CLICKED,reinterpret_cast<void *>(static_cast<uintptr_t>(i)));
        ledDot[i]=lv_obj_create(b); lv_obj_remove_style_all(ledDot[i]); lv_obj_set_size(ledDot[i],20,20);
        lv_obj_set_style_radius(ledDot[i],LV_RADIUS_CIRCLE,0); lv_obj_set_style_bg_opa(ledDot[i],LV_OPA_COVER,0);
        lv_obj_clear_flag(ledDot[i],LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE); lv_obj_align(ledDot[i],LV_ALIGN_TOP_MID,0,2);
        lv_obj_t *l=lv_label_create(b); lv_label_set_text_fmt(l,"LED%u",i); lv_obj_align(l,LV_ALIGN_BOTTOM_MID,0,-1);
        lv_obj_clear_flag(l,LV_OBJ_FLAG_CLICKABLE);
    }
    row=ui_row(card); ui_btn(row,"All ON",allOn); ui_btn(row,"All OFF",allOff);
    card=ui_card(tab,"Switch inputs P4-P7 | Active LOW");
    row=ui_row(card);
    for(uint8_t i=0;i<4;++i){switchStatus[i]=lv_obj_create(row);lv_obj_set_size(switchStatus[i],62,42);lv_obj_set_style_radius(switchStatus[i],9,0);lv_obj_set_style_bg_opa(switchStatus[i],LV_OPA_COVER,0);lv_obj_set_style_bg_color(switchStatus[i],lv_color_hex(0x20352B),0);lv_obj_set_style_shadow_color(switchStatus[i],lv_color_hex(0x8BC34A),0);lv_obj_t *l=lv_label_create(switchStatus[i]);lv_label_set_text_fmt(l,"P%u\nREADY",i+4);lv_obj_center(l);}
    ui_label(card,"A0-A2 = GND. Switches connect P4-P7 to GND.\n10k pull-up to 3.3V. SDA=GPIO27, SCL=GPIO22.");
    lv_timer_create(poll,150,nullptr);
}
