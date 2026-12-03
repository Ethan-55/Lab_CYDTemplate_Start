#include <esp_chip_info.h>

#include "app_config.h"
#include "hal.h"
#include "ui.h"

namespace {
lv_obj_t *liveLabel;
void updateLive(lv_timer_t *)
{
    const uint32_t s=millis()/1000;
    lv_label_set_text_fmt(liveLabel,"Uptime %lu:%02lu:%02lu\nHeap %u KB (min %u KB)\nLDR raw %d | Backlight %d%% | Sound %s",
        static_cast<unsigned long>(s/3600),static_cast<unsigned long>((s/60)%60),static_cast<unsigned long>(s%60),
        static_cast<unsigned>(ESP.getFreeHeap()/1024),static_cast<unsigned>(ESP.getMinFreeHeap()/1024),hal::ldrRaw(),hal::backlight(),hal::VOLUME_NAMES[hal::soundVolume()]);
}
void buildInfo(lv_obj_t *page)
{
    lv_obj_t *card=ui_card(page,"DEVICE");
    esp_chip_info_t chip; esp_chip_info(&chip); char buf[220];
    snprintf(buf,sizeof(buf),"%s %s\n%s rev %d | %d cores | %lu MHz\nFlash %u MB | App %u KB\nDisplay %s | LVGL %d.%d.%d\nReset: %s",
        app::APP_NAME,app::FW_VERSION,ESP.getChipModel(),chip.revision,chip.cores,static_cast<unsigned long>(ESP.getCpuFreqMHz()),
        static_cast<unsigned>(ESP.getFlashChipSize()/(1024*1024)),static_cast<unsigned>(ESP.getSketchSize()/1024),hal::displayDriverName(),
        LVGL_VERSION_MAJOR,LVGL_VERSION_MINOR,LVGL_VERSION_PATCH,hal::resetReasonText());
    ui_label(card,buf);
    card=ui_card(page,"LIVE STATUS"); liveLabel=ui_label(card,""); updateLive(nullptr);
    card=ui_card(page,"SERIAL / RECOVERY");
    ui_label(card,"115200 baud: h help, i status, c calibrate, d display, r reset display, l LED test, s sound test\nHold BOOT for 1 second to restore display defaults.");
    lv_timer_create(updateLive,1000,nullptr);
}
}

void ui_system_tab(lv_obj_t *tab)
{
    lv_obj_t *sub=lv_tabview_create(tab,LV_DIR_TOP,28);
    lv_obj_set_size(sub,LV_PCT(100),180);
    lv_obj_set_style_bg_opa(sub,LV_OPA_TRANSP,0);
    lv_obj_t *buttons=lv_tabview_get_tab_btns(sub);
    lv_obj_set_style_text_font(buttons,&font_th_16,0);
    lv_obj_set_style_pad_all(buttons,0,0);
    struct SettingTab { const char *name; void (*build)(lv_obj_t *); };
    const SettingTab settings[]={{"DISPLAY",ui_display_tab},{"TOUCH",ui_touch_tab},{"RGB",ui_led_tab},{"SOUND",ui_sound_tab},{"INFO",buildInfo}};
    for(const SettingTab &setting:settings){
        lv_obj_t *page=lv_tabview_add_tab(sub,setting.name);
        lv_obj_set_style_pad_all(page,4,0); lv_obj_set_style_pad_row(page,5,0);
        lv_obj_set_flex_flow(page,LV_FLEX_FLOW_COLUMN); lv_obj_set_scrollbar_mode(page,LV_SCROLLBAR_MODE_ACTIVE);
        setting.build(page);
    }
}
