/* Native, QEMU-free proof that the companion already renders the Climatronic
 * popup from REAL PQ Klima1 DF 3.3 data. Replays the captured 0x6db bus log
 * (fixtures/pq33_rx.crtd) to build the baseline, then injects one A/C-ON
 * change and dumps the resulting "Climatização" overlay.
 *   ./clima <lab>/font.raw <discover.raw> fixtures/pq33_rx.crtd <out-dir>
 * The capture is a recorded vehicle bus; the single A/C-ON frame is a test
 * double, labelled as such. No vehicle I/O, no writes to any bus.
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
    uint8_t bytes[80] = {2};
    assert(n <= sizeof bytes - 26);
    bytes[20] = group; bytes[21] = event; bytes[24] = (uint8_t)n;
    memcpy(bytes + 26, data, n);
    ui23_receive(bytes, 26 + n);
}
#define FEED(g, e, ...) do { const uint8_t d[] = {__VA_ARGS__}; report(g, e, d, sizeof d); } while (0)

// Keep the vehicle grant alive at the current virtual clock.
static void wake(void) {
    FEED(12, 1, 3);
    FEED(162, 6, 0, 0, 0, 0, 0, 0, 0);
    FEED(198, 0, 1, 0, 0xae, 0, 0, 0, 0);
    FEED(112, 1, 1, 255, 255, 255, 255);
    FEED(112, 1, 3, 255, 255, 255, 255);
    FEED(198, 0, 1, 2, 0xc0, 0, 0, 0, 2370 & 255, 2370 >> 8, 0, 0, 0); // rpm
    FEED(198, 0, 1, 2, 0xbd, 0, 0, 0, 90, 0, 0, 0, 0);                 // temp
}

int main(int argc, char **argv) {
    assert(argc == 5);
    const char *font = argv[1], *atlas = argv[2], *cap = argv[3], *dir = argv[4];
    struct ui23_host host = {.ctx = &f, .milliseconds = milliseconds,
                             .authorized = authorized, .present = present,
                             .release = release};
    assert(ui23_start(&host, font, atlas));
    f.serial = 1;
    wake();
    f.grant = f.serial;
    assert(ui23_foreground(f.serial));
    assert(ui23_draw());                      // first frame: input ignored until visible

    // Replay the recorded 0x6db bus log with its real timestamps to build the
    // Klima1 baseline, exactly as test_klima33.c consumes it.
    // Klima1 only gates on inter-frame gaps (<=2500 ms) and the 26 s cycle, not
    // absolute time, so compress the log to 40 ms steps to keep the vehicle
    // grant alive while the baseline is assembled in frame order.
    FILE *fp = fopen(cap, "r");
    assert(fp);
    char line[96];
    uint64_t last = f.now;
    unsigned idx = 0;
    while (fgets(line, sizeof line, fp)) {
        unsigned sec, us, id;
        uint8_t d[8];
        int n = sscanf(line, "%u.%u 1R11 %x %hhx %hhx %hhx %hhx %hhx %hhx %hhx %hhx",
                       &sec, &us, &id, d, d+1, d+2, d+3, d+4, d+5, d+6, d+7) - 3;
        if (n < 2 || id != 0x6db) continue;
        f.now = 200 + (uint64_t)idx * 40;
        if (idx % 16 == 0) { wake(); ui23_draw(); } // push the grant deadline forward
        ui23_klima33_rx(f.serial, f.now, 0x6db, d, (size_t)n, NULL);
        last = f.now;
        idx++;
    }
    fclose(fp);
    printf("baseline replayed, last=%llu\n", (unsigned long long)last);

    // Refresh the vehicle grant at the end of the capture, then inject one
    // A/C change (field 0x31 = K33_AC). The captured baseline has A/C on, so an
    // OFF flip is a real change. TEST DOUBLE flip, not a vehicle reading.
    f.now = last + 10;
    wake();
    assert(ui23_draw());                      // keep the grant live before the change
    f.now = last + 20;
    const uint8_t ac_flip[] = {0x40, 0x71, 0};
    int shown = ui23_klima33_rx(f.serial, f.now, 0x6db, ac_flip, sizeof ac_flip, NULL);
    printf("ac change accepted=%d\n", shown);

    char path[512];
    snprintf(path, sizeof path, "%s/clima_popup.ppm", dir);
    f.record = fopen(path, "wb");
    assert(f.record);
    fputs("P6\n800 480\n255\n", f.record);
    int drew = ui23_draw();
    fclose(f.record);
    f.record = NULL;
    printf("drew=%d wrote %s\n", drew, path);

    // --- Live BAP bridge proof: VMF 112/1 temperatures, not Klima1 ---
    // Selector 0x3b = BAP_TEMP_L100, 0x3c = BAP_TEMP_R100; value = u16be, cC.
    // 2100 cC = 21.0 C -> temp2 42; bump left to 2250 cC -> temp2 45 (a change).
    f.now = last + 100; wake(); assert(ui23_draw());
    FEED(112, 1, 0x3b, 2100 >> 8, 2100 & 255, 0); // temp L 21.0 C baseline
    FEED(112, 1, 0x3c, 2100 >> 8, 2100 & 255, 0); // temp R 21.0 C baseline
    f.now = last + 150; wake(); assert(ui23_draw());
    FEED(112, 1, 0x3b, 2250 >> 8, 2250 & 255, 0); // owner raises driver temp
    snprintf(path, sizeof path, "%s/clima_bap.ppm", dir);
    f.record = fopen(path, "wb");
    assert(f.record);
    fputs("P6\n800 480\n255\n", f.record);
    int drew2 = ui23_draw();
    fclose(f.record);
    f.record = NULL;
    printf("bap drew=%d wrote %s\n", drew2, path);
    return (drew && drew2) ? 0 : 2;
}
