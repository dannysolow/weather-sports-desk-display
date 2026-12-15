/* Renders every screen to PNG: render_screens <out_dir> */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#include "lvgl.h"
#include "src/libs/lodepng/lodepng.h"
#include "fmt.h"
#include "pages.h"
#include "ui.h"

#define W 800
#define H 480

static uint16_t s_fb[W * H];
static uint32_t s_tick;

static uint32_t tick_cb(void) { return s_tick; }

static void flush_cb(lv_display_t *d, const lv_area_t *a, uint8_t *px)
{
    /* Direct mode: px is the full-screen buffer, already in place. */
    (void)a; (void)px;
    lv_display_flush_ready(d);
}

static void save_png(const char *dir, const char *name)
{
    static uint8_t rgb[W * H * 3];
    for (int i = 0; i < W * H; i++) {
        uint16_t c = s_fb[i];
        uint8_t r = (c >> 11) & 0x1F, g = (c >> 5) & 0x3F, b = c & 0x1F;
        rgb[i * 3 + 0] = (uint8_t)((r << 3) | (r >> 2));
        rgb[i * 3 + 1] = (uint8_t)((g << 2) | (g >> 4));
        rgb[i * 3 + 2] = (uint8_t)((b << 3) | (b >> 2));
    }
    char path[512];
    snprintf(path, sizeof path, "%s/%s.png", dir, name);
    unsigned char *png = NULL;
    size_t png_size = 0;
    unsigned err = lodepng_encode24(&png, &png_size, rgb, W, H);
    FILE *f = err ? NULL : fopen(path, "wb");
    if (!f || fwrite(png, 1, png_size, f) != png_size) {
        fprintf(stderr, "png %s: %s\n", path, err ? lodepng_error_text(err) : "write failed");
        exit(1);
    }
    fclose(f);
    lv_free(png);
    printf("wrote %s\n", path);
}

static void render(lv_display_t *disp, const char *dir, const char *name)
{
    /* Let layouts and any animations settle. */
    for (int i = 0; i < 20; i++) {
        s_tick += 50;
        lv_timer_handler();
    }
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(disp);
    save_png(dir, name);
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : "out";
    mkdir(dir, 0755);
    setenv("TZ", "EST5EDT,M3.2.0,M11.1.0", 1);
    tzset();

    lv_init();
    lv_tick_set_cb(tick_cb);
    lv_display_t *disp = lv_display_create(W, H);
    lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(disp, s_fb, NULL, sizeof s_fb, LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(disp, flush_cb);

    ui_init(NULL);

    /* Every rotating screen (placeholders until their milestones), plus a paused one. */
    {
        const time_t now = 1796773620; /* Tue Dec 8, 6:47 PM EST */
        char clock[16], date[48], d[24];
        fmt_clock(now, clock, sizeof clock);
        fmt_date(now, d, sizeof d);
        snprintf(date, sizeof date, "%s \xC2\xB7 Eastern", d);
        for (int i = 0; i < k_n_pages; i++) {
            const page_def_t *p = &k_pages[i];
            ui_show_placeholder(p->title, p->sub, p->body, clock, date,
                                (ui_pager_t){ .page = i, .pages = k_n_pages, .paused = i == 2 });
            char name[32];
            snprintf(name, sizeof name, "page%d", i + 1);
            render(disp, dir, name);
        }
    }

    ui_show_no_wifi("Ellicott City", "6:47 PM", "HomeNetwork", "");
    render(disp, dir, "no_wifi");

    ui_show_setup("WIFI:T:WPA;S:Display-Setup-4F2A;P:kite-7342;;", "Display-Setup-4F2A", "kite-7342",
                  "http://192.168.4.1");
    ui_setup_info("v0.1.0 \xC2\xB7 up 2d 03:14 (power on)\n123 KB free, low 98 KB");
    render(disp, dir, "setup");
    ui_setup_status("Checking HomeNetwork\xE2\x80\xA6");
    render(disp, dir, "setup_checking");
    ui_setup_status("");

    ui_show_message("Getting ready", "Connected to HomeNetwork. Setting the clock\xE2\x80\xA6");
    render(disp, dir, "message_first_boot");
    return 0;
}
