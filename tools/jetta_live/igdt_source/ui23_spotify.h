// Spotify on the radio itself (tools/spotify23). Its launcher leaves the state
// in two small files and librespot reads one-letter orders from a FIFO.
#ifndef JETTA_UI23_SPOTIFY_H
#define JETTA_UI23_SPOTIFY_H
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "../command23.h"
#ifdef UI23_COMMANDS_TEST
#define UI23_SPOTIFY_DIR "spotify23.test"
#else
#define UI23_SPOTIFY_DIR "/tmp/spotify23"
#endif
namespace {
void SpotifyLine(FILE* f, char* to, int size) {
    if (!fgets(to, size, f)) { *to = 0; return; }
    int n = static_cast<int>(strlen(to));
    if (n && to[n - 1] != '\n') {
        for (int c = fgetc(f); c != EOF && c != '\n'; c = fgetc(f)) {}
        // Never leave half a UTF-8 letter at the cut.
        if (n == size - 1) {
            while (n && (static_cast<unsigned char>(to[n - 1]) & 0xc0) == 0x80) --n;
            if (n && static_cast<unsigned char>(to[n - 1]) >= 0xc0) --n;
        }
    }
    while (n && static_cast<unsigned char>(to[n - 1]) <= ' ') --n;
    to[n] = 0;
}
void ReadSpotify(ui23_state* s) {
    static const char* const kWords[] = {"", "waiting", "paused", "playing", "no-bridge", "no-network", "no-date", "restarting"};
    s->spotify = UI23_SP_OFF;
    *s->spotify_title = *s->spotify_artist = 0;
    char word[16] = "";
    FILE* f = fopen(UI23_SPOTIFY_DIR "/status", "r");
    if (!f) return;
    SpotifyLine(f, word, sizeof word);
    fclose(f);
    for (int i = 1; i <= UI23_SP_RESTARTING; ++i) if (!strcmp(word, kWords[i])) s->spotify = i;
    if (s->spotify != UI23_SP_PLAYING && s->spotify != UI23_SP_PAUSED) return;
    f = fopen(UI23_SPOTIFY_DIR "/track", "r");
    if (!f) return;
    SpotifyLine(f, s->spotify_title, sizeof s->spotify_title);
    SpotifyLine(f, s->spotify_artist, sizeof s->spotify_artist);
    fclose(f);
}
// Opening fails at once when librespot is gone, so this never waits.
bool OrderSpotify(int step) {
    const char what = step < 0 ? 'b' : step ? 'n' : 'p';
    const int fd = open(UI23_SPOTIFY_DIR "/cmd", O_WRONLY | O_NONBLOCK);
    if (fd < 0) return false;
    const bool sent = write(fd, &what, 1) == 1;
    close(fd);
    return sent;
}
}
#endif
