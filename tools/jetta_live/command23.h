#ifndef JETTA_COMMAND23_H
#define JETTA_COMMAND23_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

// Requests from a real tap in UI23 to the program that owns the radio's
// services. The renderer never talks to the bus: it only queues an order.
// The host takes each order on its own thread and uses the same functions
// as the factory pages. Without a recent host state nothing is queued.
enum ui23_command {
    UI23_DO_NONE,
    UI23_DO_AUDIO,        // a = selector of group 0x3f, b = value
    UI23_DO_MUTE,         // a = 0/1
    UI23_DO_SOURCE,       // a = enum ui23_source
    UI23_DO_PRESET,       // a = 0..14 (three banks of five), call
    UI23_DO_PRESET_SAVE,  // a = 0..14, store the current station
    UI23_DO_PRESET_CLEAR, // delete all
    UI23_DO_SEEK,         // a = -1/1
    UI23_DO_STEP,         // a = signed steps
    UI23_DO_SCAN,         // a = 0/1
    UI23_DO_SEEK_MODE,    // a = 1 presets, 2 stations
    UI23_DO_TUNE,         // a = FM in 10 kHz or AM in kHz
    UI23_DO_STATIONS,     // request the list of stations
    UI23_DO_STATION,      // a = index in that list
    UI23_DO_PLAY, UI23_DO_PAUSE, UI23_DO_NEXT, UI23_DO_PREVIOUS,
    UI23_DO_SHUFFLE, UI23_DO_REPEAT,
    UI23_DO_FOLDERS,      // a = 0/1, mix and repeat include subfolders
    UI23_DO_EJECT,        // a = UI23_SRC_USB, _SD or _IPOD
    UI23_DO_POSITION,     // a = seconds
    UI23_DO_BT_POWER,     // a = 0/1
    UI23_DO_BT_VISIBLE,   // a = 0/1
    UI23_DO_BT_SEARCH,
    UI23_DO_BT_CONNECT,   // a = device id, b = 0 paired, 1 found
    UI23_DO_DIAL,         // text = number
    UI23_DO_ANSWER, UI23_DO_HANG_UP,
    UI23_DO_LANGUAGE,     // a = 0 pt, 1 en, 2 es
    UI23_DO_UNIT,         // a = row of the factory units page, b = code
    UI23_DO_KEYBOARD,     // a = 0 pt, 1 en, 2 es, b = 0/1
    UI23_DO_TOUCH_TONE,   // a = 0/1
    UI23_DO_BACKLIGHT,    // a = 0..4
    UI23_DO_TIME,         // a = 0 hour, 1 minute, b = -1/1
    UI23_DO_CLOCK12,      // a = 0/1
    UI23_DO_DATE,         // a = 0 day, 1 month, 2 year, b = -1/1
    UI23_DO_PROFILE,      // a = enum ui23_mode
    UI23_DO_PROFILE_RESET,
    UI23_DO_TRIP_RESET,   // a = 0 start, 2 long term. The factory has no reset since refuelling
    UI23_DO_SOUND_RESET,  // the factory reset of the sound settings
    UI23_DO_CARPLAY,      // a = 1 open the projection, 0 cover it with our pages
    UI23_DO_SEAT,         // a = 0 left, 1 right, b = 0..3
    UI23_DO_STORE,        // save the preferences from ui23_preferences()
    UI23_DO_SPOTIFY,      // a = -1 previous, 0 play or pause, 1 next, on the radio's own Spotify
    UI23_DO_LIBRARY,      // a = enum ui23_library_order, b = row. Lists of the phone on Bluetooth
    UI23_DO_MIRROR        // a = 1 the mirroring page is on screen (repeated), 0 it left
};
enum ui23_source { UI23_SRC_NONE, UI23_SRC_FM, UI23_SRC_AM, UI23_SRC_CD, UI23_SRC_USB,
                   UI23_SRC_SD, UI23_SRC_IPOD, UI23_SRC_BT, UI23_SRC_AUX };
// SHOWN: CarPlay has the screen and draws on the plane below this one.
// HIDDEN: the session goes on under our pages. FAILED: see the page.
enum ui23_projection { UI23_CP_NONE, UI23_CP_READY, UI23_CP_OPENING, UI23_CP_SHOWN,
                       UI23_CP_HIDDEN, UI23_CP_FAILED };
struct ui23_order {
    enum ui23_command command;
    int a, b;
    char text[32];
};

enum { UI23_NAMES=8, UI23_STATIONS=35, UI23_PRESETS=15, UI23_AUDIO_VALUES=0x1d };
struct ui23_name { uint8_t id, connected; char text[40]; };

// Everything is a copy of what the services reported. -1 (or an empty
// text) means "not reported", which the pages show as "--".
enum ui23_spotify { UI23_SP_OFF, UI23_SP_WAITING, UI23_SP_PAUSED, UI23_SP_PLAYING,
                    UI23_SP_NO_BRIDGE, UI23_SP_NO_NETWORK, UI23_SP_NO_DATE, UI23_SP_RESTARTING };
// SHOWING: the phone's picture is on the plane below, once it is asked for.
enum ui23_mirror { UI23_MR_OFF, UI23_MR_NO_BRIDGE, UI23_MR_WAITING, UI23_MR_LINKED,
                   UI23_MR_SHOWING, UI23_MR_NO_VIDEO, UI23_MR_RESTARTING };
// NONE: the phone or the app offers no list over Bluetooth, or did not answer.
enum ui23_library { UI23_LIB_CLOSED, UI23_LIB_LOADING, UI23_LIB_READY, UI23_LIB_NONE };
enum ui23_library_order { UI23_LIB_OPEN, UI23_LIB_ROWS, UI23_LIB_CHOOSE, UI23_LIB_UP, UI23_LIB_CLOSE };
enum ui23_row { UI23_ROW_EMPTY, UI23_ROW_FOLDER, UI23_ROW_TRACK, UI23_ROW_PLAYING };
enum { UI23_LIBRARY_ROWS=4 };
struct ui23_state {
    uint64_t sampled_ms;
    int audio[UI23_AUDIO_VALUES];
    int source;                    // enum ui23_source
    unsigned devices;              // bit per available ui23_source
    int seek_mode, seeking, scanning;
    int preset, bank;
    unsigned presets[UI23_PRESETS];// kHz, 0 empty, for the current band
    int presets_known;
    struct { unsigned khz; char name[9]; } stations[UI23_STATIONS];
    int station_count;             // -1 unknown
    int playing, shuffle, repeat, folders;
    int elapsed, total;            // seconds
    char title[96], artist[96], album[96];
    int bt_power, bt_visible, bt_searching, call; // call: 0 none, 1 incoming, 2 active
    char phone[40], bt_name[40], caller[40];
    struct ui23_name paired[UI23_NAMES], found[UI23_NAMES];
    int paired_count, found_count;
    int language, touch_tone, backlight;
    int keyboard[3];               // 0/1, 2 = on and cannot be removed
    int units[6];
    int hour, minute, day, month, year, clock12, time_editable, date_editable;
    // Offered only while the car's own controller announces the function.
    int profile_ready, profile;    // enum ui23_mode
    unsigned profiles;             // bit per enum ui23_mode
    struct { int km10, minutes, kmh, km_l10; } trip[3];
    int trip_ready[3];
    int trip_reset;                // bit per trip[] that the car accepts to clear, <=0 none
    int range_km;
    int service_days, service_km, oil_days, oil_km;
    // Phone on the USB port, as reported by connect_mgr.
    int usb_phone;                 // -1 not reported, 0 none, 1 other, 2 iPhone, 3 Android
    unsigned usb_apps;             // bit 0 Android Auto, 1 CarPlay, 2 MirrorLink: phone and unit allow it
    char usb_name[40];
    int carplay;                   // enum ui23_projection, -1 not reported
    int climate_ready, climate_power, climate_sync;
    int temp10[2];                 // 0.1 degC, -1000 LO, 1000 HI, -1 unknown
    int flow;                      // 1 dash, 2 feet, 4 glass
    int automatic;
    int climate_raw[5];            // zone bytes as received, for the diagnosis page
    int seat_ready[2], seat[2];
    // Spotify running on the radio itself (tools/spotify23).
    int spotify;                   // enum ui23_spotify, 0 not installed or not running
    char spotify_title[96], spotify_artist[96];
    int mirror;                    // enum ui23_mirror, tools/tela23
    int library;                   // enum ui23_library
    int library_depth, library_total, library_first;
    char library_path[64];
    struct { int kind; char text[96]; } library_rows[UI23_LIBRARY_ROWS];
};

// Host side. Both return 0 when the renderer is not running.
int ui23_update_state(const struct ui23_state *state);
int ui23_take_order(struct ui23_order *order);
// One packet of the OBD bridge (tools/jetta_bridge/main/car_packet.h), with the
// time it arrived on the host clock. 1 = accepted.
int ui23_car_link(const uint8_t packet[32],uint64_t received_ms);
// 1 while the page on screen is CarPlay or the mirrored phone. The frame must then be fully
// transparent and contacts go to the phone. Any other page is opaque.
int ui23_projecting(void);
// kind: 1 press, 2 move, 3 lift. Only contacts made while projecting.
int ui23_take_contact(int *kind,int *x,int *y);
// Opaque, versioned and checksummed preferences of the interface.
enum { UI23_PREFERENCES=160 };
unsigned ui23_preferences(uint8_t out[UI23_PREFERENCES]);
int ui23_restore_preferences(const uint8_t *data,unsigned size);
#ifdef __cplusplus
}
#endif
#endif
