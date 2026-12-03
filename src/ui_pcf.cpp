#include "hal.h"
#include "ui.h"

namespace {
lv_obj_t *gLed[4];
lv_obj_t *gLedBtn[4];
lv_obj_t *gSwitch[4];
lv_obj_t *gSwitchLabel[4];
lv_obj_t *gStatus;
uint8_t gOutputs = 0;
uint8_t gLastInputs = 0xF0;
uint32_t gLastRead = 0;
lv_timer_t *gAnimation = nullptr;
uint8_t gAnimStep = 0;

void paintLed(uint8_t i)
{
    const bool on = (gOutputs & (1U << i)) != 0; // gOutputs stores logical ON state
    lv_obj_set_style_bg_color(gLed[i], on ? lv_color_hex(0x38E6A5) : lv_color_hex(0x263447), 0);
    lv_obj_set_style_shadow_color(gLed[i], lv_color_hex(0x38E6A5), 0);
    lv_obj_set_style_shadow_width(gLed[i], on ? 18 : 0, 0);
    lv_obj_set_style_text_color(lv_obj_get_child(gLedBtn[i], 1), on ? lv_color_hex(0x38E6A5) : lv_color_hex(0x91A4B8), 0);
}

void applyOutputs()
{
    if (!hal::pcfWrite(static_cast<uint8_t>((~gOutputs) & 0x0F))) {
        lv_label_set_text(gStatus, "I2C write error");
        return;
    }
    for (uint8_t i = 0; i < 4; ++i) paintLed(i);
}

void ledEvent(lv_event_t *e)
{
    const uint8_t i = static_cast<uint8_t>(reinterpret_cast<uintptr_t>(lv_event_get_user_data(e)));
    gOutputs ^= 1U << i;
    applyOutputs();
    hal::soundTone((uint16_t)(880 + i * 180), 45);
}

void allEvent(lv_event_t *e)
{
    const bool turnOn = reinterpret_cast<uintptr_t>(lv_event_get_user_data(e)) != 0;
    gOutputs = turnOn ? 0x0F : 0;
    applyOutputs();
    hal::soundPlay(turnOn ? hal::Melody::Success : hal::Melody::Scale);
}

void animationTick(lv_timer_t *timer)
{
    if (gAnimStep >= 8) {
        gOutputs = 0;
        applyOutputs();
        lv_timer_del(timer);
        gAnimation = nullptr;
        return;
    }
    const uint8_t led = gAnimStep < 4 ? gAnimStep : 7 - gAnimStep;
    gOutputs = 1U << led;
    applyOutputs();
    hal::soundTone(static_cast<uint16_t>(880 + led * 150), 30);
    ++gAnimStep;
}

void patternEvent(lv_event_t *)
{
    if (gAnimation != nullptr) {
        lv_timer_del(gAnimation);
        gAnimation = nullptr;
        gOutputs = 0;
        applyOutputs();
        return;
    }
    gAnimStep = 0;
    animationTick(nullptr);
    gAnimation = lv_timer_create(animationTick, 260, nullptr);
}

void refresh(lv_timer_t *)
{
    const uint32_t now = millis();
    if (!hal::pcfPresent()) {
        if (now - gLastRead >= 1000) {
            gLastRead = now;
            lv_label_set_text(gStatus, "ไม่พบ PCF8574 ที่ 0x20 | ตรวจ SDA/SCL และ A0-A2");
        }
        return;
    }
    uint8_t value;
    if (now - gLastRead < 100 || !hal::pcfRead(value)) return;
    gLastRead = now;
    const uint8_t inputs = (value >> 4) & 0x0F;
    lv_label_set_text_fmt(gStatus, "PCF8574 | 0x20 | I2C OK    %u ms", static_cast<unsigned>(now));
    for (uint8_t i = 0; i < 4; ++i) {
        const bool pressed = (inputs & (1U << i)) == 0; // pull-up, active LOW
        if (pressed != ((gLastInputs & (1U << i)) == 0)) {
            lv_obj_set_style_bg_color(gSwitch[i], pressed ? lv_color_hex(0xFFB84D) : lv_color_hex(0x25344A), 0);
            lv_obj_set_style_shadow_width(gSwitch[i], pressed ? 12 : 0, 0);
            lv_label_set_text_fmt(gSwitchLabel[i], "P%u\n%s", i + 4, pressed ? "PRESSED" : "READY");
            if (pressed) hal::soundTone(1040 + i * 90, 35);
        }
    }
    gLastInputs = inputs;
}

lv_obj_t *makeLed(lv_obj_t *parent, uint8_t i)
{
    lv_obj_t *btn = lv_btn_create(parent);
    lv_obj_set_size(btn, 65, 68);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x142236), 0);
    lv_obj_set_style_border_color(btn, lv_color_hex(0x30445C), 0);
    lv_obj_set_style_border_width(btn, 1, 0);
    lv_obj_set_style_radius(btn, 12, 0);
    lv_obj_add_event_cb(btn, ledEvent, LV_EVENT_CLICKED, reinterpret_cast<void *>(static_cast<uintptr_t>(i)));
    lv_obj_t *dot = lv_obj_create(btn);
    lv_obj_remove_style_all(dot);
    lv_obj_set_size(dot, 20, 20);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
    // Keep the decorative indicator from intercepting taps intended for its parent button.
    lv_obj_clear_flag(dot, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align(dot, LV_ALIGN_TOP_MID, 0, 5);
    lv_obj_t *label = lv_label_create(btn);
    lv_label_set_text_fmt(label, "LED%u", i);
    lv_obj_clear_flag(label, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align(label, LV_ALIGN_BOTTOM_MID, 0, -2);
    gLed[i] = dot;
    gLedBtn[i] = btn;
    paintLed(i);
    return btn;
}
}

void ui_pcf_tab(lv_obj_t *tab)
{
    lv_obj_t *card = ui_card(tab, "PCF8574 | I2C 0x20");
    lv_obj_set_style_bg_color(card, lv_color_hex(0x101B2B), 0);
    lv_obj_t *desc = ui_label(card, "4 LED Isink | 4 Switch Pull-up 10k | Active Low", nullptr, lv_color_hex(0xAFC2D8));
    lv_obj_set_width(desc, LV_PCT(100));
    gStatus = ui_label(card, "กำลังตรวจหา PCF8574...", nullptr, lv_palette_main(LV_PALETTE_CYAN));

    card = ui_card(tab, "OUTPUT  P0-P3  /  แตะเพื่อสลับ LED");
    lv_obj_t *row = ui_row(card);
    for (uint8_t i = 0; i < 4; ++i) makeLed(row, i);
    row = ui_row(card);
    ui_btn(row, "เปิดทั้งหมด", allEvent, reinterpret_cast<void *>(1));
    ui_btn(row, "ปิดทั้งหมด", allEvent, nullptr);
    ui_btn(row, "เล่น Animation", patternEvent, nullptr);

    card = ui_card(tab, "INPUT  P4-P7  /  LOW = PRESSED");
    row = ui_row(card);
    for (uint8_t i = 0; i < 4; ++i) {
        lv_obj_t *item = lv_obj_create(row);
        lv_obj_remove_style_all(item);
        lv_obj_set_size(item, 65, 50);
        lv_obj_set_style_radius(item, 10, 0);
        lv_obj_set_style_bg_color(item, lv_color_hex(0x25344A), 0);
        lv_obj_set_style_bg_opa(item, LV_OPA_COVER, 0);
        lv_obj_set_style_shadow_color(item, lv_color_hex(0xFFB84D), 0);
        lv_obj_t *label = ui_label(item, "", nullptr, lv_color_white());
        lv_label_set_text_fmt(label, "P%u\nREADY", i + 4);
        lv_obj_center(label);
        gSwitch[i] = item;
        gSwitchLabel[i] = label;
    }

    card = ui_card(tab, "การต่อวงจร");
    lv_obj_t *note = ui_label(card, "ตั้ง A0-A2 = GND  |  Address 0x20\nP0-P3: LED anode ไป VCC ผ่าน R, cathode ไป pin (LOW = ติด)\nP4-P7: สวิตช์ต่อ GND, pull-up 10k ไป VCC (LOW = กด)\nSDA = GPIO27   SCL = GPIO22   |   ใช้สัญญาณ 3.3V", nullptr, lv_color_hex(0xB9C8D8));
    lv_obj_set_width(note, LV_PCT(100));
    lv_timer_create(refresh, 40, nullptr);
}
