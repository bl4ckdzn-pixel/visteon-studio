#ifndef JETTA_STATUS23_H
#define JETTA_STATUS23_H

// UI23 auxiliary surface. The caller supplies the same VMF snapshot and
// timestamp as car_use_vmf(). Door and OPS events can arrive without RPM.
static void render_status23(const struct live *s, int connected, uint64_t now) {
    static const struct {
        int id;
        const char *name, *off, *on;
    } rows[] = {
        {DOOR_DRIVER,    "Porta do motorista",     "Fechada",     "Aberta"},
        {DOOR_PASSENGER, "Porta do passageiro",    "Fechada",     "Aberta"},
        {DOOR_RL,        "Porta traseira esquerda","Fechada",     "Aberta"},
        {DOOR_RR,        "Porta traseira direita", "Fechada",     "Aberta"},
        {HOOD,           "Capô",                   "Fechado",     "Aberto"},
        {TRUNK,          "Porta-malas",            "Fechado",     "Aberto"},
        {ACCESSORY,      "Acessórios",              "Desligados",  "Ligados"},
        {IGNITION,       "Ignição",                "Desligada",   "Ligada"},
        {LIGHTS,         "Luzes",                  "Apagadas",    "Acesas"},
        {REVERSE,        "Marcha à ré",            "Desengatada", "Engatada"},
        {NIGHT,          "Modo noturno",           "Desligado",   "Ligado"},
        {MUTE,           "Mudo",                   "Desligado",   "Ligado"},
        {VOLUME_RAW,     "Volume bruto",           NULL,          NULL},
        {WHEEL,          "Tecla do volante",       NULL,          NULL}
    };
    enum { per_column = sizeof rows / sizeof *rows / 2 };
    const int standby = connected && s && in_standby(s,now);
    const int enabled = connected && s && !standby;
    const unsigned dim = 0x93969c;
    int any = 0;

    box(0, 0, 800, 480, 0);
    dpStatusLine();
    vc(400, 52, "Estado do veículo", 1, 0xffffff);
    grad(0, 98, 800, 133, 0x070709, 0x202024);
    grad(0, 231, 800, 133, 0x202024, 0x050507);
    box(0, 97, 800, 1, 0x48484a);
    box(399, 107, 1, 248, 0x545457);
    for (int i = 0; i < 2 * per_column; i++) {
        const int id = rows[i].id, x = i / per_column * 400, y = 101 + i % per_column * 37;
        const char *text = "--";
        unsigned color = dim;
        char code[16];
        if (enabled && available(s, id, now)) {
            int n = s->field[id].value;
            if (id == WHEEL || id == VOLUME_RAW) {
                if (id == WHEEL) snprintf(code, sizeof code, "0x%02X", (unsigned)n);
                else snprintf(code, sizeof code, "%d", n);
                text = code;
            } else text = n ? rows[i].on : rows[i].off;
            color = i < 6 && n ? 0xffc342 : 0xffffff;
            any = 1;
        }
        vt(x + 22, y + 4, rows[i].name, 0, 0xc8cacf);
        vt(x + 378 - measure(text, 0), y + 4, text, 0, color);
        if (i % per_column != per_column - 1) box(x + 22, y + 36, 356, 1, 0x38383b);
    }

    // Keep the two four-byte groups in wire order. There is no calibrated
    // distance or obstacle threshold for these codes on the Jetta.
    box(0, 364, 800, 2, 0xd71926);
    vc(400, 374, "ParkPilot · códigos brutos", 0, 0xe7e7e9);
    box(399, 411, 1, 51, 0x545457);
    for (int group = 0; group < 2; group++) {
        int x = group * 400;
        vt(x + 22, 422, group ? "OPS 03" : "OPS 01", 0, 0xb4b6bd);
        for (int index = 0; index < 4; index++) {
            int id = (group ? OPS_3 : OPS_1) + index;
            int known = enabled && available(s, id, now);
            char code[8] = "--";
            if (known) {
                snprintf(code, sizeof code, "0x%02X", (unsigned)s->field[id].value);
                any = 1;
            }
            vc(x + 133 + index * 73, 422, code, 0, known ? 0xffffff : dim);
        }
    }
    if (!any) {
        const char *message = !connected ? "Sem comunicação" :
                              standby ? "Em espera" : "Aguardando dados";
        vt(778 - measure(message, 0), 57, message, 0, 0xffc342);
    }
}
#endif
