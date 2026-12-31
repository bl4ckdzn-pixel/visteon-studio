/* Native, QEMU-free capture of every in-process UI23 view (the 7 companion
 * pages plus the private tabs: tuner, playback, phone, service, settings,
 * drive mode, photos, balance, trip, sport-oil), with sample VMF state.
 * Build with the companion flags; surface23.c defines VST_IN_PROCESS23.
 *   ./all <lab>/font.raw <discover.raw> <out-dir>
 * Sample data are test doubles, never a vehicle signal.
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

static void tap(int x, int y) {
    ui23_touch(f.serial, UI23_DOWN, x, y);
    ui23_touch(f.serial, UI23_UP, x, y);
    ui23_draw();
}
static void dump(const char *dir, const char *name) {
    char path[512];
    snprintf(path, sizeof path, "%s/all_%s.ppm", dir, name);
    f.record = fopen(path, "wb");
    assert(f.record);
    fputs("P6\n800 480\n255\n", f.record);
    assert(ui23_draw());
    fclose(f.record);
    f.record = NULL;
    printf("wrote %s\n", path);
}
static void menu(void) { tap(100, 20); }   // header left -> MENU
static void more(void) { tap(100, 20); tap(420, 430); } // MENU -> MORE

int main(int argc, char **argv) {
    assert(argc == 4);
    const char *font = argv[1], *atlas = argv[2], *dir = argv[3];
    struct ui23_host host = {.ctx = &f, .milliseconds = milliseconds,
                             .authorized = authorized, .present = present,
                             .release = release};
    ui23_use_primary_menu();          // route menu tiles to the private tabs
    assert(ui23_start(&host, font, atlas));
    f.serial = 1;

    // Wake + plausible live signals so the pages populate.
    FEED(12, 1, 3);
    FEED(162, 6, 0, 0, 0, 0, 0, 0, 0);
    FEED(198, 0, 1, 0, 0xae, 0, 0, 0, 0);
    FEED(112, 1, 1, 255, 255, 255, 255);
    FEED(112, 1, 3, 255, 255, 255, 255);
    FEED(63, 0, 0, 18, 0, 0);                 // audio volume raw
    FEED(198, 0, 1, 2, 0xc0, 0, 0, 0, 2370 & 255, 2370 >> 8, 0, 0, 0); // rpm
    FEED(198, 0, 1, 2, 0xbd, 0, 0, 0, 90, 0, 0, 0, 0);                 // temp
    FEED(198, 0, 1, 2, 0xdd, 0, 0, 0, 1, 0, 0, 0, 0);                  // oil status ok
    // FM station report (group 111): 88.3 MHz, "JOVEM FM".
    FEED(111, 0, 0x3d, 126, 34, 'J','O','V','E','M',' ','F','M', 0, 0, 1, 0);
    f.grant = f.serial;
    assert(ui23_foreground(f.serial));
    ui23_journey_report(f.serial, &(struct ui23_trip){.sampled_ms = f.now,
        .period = 0, .km10 = 1250, .minutes = 95, .average_kmh = 78,
        .km_per_l10 = 152, .range_km = 540});
    ui23_mode_report(f.serial, f.now, UI23_SPORT);
    assert(ui23_draw());                      // first frame: input ignored until visible

    // Home dashboard first, then its Sport full-screen and oil aux.
    tap(400, 20); dump(dir, "home");          // header -> HOME dashboard
    tap(300, 200); dump(dir, "sport");        // home Sport panel -> SPORT
    tap(645, 224); dump(dir, "sport_oil");    // cycle gauge aux -> Óleo

    // Audio and balance/fader.
    tap(400, 20); tap(600, 300); dump(dir, "audio"); // home -> audio
    tap(750, 30);                             // ↩ -> menu
    menu(); more(); tap(130, 319); dump(dir, "soundcfg"); // tile Som -> Configurações de som
    tap(200, 240); dump(dir, "balance");      // soundcfg -> Balanço-Fader
    tap(750, 30);                             // volta ao soundcfg
    tap(200, 160); dump(dir, "eq");           // soundcfg -> Graves-Médios-Agudos
    tap(227, 150); dump(dir, "eq_up");        // EQ: + nos Graves

    // Menu grid + its tabs.
    menu(); dump(dir, "menu");
    tap(130, 126); dump(dir, "tuner");        // tile0 Rádio (presets p20)
    tap(340, 431); dump(dir, "manualtune");   // barra -> Manual (p21)
    tap(750, 60); tap(180, 431); dump(dir, "fmlist"); // ↩ volta -> Emissoras (p21)
    menu(); tap(280, 126); dump(dir, "playback"); // tile1 Mídia (p45)
    menu(); tap(130, 320); dump(dir, "phone");    // tile4 Telefone
    menu(); tap(490, 126); dump(dir, "service");  // tile2 Car-Net (service)
    menu(); tap(310, 320); dump(dir, "vehicle");  // tile5 Veículo
    tap(60, 441); dump(dir, "trip");             // vehicle -> Seleção (Desde a partida)
    menu(); tap(310, 320); tap(150, 115); dump(dir, "vehdiag"); // chip "Nenhum registro" -> Diagnóstico

    // More grid + its tabs.
    more(); dump(dir, "more");
    more(); tap(310, 300); dump(dir, "climate"); // MORE -> tile Climatização
    more(); tap(490, 126); dump(dir, "settings");     // re-entra MORE -> tile10 Ajustes (p43)
    tap(590, 100); dump(dir, "personalize_home"); // célula Personalizar HOME
    more(); tap(490, 126);                    // volta à grade do sistema
    tap(200, 100); dump(dir, "colors");       // célula Tela -> Cores
    tap(400, 370); dump(dir, "colors_dead");  // true dead area below all controls
    tap(750, 30); tap(750, 30);               // sai de Cores/Tela antes do reset
    menu(); more(); tap(670, 126); dump(dir, "mode"); // tile11 Modo
    tap(750, 30); tap(750, 30);               // sai do Modo antes do reset
    menu(); more(); tap(310, 126); dump(dir, "photos"); // tile9 Imagens

    // Task 12: Sistema (refs p87-94). Entra na grade e abre cada sub-tela.
    more(); tap(490, 126);                    // grade do sistema
    tap(200, 190); dump(dir, "datetime");     // Data e hora (y167-229, x<400)
    tap(750, 60);                             // ↩ volta
    tap(200, 250); dump(dir, "language");     // Idioma (linha r0)
    tap(750, 60);
    tap(200, 302); dump(dir, "kblang");       // Idiomas do teclado (r1)
    tap(750, 60);
    tap(200, 354); dump(dir, "units");        // Unidades (r2)

    // Task 9: Veículo/instrumentos (refs p22,p27,p32). Views modais: sair por ↩.
    tap(750, 30);                             // Units ↩ -> Sistema
    menu(); tap(310, 320); tap(752, 72); dump(dir, "tirepress");  // Veículo -> Pressão pneus
    tap(750, 30);                             // tirepress ↩ -> Veículo
    more(); tap(670, 126); tap(600, 30); dump(dir, "individual"); // Modo -> Individual
    tap(750, 30);                             // individual ↩ -> Modo
    tap(750, 30);                             // Modo -> menu
    tap(400, 20); tap(300, 200); tap(745, 425); dump(dir, "laptimer"); // HOME->Sport->setup->cronômetro

    // Task 10: Telefone/conexão (refs p65-69).
    tap(750, 30);                                  // laptimer ↩ -> Sport
    menu(); tap(640, 126); dump(dir, "appconn");   // tile3 -> App-Connect
    tap(328, 260); dump(dir, "carplay");           // ícone CarPlay -> instruções

    // Task 11: TV (ref p81). Nav/Trânsito seguem "Função indisponível" (honestos).
    tap(750, 30); tap(750, 30);                    // carplay ↩ -> appconn ↩ -> MENU
    more(); tap(130, 126); dump(dir, "tv");        // tile8 -> TV (sintonizador indisponível)

    // Task 13: Editor de páginas HOME (ref p14).
    tap(750, 30);                                  // TV ↩ -> MENU
    more(); tap(490, 126);                         // -> grade do sistema
    tap(590, 100);                                 // Personalizar HOME -> PERSONALIZE_HOME23
    tap(760, 100);                                 // chevron do slot0 -> editor de páginas
    tap(100, 150); dump(dir, "pagesedit");         // seleciona um widget

    // Task 14: Mídia/Rádio config (refs p41,p47,p49).
    tap(130, 430); tap(750, 60);                   // Cancelar editor -> PERSONALIZE_HOME -> ↩ SETTINGS
    menu(); tap(100, 126);                         // tile0 -> rádio (TUNER)
    tap(720, 430); dump(dir, "fmset");             // Ajustes (último) -> Configurações de FM
    tap(750, 30);                                  // ↩ -> TUNER
    menu(); tap(280, 126);                         // tile1 -> player (PLAYBACK)
    tap(700, 70);  dump(dir, "mediaset");          // canto dir -> Configurações de mídia
    tap(750, 30);                                  // ↩ -> PLAYBACK
    tap(80, 70);   dump(dir, "sources");           // canto esq -> Fontes
    // Por último: a cor escolhida vale para todas as telas seguintes.
    tap(750, 30); tap(750, 30);
    menu(); more(); tap(490, 126); tap(200, 100);
    tap(107, 240); dump(dir, "colors_red");        // swatch[1] vermelho
    // Task 7 (auto-hide) verificado por inspeção: o harness não simula idle sem
    // tripar o gate de frescor de dados (allowed23 -> ui23_draw 0).
    return 0;
}
