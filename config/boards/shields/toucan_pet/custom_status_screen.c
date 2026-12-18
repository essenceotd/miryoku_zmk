#include <zephyr/kernel.h>
#include <lvgl.h>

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
 * Left half screen: the toucan floats slowly up and down.
 *
 * The motion also keeps the image from burning in. The display is a Sharp
 * memory LCD whose VCOM is never inverted (Zephyr's ls0xx driver only does
 * that through an EXTCOMIN pin this board doesn't declare), so a picture that
 * never changes slowly gets retained.
 *
 * The bob is slow, so the panel is only rewritten every half second or so.
 */

#ifndef TOUCAN_PET_BOB_PX
#define TOUCAN_PET_BOB_PX 3 /* pixels above and below centre */
#endif

#ifndef TOUCAN_PET_BOB_HALF_PERIOD_MS
#define TOUCAN_PET_BOB_HALF_PERIOD_MS 3000 /* time to float from top to bottom */
#endif

#define TOUCAN_Y_OFS 0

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
}

lv_obj_t *zmk_display_status_screen() {
    lv_obj_t *screen = lv_obj_create(NULL);
    setup_status_screen(screen);
    return screen;
}
