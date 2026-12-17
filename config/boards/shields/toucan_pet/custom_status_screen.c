#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/drivers/spi.h>
#include <lvgl.h>

#include <zmk/display.h>

#if LVGL_VERSION_MAJOR >= 9
LV_IMAGE_DECLARE(toucan128);
typedef lv_image_dsc_t toucan_image_dsc_t;
#define toucan_image_create lv_image_create
#define toucan_image_set_src lv_image_set_src
#else
LV_IMG_DECLARE(toucan128);
typedef lv_img_dsc_t toucan_image_dsc_t;
#define toucan_image_create lv_img_create
#define toucan_image_set_src lv_img_set_src
#endif

/*
 * Burn-in protection for the nice!view (Sharp memory LCD).
 *
 * A memory LCD needs its common electrode (VCOM) inverted regularly, or a DC
 * bias builds up and a static picture is retained ("burn-in"). Zephyr's ls0xx
 * driver only does that through an EXTCOMIN pin, which the nice!view does not
 * declare, and the screen here is a single static image that is never redrawn.
 *
 * Two things counter that:
 *  - VCOM is toggled in software about once a second with the panel's
 *    "display mode" command (no pixel data). Panels wired for software VCOM
 *    use it; panels wired for EXTCOMIN ignore it.
 *  - Every TOUCAN_PET_SHIFT_INTERVAL_S the image alternates between normal
 *    and inverted and moves by a couple of pixels, so no pixel holds the same
 *    state for hours and an existing ghost gets driven the other way.
 */

#ifndef TOUCAN_PET_VCOM_INTERVAL_MS
#define TOUCAN_PET_VCOM_INTERVAL_MS 1000
#endif

#ifndef TOUCAN_PET_SHIFT_INTERVAL_S
#define TOUCAN_PET_SHIFT_INTERVAL_S (10 * 60)
#endif

#define LS0XX_BIT_VCOM 0x02

#define TOUCAN_PALETTE_BYTES 8 /* two 4-byte palette entries before the pixels */

static const struct spi_dt_spec display_bus =
    SPI_DT_SPEC_GET(DT_CHOSEN(zephyr_display),
                    SPI_OP_MODE_MASTER | SPI_WORD_SET(8) | SPI_TRANSFER_LSB | SPI_CS_ACTIVE_HIGH,
                    0);

static const int8_t shift_offsets[][2] = {{0, 0}, {2, 2}, {-2, 2}, {-2, -2}, {2, -2}};

static lv_obj_t *toucan_img;
static lv_obj_t *toucan_screen;
static lv_color_t screen_bg_normal;
static lv_color_t screen_bg_inverted;

static uint8_t inverted_map[2056];
static toucan_image_dsc_t toucan_inverted;

static struct k_work_delayable vcom_work;
static struct k_work_delayable shift_work;
static bool vcom_state;
static uint32_t shift_step;

static void vcom_work_cb(struct k_work *work) {
    uint8_t cmd[2] = {vcom_state ? LS0XX_BIT_VCOM : 0x00, 0x00};
    const struct spi_buf buf = {.buf = cmd, .len = sizeof(cmd)};
    const struct spi_buf_set set = {.buffers = &buf, .count = 1};

    vcom_state = !vcom_state;
    spi_write_dt(&display_bus, &set);

    k_work_schedule_for_queue(zmk_display_work_q(), &vcom_work,
                              K_MSEC(TOUCAN_PET_VCOM_INTERVAL_MS));
}

static void apply_shift_step(uint32_t step) {
    bool invert = step % 2;
    const int8_t *ofs = shift_offsets[(step / 2) % ARRAY_SIZE(shift_offsets)];

    toucan_image_set_src(toucan_img, invert ? (const void *)&toucan_inverted : &toucan128);
    lv_obj_set_style_bg_color(toucan_screen, invert ? screen_bg_inverted : screen_bg_normal,
                              LV_PART_MAIN);
    lv_obj_align(toucan_img, LV_ALIGN_CENTER, ofs[0], ofs[1]);
}

static void shift_work_cb(struct k_work *work) {
    apply_shift_step(++shift_step);
    k_work_schedule_for_queue(zmk_display_work_q(), &shift_work,
                              K_SECONDS(TOUCAN_PET_SHIFT_INTERVAL_S));
}

static void init_inverted_image(void) {
    BUILD_ASSERT(sizeof(inverted_map) >= TOUCAN_PALETTE_BYTES, "image buffer too small");
    size_t len = MIN(sizeof(inverted_map), toucan128.data_size);

    memcpy(inverted_map, toucan128.data, len);
    /* Swap the two palette entries: index 0 takes index 1's colour and back. */
    for (int i = 0; i < 4; i++) {
        uint8_t tmp = inverted_map[i];
        inverted_map[i] = inverted_map[4 + i];
        inverted_map[4 + i] = tmp;
    }

    toucan_inverted = toucan128;
    toucan_inverted.data = inverted_map;
    toucan_inverted.data_size = len;
}

void setup_status_screen(lv_obj_t *screen) {
    toucan_screen = screen;
    toucan_img = toucan_image_create(screen);
    toucan_image_set_src(toucan_img, &toucan128);
    lv_obj_center(toucan_img);

    screen_bg_normal = lv_obj_get_style_bg_color(screen, LV_PART_MAIN);
    screen_bg_inverted =
        lv_color_brightness(screen_bg_normal) > 127 ? lv_color_black() : lv_color_white();
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, LV_PART_MAIN);

    init_inverted_image();

    k_work_init_delayable(&vcom_work, vcom_work_cb);
    k_work_init_delayable(&shift_work, shift_work_cb);
    if (spi_is_ready_dt(&display_bus)) {
        k_work_schedule_for_queue(zmk_display_work_q(), &vcom_work,
                                  K_MSEC(TOUCAN_PET_VCOM_INTERVAL_MS));
    }
    k_work_schedule_for_queue(zmk_display_work_q(), &shift_work,
                              K_SECONDS(TOUCAN_PET_SHIFT_INTERVAL_S));
}

lv_obj_t *zmk_display_status_screen() {
    lv_obj_t *screen = lv_obj_create(NULL);
    setup_status_screen(screen);
    return screen;
}
