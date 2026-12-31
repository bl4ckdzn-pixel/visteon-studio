// Watches SETUP and the tuning dial while the screen program runs. It is a
// separate process, so it still works when the screen program is frozen.
//
//   teclas23 <device> <state folder> <seconds> <screen program pid>
//
// The volume dial is read by the vehicle processor and never reaches Linux.
// Holding both dials also makes that processor restart the radio. "atalho"
// marks a combination in progress: if it is still there at the next start,
// the restart came in the middle of it and the selector completes the change.
//
// A key that is already down when this starts counts only after its release.
// The first keypad scan can report every key as down, and a driver may still
// hold the keys after a change. Any other key held at the same time cancels.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

enum { EV_KEY23 = 1, SETUP = 5, TUNE = 6, ARM_S = 4, KEYS = 11, SETTLE_MS = 2000 };
#define BIT(k) (1u << (k))
#define KEYS_DOWN _IOC(_IOC_READ, 'E', 0x18, 96)
struct event { int32_t sec, usec; uint16_t type, code; int32_t value; };
_Static_assert(sizeof(struct event) == 16, "kernel record of the 5532");

static int64_t now_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}
static int mark(const char *path) {
    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (fd < 0) return 0;
    int ok = write(fd, "1\n", 2) == 2 && fsync(fd) == 0;
    return close(fd) == 0 && ok;
}

int main(int argc, char **argv) {
    if (argc != 5) return 2;
    const int64_t hold = strtol(argv[3], 0, 10) * 1000;
    const pid_t ui = (pid_t)strtol(argv[4], 0, 10);
    if (hold <= ARM_S * 1000 || ui <= 1) return 2;
    char armed[256], change[256];
    if (snprintf(armed, sizeof armed, "%s/atalho", argv[2]) >= (int)sizeof armed ||
        snprintf(change, sizeof change, "%s/trocar", argv[2]) >= (int)sizeof change) return 2;
    int fd = -1, marked = 0;
    unsigned down = 0, stale = 0;
    int64_t since = 0, opened = 0;
    for (;;) {
        if (kill(ui, 0) && errno == ESRCH) break;
        if (fd < 0) {
            fd = open(argv[1], O_RDONLY | O_NONBLOCK | O_CLOEXEC);
            if (fd < 0) { sleep(1); continue; }
            uint8_t bits[96] = {0};
            down = ioctl(fd, KEYS_DOWN, bits) >= 0 ? (bits[0] | (unsigned)bits[1] << 8) & (BIT(KEYS) - 2) : 0;
            stale = down;
            opened = now_ms();
        }
        struct pollfd p = { fd, POLLIN, 0 };
        poll(&p, 1, 200);
        struct event e;
        ssize_t n = -1;
        while ((p.revents & POLLIN) && (n = read(fd, &e, sizeof e)) == (ssize_t)sizeof e) {
            if (e.type != EV_KEY23 || !e.code || e.code >= KEYS) continue;
            if (!e.value) {
                down &= ~BIT(e.code);
                stale &= ~BIT(e.code);
            } else {
                if (!(down & BIT(e.code)) && now_ms() - opened < SETTLE_MS) stale |= BIT(e.code);
                down |= BIT(e.code);
            }
        }
        if ((p.revents & (POLLERR | POLLNVAL | POLLHUP)) || (n < 0 && (p.revents & POLLIN) && errno != EAGAIN && errno != EINTR)) {
            close(fd);
            fd = -1;
            down = stale = 0;
            usleep(200000);
        }
        if ((down & ~stale) != (BIT(SETUP) | BIT(TUNE))) {
            since = 0;
            if (marked) { unlink(armed); marked = 0; }
            continue;
        }
        const int64_t t = now_ms();
        if (!since) since = t;
        if (!marked && t - since >= ARM_S * 1000) marked = mark(armed);
        if (t - since < hold) continue;
        if (!mark(change)) return 1;
        unlink(armed);
        sync();
        kill(ui, SIGTERM);
        for (int i = 0; i < 20 && !kill(ui, 0); i++) usleep(100000);
        kill(ui, SIGKILL);
        return 0;
    }
    if (marked) unlink(armed);
    return 0;
}
