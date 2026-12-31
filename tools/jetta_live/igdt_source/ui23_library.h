// The music lists that the connected phone offers over Bluetooth (AVRCP
// browsing), for the Spotify page. Same commands and order of steps as the
// factory browse page (vmediabrwpage.cpp, BT branch). What appears is up to
// the phone and the app: some offer no list at all.
#ifndef JETTA_UI23_LIBRARY_H
#define JETTA_UI23_LIBRARY_H

const uint64_t kLibraryAnswerMs = 8000;
const uint32_t kBtWindow = 6;           // rows per request of the factory page

pthread_mutex_t g_libLock = PTHREAD_MUTEX_INITIALIZER;
BtBrowse g_lib;                         // everything below is under g_libLock
int g_libState = UI23_LIB_CLOSED;
uint32_t g_libFirst;
int64_t g_libWindow = -1;               // first row of the window asked for
uint64_t g_libAsked;
bool g_libShown;                        // the Bluetooth service knows that a list is open

// Lock held.
bool LibraryRowsHere() {
    for (uint32_t i = g_libFirst; i < g_libFirst + UI23_LIBRARY_ROWS && i < g_lib.total; ++i)
        if (!g_lib.Entry(i)) return false;
    return true;
}
void LibraryNavigate(const BtCommand& command) {
    const bool sent = VBTProxy::Instance()->SendCommand(command);
    pthread_mutex_lock(&g_libLock);
    g_lib.BeginNavigation();
    g_libState = sent ? UI23_LIB_LOADING : UI23_LIB_NONE;
    g_libFirst = 0;
    g_libWindow = -1;
    g_libAsked = Ui23Clock();
    pthread_mutex_unlock(&g_libLock);
}
void LibraryClose() {
    pthread_mutex_lock(&g_libLock);
    const bool open = g_libShown;
    g_libState = UI23_LIB_CLOSED;
    g_libShown = false;
    pthread_mutex_unlock(&g_libLock);
    const uint8_t hidden = 0;
    if (open) VBTProxy::Instance()->SendCommand(BtMakeCommand(0x74, &hidden, 1));
}
void LibraryOpen() {
    const BtState bt = VBTProxy::Instance()->GetState();
    const bool offered = bt.Connected(kBtProfileA2dp) && bt.browse_connection == 2;
    const uint8_t shown = 1;
    pthread_mutex_lock(&g_libLock);
    g_lib = BtBrowse();
    g_lib.playing_uid = bt.playing_uid;
    g_libState = UI23_LIB_NONE;
    pthread_mutex_unlock(&g_libLock);
    if (!offered || !VBTProxy::Instance()->SendCommand(BtMakeCommand(0x74, &shown, 1))) return;
    pthread_mutex_lock(&g_libLock);
    g_libShown = true;
    pthread_mutex_unlock(&g_libLock);
    LibraryNavigate(BtBrowseRootCommand(false));
}
void LibraryRows(int first) {
    int64_t ask = -1;
    uint32_t count = 0;
    pthread_mutex_lock(&g_libLock);
    if (g_libState == UI23_LIB_READY && g_libWindow < 0 && first >= 0 && first < g_lib.total) {
        g_libFirst = static_cast<uint32_t>(first);
        if (!LibraryRowsHere()) {
            ask = g_libWindow = first;
            count = g_lib.total - g_libFirst;
            if (count > kBtWindow) count = kBtWindow;
            g_libAsked = Ui23Clock();
        }
    }
    pthread_mutex_unlock(&g_libLock);
    if (ask < 0 || VBTProxy::Instance()->SendCommand(BtBrowseWindowCommand(static_cast<uint32_t>(ask), count))) return;
    pthread_mutex_lock(&g_libLock);
    g_libWindow = -1;
    pthread_mutex_unlock(&g_libLock);
}
void SelectSource(int source);
void LibraryChoose(int index) {
    VBTProxy* bt = VBTProxy::Instance();
    const BtState state = bt->GetState();
    if (index < 0 || !state.Connected(kBtProfileA2dp)) return;
    BtBrowseEntry entry;
    pthread_mutex_lock(&g_libLock);
    const BtBrowseEntry* found = g_libState == UI23_LIB_READY ? g_lib.Entry(static_cast<uint32_t>(index)) : 0;
    if (found) entry = *found;
    pthread_mutex_unlock(&g_libLock);
    if (!found) return;
    if (!entry.folder && (state.CurrentCall() || state.IncomingCall())) return;
    bt->SendCommand(BtBrowsePositionCommand(static_cast<uint32_t>(index), &entry));
    if (entry.folder) {
        LibraryNavigate(BtBrowseItemCommand(entry));
        return;
    }
    if (bt->SendCommand(BtBrowseItemCommand(entry)) && VAudioProxy::Instance()->GetAudioMode() != 8)
        SelectSource(UI23_SRC_BT);
}
void LibraryUp() {
    pthread_mutex_lock(&g_libLock);
    const bool deep = g_libState == UI23_LIB_READY && g_lib.depth > 0;
    pthread_mutex_unlock(&g_libLock);
    if (deep) LibraryNavigate(BtBrowseUpCommand(1));
}
void OrderLibrary(int action, int value) {
    switch (action) {
    case UI23_LIB_OPEN: LibraryOpen(); break;
    case UI23_LIB_ROWS: LibraryRows(value); break;
    case UI23_LIB_CHOOSE: LibraryChoose(value); break;
    case UI23_LIB_UP: LibraryUp(); break;
    case UI23_LIB_CLOSE: LibraryClose(); break;
    }
}
void ReadLibrary(ui23_state* s, const BtState& bt) {
    if (!bt.Connected(kBtProfileA2dp)) LibraryClose();
    memset(s->library_path, 0, sizeof s->library_path);
    memset(s->library_rows, 0, sizeof s->library_rows);
    s->library_depth = s->library_total = s->library_first = 0;
    pthread_mutex_lock(&g_libLock);
    if (g_libState == UI23_LIB_LOADING || g_libWindow >= 0) {
        const uint64_t now = Ui23Clock();
        if (now - g_libAsked >= kLibraryAnswerMs) {
            if (g_libState == UI23_LIB_LOADING) g_libState = UI23_LIB_NONE;
            g_libWindow = -1;
        }
    }
    s->library = g_libState;
    if (g_libState == UI23_LIB_READY) {
        s->library_depth = g_lib.depth;
        s->library_total = g_lib.total;
        s->library_first = static_cast<int>(g_libFirst);
        Copy(s->library_path, sizeof s->library_path, g_lib.path);
        for (unsigned i = 0; i < UI23_LIBRARY_ROWS; ++i) {
            const BtBrowseEntry* entry = g_lib.Entry(g_libFirst + i);
            if (!entry) continue;
            s->library_rows[i].kind = entry->folder ? UI23_ROW_FOLDER :
                g_lib.IsPlayingTrack(g_libFirst + i, bt.title) ? UI23_ROW_PLAYING : UI23_ROW_TRACK;
            Copy(s->library_rows[i].text, sizeof s->library_rows[i].text, entry->name);
        }
    }
    pthread_mutex_unlock(&g_libLock);
}
#endif
