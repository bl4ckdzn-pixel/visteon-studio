/* Read-only Klima/BAP probe for the real 5532 unit. One ordinary VMF group
 * subscription (same groups as the companion), no writes, no page grants, no
 * CAN transmit. It logs which VMF groups arrive and whether the live climate,
 * seat-heater, consumption and oil signals ever become available, so the owner
 * can operate the physical A/C and seat buttons and watch the log react.
 *
 * This answers the open hardware question: does THIS car publish climate/seat
 * BAP on the PQ infotainment bus that the RCD330 forwards to the VMF? If the
 * fields never light up here, the signal is not reaching the head unit and no
 * software change on the unit can display it.
 *
 * Build for the unit (ARM32, against the OEM libraries):
 *   VST_UI23_LAB=... VST_5532_STAGE=... tools/jetta_live/build_probe23.sh out/klima-probe
 * Run on the unit (read-only, alongside the stock services):
 *   /opt/vstudio/klima-probe   # logs to stderr; redirect to a file on SD if wanted
 */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include "live.h"
#include "signals23.h"
#include "vmf23.h"

static uint64_t now_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

struct probe { const char *name; int id; };
static const struct probe fields[] = {
    {"clima: temp esq (BAP_TEMP_L100)", BAP_TEMP_L100},
    {"clima: temp dir (BAP_TEMP_R100)", BAP_TEMP_R100},
    {"clima: fluxo esq (BAP_FLOW_L)",   BAP_FLOW_L},
    {"clima: fluxo dir (BAP_FLOW_R)",   BAP_FLOW_R},
    {"clima: master (BAP_MASTER)",      BAP_MASTER},
    {"clima: sync (BAP_SYNC)",          BAP_SYNC},
    {"banco 4F (BAP_SEAT_4F)",          BAP_SEAT_4F},
    {"banco 50 (BAP_SEAT_50)",          BAP_SEAT_50},
    {"banco 51 (BAP_SEAT_51)",          BAP_SEAT_51},
    {"banco 52 (BAP_SEAT_52)",          BAP_SEAT_52},
    {"consumo instant. (MFA1_RATE)",    MFA1_RATE},
    {"oleo (OIL_RAW)",                  OIL_RAW},
};
enum { NFIELDS = sizeof fields / sizeof *fields };

int main(void) {
    setvbuf(stderr, NULL, _IOLBF, 0);
    fprintf(stderr, "klima-probe: subscription read-only, nenhuma escrita no barramento\n");
    unsigned group_seen[256] = {0};
    int ever[NFIELDS] = {0}, live[NFIELDS] = {0};
    unsigned g198 = 0;

    for (;;) {
        int h = vmf23_subscribe("jetta_probe");
        if (h < 1) { sleep(1); continue; }
        fprintf(stderr, "klima-probe: conectado ao VMF\n");
        struct live s = {0};
        uint8_t buf[VMF23_CAPACITY];
        uint64_t last_report = 0;
        for (;;) {
            int size = nw_vmf_receive(h, buf, sizeof buf);
            if (size <= 0) break;
            if (size < 26 || size > (int)sizeof buf || buf[0] != 2 ||
                buf[24] + 256 * buf[25] > size - 26) continue;
            uint64_t now = now_ms();
            group_seen[buf[20]]++;
            if (buf[20] == 198) g198++;
            consume_vmf(&s, buf, (size_t)size, now);

            if (now - last_report < 500) continue;
            last_report = now;
            // Report any field that just appeared or disappeared.
            for (int i = 0; i < NFIELDS; i++) {
                int a = available(&s, fields[i].id, now);
                if (a && !live[i]) {
                    fprintf(stderr, "[+] CHEGOU  %-32s valor=%d\n",
                            fields[i].name, s.field[fields[i].id].value);
                    ever[i] = 1;
                }
                if (!a && live[i])
                    fprintf(stderr, "[-] sumiu   %-32s\n", fields[i].name);
                live[i] = a;
            }
        }
        // Connection dropped: print a histogram of what was ever seen.
        fprintf(stderr, "klima-probe: VMF caiu. grupo198=%u. grupos vistos:", g198);
        for (int gr = 0; gr < 256; gr++)
            if (group_seen[gr]) fprintf(stderr, " %d(%u)", gr, group_seen[gr]);
        fprintf(stderr, "\nklima-probe: campos de clima/banco/consumo/oleo vistos:");
        int any = 0;
        for (int i = 0; i < NFIELDS; i++)
            if (ever[i]) { fprintf(stderr, " [%s]", fields[i].name); any = 1; }
        if (!any) fprintf(stderr, " NENHUM (o carro nao publica esses no VMF da RCD330)");
        fprintf(stderr, "\n");
        nw_vmf_disconnect(h);
        sleep(1);
    }
    return 0;
}
