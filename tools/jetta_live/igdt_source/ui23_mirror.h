// Screen mirroring (tools/tela23). Its receiver leaves one word in a file and
// draws on the plane below the interface only while it keeps being asked to.
#ifndef JETTA_UI23_MIRROR_H
#define JETTA_UI23_MIRROR_H
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "../command23.h"
#ifdef UI23_COMMANDS_TEST
#define UI23_MIRROR_DIR "tela23.test"
#else
#define UI23_MIRROR_DIR "/tmp/tela23"
#endif
namespace {
bool g_mirrorShown;
void ReadMirror(ui23_state* s) {
    static const char* const kWords[] = {"", "no-bridge", "waiting", "linked", "showing", "no-video", "restarting"};
    s->mirror = UI23_MR_OFF;
    char word[16] = "";
    FILE* f = fopen(UI23_MIRROR_DIR "/status", "r");
    if (!f) return;
    if (fgets(word, sizeof word, f)) word[strcspn(word, "\r\n")] = 0;
    fclose(f);
    for (int i = 1; i <= UI23_MR_RESTARTING; ++i) if (!strcmp(word, kWords[i])) s->mirror = i;
}
// Opening fails at once when the receiver is gone, so this never waits.
void OrderMirror(bool show) {
    if (!show && !g_mirrorShown) return;
    g_mirrorShown = false;
    const int fd = open(UI23_MIRROR_DIR "/cmd", O_WRONLY | O_NONBLOCK);
    if (fd < 0) return;
    g_mirrorShown = write(fd, show ? "s" : "h", 1) == 1 && show;
    close(fd);
}
}
#endif
