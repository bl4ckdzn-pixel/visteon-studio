/* Native, QEMU-free renderer: draw the arm23-display-only UI23 views
 * (tripStart/tripLong, and the sport oil page) populated with SAMPLE trip /
 * MFA data, to a raw RGB file. This exercises the real surface23 renderer and
 * page code with the regenerated UI23.1 atlas; the trip values here are test
 * doubles, never a vehicle signal.
 *
 * Build (see check_surface23.sh for the canonical flags):
 *   cc -O2 -I<lab> -Iemulator/b8-lab -DVST_PQ_DIALS -DVST_UI21 -DVST_UI22 \
 *      -DVST_UI23 -DVST_TELEMETRY tools/jetta_live/surface23.c \
 *      tools/jetta_live/render_views23.c -lm -lexpat -o render
 *   ./render <lab>/font.raw <discover.raw> <out-dir>
 */
#include "surface23.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

struct fixture { uint64_t now, serial, grant, deadline; FILE *record; };
static struct fixture f = {.now = 100};

static uint64_t milliseconds(void *p) { (void)p; return f.now; }
/* Zero until the host authorizes a grant, so stray VMF frames never bump
 * last_offer before we ask for the foreground. */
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
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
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

    // Wake a stationary vehicle and report both OPS banks clear, so the panel
    // owns the surface (owner23 -> PANEL23). Sequence from test clear_session.
    FEED(12, 1, 3);
    FEED(162, 6, 0, 0, 0, 0, 0, 0, 0);
    FEED(198, 0, 1, 0, 0xae, 0, 0, 0, 0);
    FEED(112, 1, 1, 255, 255, 255, 255);
    FEED(112, 1, 3, 255, 255, 255, 255);

    // Host authorizes the grant, then takes the foreground.
    f.grant = f.serial;
    assert(ui23_foreground(f.serial));

    // Sample PQ trip memories + remaining range (test doubles).
    struct ui23_trip since_start = {.sampled_ms = f.now, .period = 0,
        .km10 = 1250, .minutes = 95, .average_kmh = 78,
        .km_per_l10 = 152, .range_km = 540};
    struct ui23_trip since_fuel = {.sampled_ms = f.now, .period = 1,
        .km10 = 4820, .minutes = 372, .average_kmh = 64,
        .km_per_l10 = 148, .range_km = 540};
    struct ui23_trip long_term = {.sampled_ms = f.now, .period = 2,
        .km10 = 184300, .minutes = 61240, .average_kmh = 52,
        .km_per_l10 = 141, .range_km = 540};
    assert(ui23_journey_report(f.serial, &since_start));
    assert(ui23_journey_report(f.serial, &since_fuel));
    assert(ui23_journey_report(f.serial, &long_term));
    // Instant consumption via raw mMFA_1 (0xca rate, 0xcc unit=km/l).
    FEED(198, 0, 1, 2, 0xca, 0, 0, 0, 58, 0, 0, 0, 0);
    FEED(198, 0, 1, 2, 0xcc, 0, 0, 0, 2, 0, 0, 0, 0);

    // Navigate menu -> vehicle -> trip, then cycle the three memories.
    tap(748, 24);          // open menu
    tap(310, 319);         // vehicle tile
    tap(150, 441);         // trip: since start (memory 0)
    dump(dir, "trip_start");
    tap(752, 69);          // since refuel (memory 1)
    dump(dir, "trip_fuel");
    tap(752, 69);          // long term (memory 2)
    dump(dir, "trip_long");
    return 0;
}
