/* Host reader for test_parkpilot.py. Each input is one reconstructed
 * 26-byte VMF header followed by at most seven bytes of event data.
 * Use fixed time because the paired log does not contain timestamps. */
#include "priority23.h"
#include <stdio.h>

int main(void) {
    struct live state = {0};
    uint8_t packet[33];
    const char *names[] = {[UNKNOWN23]="waiting", [OEM23]="parking", [PANEL23]="clear"};
    for (;;) {
        size_t count = fread(packet, 1, 26, stdin);
        if (!count && feof(stdin)) return 0;
        if (count != 26 || packet[25] || packet[24] > 7) return 1;
        unsigned n = packet[24];
        if (fread(packet+26, 1, n, stdin) != n) return 1;
        /* An unacknowledged close can legitimately be ignored. */
        int accepted = consume_vmf(&state, packet, 26+n, 100);
        if (!accepted && !(packet[20]==112 && packet[21]==1 && n>=3 &&
                           packet[26]==0x4b && packet[27]==1 && !packet[28])) return 2;
        enum ownership23 owner = owner23(&state, 1, 100);
        if ((lifetime23(&state, 1, 100)>0) != (owner==PANEL23)) return 3;
        if (lifetime23(&state, 1, 2700)) return 4;
        printf("%s %s\n", names[owner], names[owner23(&state, 1, 2700)]);
    }
}
