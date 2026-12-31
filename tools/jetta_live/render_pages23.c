/* Native, QEMU-free capture of the 7 companion views (sport/status/home/menu/
 * more/vehicle/audio) with sample VMF state, to inspect their look on the Mac.
 * Build with the companion flags (NO VST_ARM23_DISPLAY). See render_views23.c.
 *   ./pages <lab>/font.raw <discover.raw> <out-dir>
 */
#include "surface23.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

struct fixture { uint64_t now, serial, grant; FILE *record; };
static struct fixture f = {.now = 100};

static uint64_t milliseconds(void *p) { (void)p; return f.now; }
static uint64_t authorized(void *p) { (void)p; return f.grant; }
static int present(void *p, uint64_t serial, const uint8_t *rgb, uint64_t until) {
    (void)p; (void)serial; (void)until;
    if (f.record) assert(fwrite(rgb, 1, 800 * 480 * 3, f.record) == 800 * 480 * 3);
    return 1;
}
static void release(void *p, uint64_t serial) { (void)p; (void)serial; }

static void report(uint8_t group, uint8_t event, const uint8_t *data, size_t n) {
    uint8_t bytes[64] = {2};
    assert(n <= sizeof bytes - 26);
    bytes[20] = group; bytes[21] = event; bytes[24] = (uint8_t)n;
    memcpy(bytes + 26, data, n);
    ui23_receive(bytes, 26 + n);
}
#define FEED(g, e, ...) do { const uint8_t d[] = {__VA_ARGS__}; report(g, e, d, sizeof d); } while (0)

static uint64_t tap(int x, int y) {
    ui23_touch(f.serial, UI23_DOWN, x, y);
    ui23_touch(f.serial, UI23_UP, x, y);
    return ui23_draw();
}
static void dump(const char *dir, const char *name) {
    char path[512];
    snprintf(path, sizeof path, "%s/view_%s.ppm", dir, name);
    f.record = fopen(path, "wb");
    assert(f.record);
    fputs("P6\n800 480\n255\n", f.record);
    assert(ui23_draw());
    fclose(f.record);
    f.record = NULL;
    printf("wrote %s\n", path);
}

int main(int argc, char **argv) {
    assert(argc == 4);
    const char *font = argv[1], *atlas = argv[2], *dir = argv[3];
    struct ui23_host host = {.ctx = &f, .milliseconds = milliseconds,
                             .authorized = authorized, .present = present,
                             .release = release};
    assert(ui23_start(&host, font, atlas));
    f.serial = 1;

    // Plausible stationary vehicle + both OPS banks clear so the panel owns
    // the surface, plus some live signals to populate the views.
    FEED(12, 1, 3);
    FEED(162, 6, 52, 0, 0, 0, 0, 0, 0);     // speed sample
    FEED(198, 0, 1, 0, 0xae, 0, 0, 0, 0);
    FEED(112, 1, 1, 255, 255, 255, 255);
    FEED(112, 1, 3, 255, 255, 255, 255);
    FEED(63, 0, 0, 18, 0, 0);               // audio volume raw
    f.grant = f.serial;
    assert(ui23_foreground(f.serial));

    dump(dir, "sport");                 // default page
    tap(400, 20); dump(dir, "home");    // header right -> home (x<708)
    tap(600, 300); dump(dir, "audio");  // home bottom-right -> audio
    tap(100, 20); dump(dir, "menu");    // header left -> menu
    tap(300, 320); dump(dir, "vehicle");// menu tile -> vehicle
    tap(150, 200); dump(dir, "status"); // vehicle left -> status
    tap(100, 20); tap(420, 430); dump(dir, "more"); // menu -> more
    return 0;
}
