/* Comparador UI23: abre cada página do renderer direto (sem toques) e salva
 * <dir>/pg_<nome>.ppm para comparar com as telas Tela.png do pacote de
 * referência. Só para a bancada local; não fala com a central.
 *   cc ... -DVST_PAGES23_TEST surface23.c render_ref23.c -o ref
 *   ./ref <font.raw> <ui23ref.raw> <dir>
 */
#include "surface23.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

void ui23_test_page(int p);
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

static const char *const names[] = {
    "sport","status","home","menu","more","vehicle","audio",
    "settings","tuner","photos","mode","trip_start","trip_fuel","trip_long","balance",
    "playback","online","connect","phone","nav","traffic","tv","colors","personalize_home",
    "soundcfg","eq","manualtune","fmlist","datetime","language","kblang","units","sysinfo",
    "credits","tirepress","individual","laptimer","appconn","carplay","androidauto",
    "mirrorlink","pagesedit","fmset","mediaset","sources","climate","vehdiag","volset","vollevel"};

int main(int argc, char **argv) {
    assert(argc == 4);
    struct ui23_host host = {.ctx = &f, .milliseconds = milliseconds,
                             .authorized = authorized, .present = present, .release = release};
    ui23_use_primary_menu();
    assert(ui23_start(&host, argv[1], argv[2]));
    f.serial = 1;
    FEED(12, 1, 3);
    FEED(162, 6, 0, 0, 0, 0, 0, 0, 0);
    FEED(198, 0, 1, 0, 0xae, 0, 0, 0, 0);
    FEED(112, 1, 1, 255, 255, 255, 255);
    FEED(112, 1, 3, 255, 255, 255, 255);
    f.grant = f.serial;
    assert(ui23_foreground(f.serial));
    assert(ui23_draw());
    for (int p = 0; p < (int)(sizeof names / sizeof *names); p++) {
        char path[512];
        ui23_test_page(p);
        ui23_draw();
        snprintf(path, sizeof path, "%s/pg_%s.ppm", argv[3], names[p]);
        f.record = fopen(path, "wb");
        assert(f.record);
        fputs("P6\n800 480\n255\n", f.record);
        int ok = ui23_draw();
        fclose(f.record);
        f.record = NULL;
        if (!ok) remove(path);
    }
    return 0;
}
