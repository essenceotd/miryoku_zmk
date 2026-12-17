#include <stdio.h>

#include <zephyr/kernel.h>
#include <lvgl.h>

#include <zmk/display.h>
#include <zmk/event_manager.h>
#include <zmk/battery.h>
#include <zmk/events/battery_state_changed.h>
#include <zmk/events/split_peripheral_status_changed.h>
#include <zmk/split/bluetooth/peripheral.h>

#if LVGL_VERSION_MAJOR >= 9
LV_IMAGE_DECLARE(toucan128);
#define toucan_image_create lv_image_create
#define toucan_image_set_src lv_image_set_src
#else
LV_IMG_DECLARE(toucan128);
#define toucan_image_create lv_img_create
#define toucan_image_set_src lv_img_set_src
#endif

/*
 * Left half screen: the toucan floats slowly up and down, with a status line
 * underneath showing this half's link to the dongle, its battery and a bolt
 * while it charges.
 *
 * The motion also keeps the image from burning in. The display is a Sharp
 * memory LCD whose VCOM is never inverted (Zephyr's ls0xx driver only does
 * that through an EXTCOMIN pin this board doesn't declare), so a picture that
 * never changes slowly gets retained.
 *
 * The bob is slow, so the panel is only rewritten every half second or so.
 */

#ifndef TOUCAN_PET_BOB_PX
#define TOUCAN_PET_BOB_PX 3 /* pixels above and below the resting point */
#endif

#ifndef TOUCAN_PET_BOB_HALF_PERIOD_MS
#define TOUCAN_PET_BOB_HALF_PERIOD_MS 3000 /* time to float from top to bottom */
#endif

#define TOUCAN_Y_OFS -8 /* lift the toucan to make room for the status line */

#if defined(CONFIG_LV_FONT_MONTSERRAT_12) && CONFIG_LV_FONT_MONTSERRAT_12
#define STATUS_FONT (&lv_font_montserrat_12)
#else
#define STATUS_FONT LV_FONT_DEFAULT
#endif

#if IS_ENABLED(CONFIG_ZMK_BATTERY_CHARGE_STATUS)
#define HAS_CHARGE_STATE 1
#else
#define HAS_CHARGE_STATE 0
#endif

static lv_obj_t *status_label;

static uint8_t battery_level;
static bool battery_charging;
static bool link_connected;

/* ---- status line ---- */

static const char *battery_symbol(uint8_t level) {
    if (level > 80) {
        return LV_SYMBOL_BATTERY_FULL;
    } else if (level > 55) {
        return LV_SYMBOL_BATTERY_3;
    } else if (level > 30) {
        return LV_SYMBOL_BATTERY_2;
    } else if (level > 10) {
        return LV_SYMBOL_BATTERY_1;
    }
    return LV_SYMBOL_BATTERY_EMPTY;
}

static void refresh_status_label(void) {
    char text[48];

    if (!status_label) {
        return;
    }
    snprintf(text, sizeof(text), "%s%s   %s %u%%%s", LV_SYMBOL_BLUETOOTH,
             link_connected ? "" : " " LV_SYMBOL_CLOSE, battery_symbol(battery_level),
             battery_level, battery_charging ? " " LV_SYMBOL_CHARGE : "");
    lv_label_set_text(status_label, text);
}

/* ---- battery ---- */

struct pet_battery_state {
    uint8_t level;
    bool charging;
};

static void pet_battery_update_cb(struct pet_battery_state state) {
    battery_level = state.level;
    battery_charging = state.charging;
    refresh_status_label();
}

static struct pet_battery_state pet_battery_get_state(const zmk_event_t *eh) {
    const struct zmk_battery_state_changed *ev = eh ? as_zmk_battery_state_changed(eh) : NULL;
    struct pet_battery_state state = {
        .level = ev ? ev->state_of_charge : zmk_battery_state_of_charge(),
    };
#if HAS_CHARGE_STATE
    enum zmk_battery_charge_state charge = ev ? ev->charge_state : zmk_battery_charge_state();
    state.charging = charge == ZMK_BATTERY_CHARGE_STATE_CHARGING;
#endif
    return state;
}

ZMK_DISPLAY_WIDGET_LISTENER(pet_battery, struct pet_battery_state, pet_battery_update_cb,
                            pet_battery_get_state)
ZMK_SUBSCRIPTION(pet_battery, zmk_battery_state_changed);

/* ---- link to the dongle ---- */

static void pet_link_update_cb(bool connected) {
    link_connected = connected;
    refresh_status_label();
}

static bool pet_link_get_state(const zmk_event_t *eh) {
    const struct zmk_split_peripheral_status_changed *ev =
        eh ? as_zmk_split_peripheral_status_changed(eh) : NULL;
    return ev ? ev->connected : zmk_split_bt_peripheral_is_connected();
}

ZMK_DISPLAY_WIDGET_LISTENER(pet_link, bool, pet_link_update_cb, pet_link_get_state)
ZMK_SUBSCRIPTION(pet_link, zmk_split_peripheral_status_changed);

/* ---- toucan ---- */

static void bob_anim_cb(void *var, int32_t value) {
    lv_obj_align((lv_obj_t *)var, LV_ALIGN_CENTER, 0, TOUCAN_Y_OFS + value);
}

static void start_bob(lv_obj_t *img) {
    lv_anim_t anim;
    lv_anim_init(&anim);
    lv_anim_set_var(&anim, img);
    lv_anim_set_values(&anim, -TOUCAN_PET_BOB_PX, TOUCAN_PET_BOB_PX);
    lv_anim_set_time(&anim, TOUCAN_PET_BOB_HALF_PERIOD_MS);
    lv_anim_set_playback_time(&anim, TOUCAN_PET_BOB_HALF_PERIOD_MS);
    lv_anim_set_repeat_count(&anim, LV_ANIM_REPEAT_INFINITE);
    lv_anim_set_path_cb(&anim, lv_anim_path_ease_in_out);
    lv_anim_set_exec_cb(&anim, bob_anim_cb);
    lv_anim_start(&anim);
}

void setup_status_screen(lv_obj_t *screen) {
    lv_obj_t *img = toucan_image_create(screen);
    toucan_image_set_src(img, &toucan128);
    lv_obj_align(img, LV_ALIGN_CENTER, 0, TOUCAN_Y_OFS - TOUCAN_PET_BOB_PX);
    start_bob(img);

    status_label = lv_label_create(screen);
    lv_obj_set_style_text_font(status_label, STATUS_FONT, LV_PART_MAIN);
    lv_obj_align(status_label, LV_ALIGN_BOTTOM_MID, 0, -3);
    lv_label_set_text(status_label, "");

    pet_battery_init();
    pet_link_init();
}

lv_obj_t *zmk_display_status_screen() {
    lv_obj_t *screen = lv_obj_create(NULL);
    setup_status_screen(screen);
    return screen;
}
