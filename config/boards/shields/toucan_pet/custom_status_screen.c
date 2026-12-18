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

void setup_status_screen(lv_obj_t *screen) {
    lv_obj_t *img = toucan_image_create(screen);
    toucan_image_set_src(img, &toucan128);
    lv_obj_center(img);
}

lv_obj_t *zmk_display_status_screen() {
    lv_obj_t *screen = lv_obj_create(NULL);
    setup_status_screen(screen);
    return screen;
}
