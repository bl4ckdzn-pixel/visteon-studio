// Host test of ui23_commands.cpp against doubles of the proxies.
#include <sys/stat.h>
#include "ui23_commands.h"
#include "ui23_display.h"
#include "command23.h"
#include "ui23_carlink.h"
#include "ui23_mirror.h"
#include "ui23_spotify.h"
#include "test_commands_host.h"
#include <assert.h>
#include <stdlib.h>
#include <unistd.h>

std::string calls;
static uint64_t now = 1000;
static bool locked, lockable = true, running = true;
static ui23_order pending;
static ui23_state seen;
static int touch[3];
static unsigned updates, restores;
uint64_t Ui23Clock() { return now; }
bool Ui23LockDisplay() { assert(!locked); return locked = lockable; }
void Ui23UnlockDisplay() { assert(locked); locked = false; }
extern "C" {
int ui23_update_state(const ui23_state* s) { assert(locked); seen = *s; ++updates; return running; }
int ui23_take_order(ui23_order* o) {
    assert(locked);
    if (pending.command == UI23_DO_NONE) return 0;
    *o = pending; pending.command = UI23_DO_NONE; return 1;
}
int ui23_car_link(const uint8_t*, uint64_t) { assert(locked); return 1; }
int ui23_take_contact(int* kind, int* x, int* y) {
    assert(locked);
    if (!touch[0]) return 0;
    *kind = touch[0]; *x = touch[1]; *y = touch[2]; touch[0] = 0; return 1;
}
unsigned ui23_preferences(uint8_t* out) { assert(locked); memset(out, 7, UI23_PREFERENCES); return 100; }
int ui23_restore_preferences(const uint8_t* d, unsigned n) { assert(locked); ++restores; return n == 100 && d[0] == 7; }
}
static std::string Do(ui23_command command, int a = 0, int b = 0, const char* text = "") {
    calls.clear();
    memset(&pending, 0, sizeof pending);
    pending.command = command; pending.a = a; pending.b = b;
    snprintf(pending.text, sizeof pending.text, "%s", text);
    now += 10;
    Ui23CommandTick();
    assert(pending.command == UI23_DO_NONE && !locked);
    return calls;
}
#define EXPECT(got, want) do { const std::string g = (got); if (g != (want)) { \
    fprintf(stderr, "line %d: got [%s] want [%s]\n", __LINE__, g.c_str(), want); return 1; } } while (0)

static void Word(uint8_t* p, unsigned v) { p[0] = static_cast<uint8_t>(v); p[1] = static_cast<uint8_t>(v >> 8); }

int main() {
    char path[] = "/tmp/ui23-preferences-XXXXXX";
    const int fd = mkstemp(path);
    assert(fd >= 0 && write(fd, std::string(100, 7).data(), 100) == 100);
    close(fd);
    setenv("UI23_PREFERENCES_FILE", path, 1);
    // An order is never taken before the renderer accepted a state.
    running = false;
    pending.command = UI23_DO_MUTE;
    Ui23CommandTick();
    assert(updates == 1 && calls.empty() && pending.command == UI23_DO_MUTE && !restores);
    now += 500; Ui23CommandTick(); assert(updates == 1);
    pending.command = UI23_DO_NONE;
    running = true; now += 600; Ui23CommandTick();
    assert(updates == 2 && restores == 1);
    now += 100; Ui23CommandTick(); assert(updates == 2);
    now += 100; Ui23CommandTick(); assert(updates == 3 && restores == 1);

    // Nothing reported yet: unknown, never zero.
    assert(seen.temp10[0] == -1 && !seen.climate_ready && !seen.trip_ready[0] && seen.trip[0].km10 == -1);
    assert(seen.service_km == -1 && seen.oil_days == -1 && seen.range_km == -1 && seen.day == -1 && seen.hour == -1);
    assert(!seen.presets_known && seen.station_count == -1 && !seen.seat_ready[0] && seen.seat[0] == -1);
    assert(seen.profile == -1 && !seen.phone[0] && !seen.paired_count && !seen.trip_reset && seen.playing == -1);
    assert(seen.usb_phone == -1 && !seen.usb_apps && !seen.usb_name[0]);
    assert(seen.audio[0x0b] == -1 && seen.audio[2] == -1 && seen.source == UI23_SRC_FM);

    VAudioProxy* audio = VAudioProxy::Instance();
    audio->answered = true;
    now += 200; Ui23CommandTick();
    assert(seen.audio[0x0b] == 0x0b && seen.audio[0] == 12);
    VAMFMProxy* amfm = VAMFMProxy::Instance();
    VTunerData* tuner = VTunerData::Instance();
    EXPECT(Do(UI23_DO_AUDIO, 0x0b, 12), "setting 11 12 4;");
    EXPECT(Do(UI23_DO_AUDIO, 0, 0), "setting 0 0 4;");
    EXPECT(Do(UI23_DO_AUDIO, 0, 14), "setting 0 14 4;");
    EXPECT(Do(UI23_DO_AUDIO, 0, 30), "setting 0 17 4;");       // five steps at most
    EXPECT(Do(UI23_DO_AUDIO, 0, 31), "");
    EXPECT(Do(UI23_DO_AUDIO, 5, 1), "");
    EXPECT(Do(UI23_DO_AUDIO, 0x0c, 300), "");
    EXPECT(Do(UI23_DO_MUTE, 1), "mute;");
    EXPECT(Do(UI23_DO_MUTE, 0), "unmute;");

    // Presets: matrix word order from the public tuner_format tests.
    EXPECT(Do(UI23_DO_PRESET, 2), "");
    tuner->has = true;
    tuner->info[kAmfmStatusBand] = 0;
    for (int i = 0; i < 15; ++i) Word(tuner->presets + 2 * TunerPresetWord(0, i), 8800u + i);
    EXPECT(Do(UI23_DO_PRESET, 2), "presetcall 2;");
    assert(seen.presets_known == 1 && seen.presets[0] == 88000 && seen.presets[14] == 88140 && seen.bank == 0);
    EXPECT(Do(UI23_DO_PRESET, 14), "bandmode 3;presetcall 14;");
    EXPECT(Do(UI23_DO_PRESET, 15), "");
    EXPECT(Do(UI23_DO_PRESET_SAVE, 7), "beep;presetset 7;");
    EXPECT(Do(UI23_DO_PRESET_CLEAR), "clearpresets;");
    EXPECT(Do(UI23_DO_SEEK, 1), "seekup;");
    EXPECT(Do(UI23_DO_SEEK, -1), "seekdown;");
    amfm->seek = 1; EXPECT(Do(UI23_DO_SEEK, 1), "next;");
    amfm->state = 7; EXPECT(Do(UI23_DO_SEEK, 1), "scanstop;");
    assert(seen.scanning == 1);
    EXPECT(Do(UI23_DO_TUNE, 10110), "scanstop;freq 10110;setfreq;");
    amfm->state = 0;
    EXPECT(Do(UI23_DO_TUNE, 70000), "");
    EXPECT(Do(UI23_DO_SCAN, 1), "scan;");
    EXPECT(Do(UI23_DO_STEP, -3), "step -3;");
    EXPECT(Do(UI23_DO_SEEK_MODE, 2), "seekmode 2;");
    EXPECT(Do(UI23_DO_SEEK_MODE, 0), "");

    // Station list from the VMF thread, header then records.
    uint8_t list[1 + 12 * 3];
    memset(list, 0, sizeof list);
    list[0] = 1; list[2] = 2; list[12] = 1;
    Word(list + 13, 10110); memcpy(list + 16, "RADIO 1", 7);
    Word(list + 25, 9870);
    EXPECT(Do(UI23_DO_STATIONS), "getlist;");
    assert(seen.station_count == -1);
    Ui23StationList(list, sizeof list);
    now += 200; Ui23CommandTick();
    assert(seen.station_count == 2 && seen.stations[0].khz == 101100 && !strcmp(seen.stations[0].name, "RADIO 1"));
    assert(seen.stations[1].khz == 98700 && !seen.stations[1].name[0]);
    list[2] = 0; Ui23StationList(list, sizeof list);           // closing message
    list[2] = 9; list[12] = 1; Ui23StationList(list, 20);      // truncated record
    now += 200; Ui23CommandTick(); assert(seen.station_count == 0);
    EXPECT(Do(UI23_DO_STATION, 1), "station 2;");
    EXPECT(Do(UI23_DO_STATION, 35), "");

    // Sources never open the factory page and require the device.
    EXPECT(Do(UI23_DO_SOURCE, UI23_SRC_USB), "");
    audio->devices = 1u << 2 | 1u << 5;
    EXPECT(Do(UI23_DO_SOURCE, UI23_SRC_USB), "target 5;insert 5;clearmedia 0;");
    assert(seen.devices == (1u << UI23_SRC_FM | 1u << UI23_SRC_AM | 1u << UI23_SRC_USB | 1u << UI23_SRC_BT));
    EXPECT(Do(UI23_DO_SOURCE, UI23_SRC_AM), "getseekmode;listtype 1;target 2;insert 2;");
    audio->mode = 9; EXPECT(Do(UI23_DO_SOURCE, UI23_SRC_FM), "");

    // Media, then Bluetooth audio.
    audio->mode = 5;
    VMediaProxy* media = VMediaProxy::Instance();
    media->time.elapsed_seconds = 61; media->time.total_seconds = 200; media->time.playing = 1;
    media->name.file_len = 5; memcpy(media->name.file, "a.mp3", 5);
    media->autoMode = 11;
    EXPECT(Do(UI23_DO_NEXT), "medianext;");
    assert(seen.elapsed == 61 && seen.playing == 1 && !strcmp(seen.title, "a.mp3") && seen.shuffle == 1 && seen.repeat == 1);
    EXPECT(Do(UI23_DO_SHUFFLE), "shuffle;");
    EXPECT(Do(UI23_DO_REPEAT), "repeat;");
    EXPECT(Do(UI23_DO_PLAY), "play 1 1 0;");
    EXPECT(Do(UI23_DO_PAUSE), "play 0 1 0;");
    EXPECT(Do(UI23_DO_POSITION, 90), "position 90;");
    EXPECT(Do(UI23_DO_EJECT, UI23_SRC_IPOD), "eject 4;");
    EXPECT(Do(UI23_DO_EJECT, UI23_SRC_BT), "");
    EXPECT(Do(UI23_DO_FOLDERS, 1), "folders 1;");
    VBTProxy* bt = VBTProxy::Instance();
    audio->mode = 8;
    bt->state.title = std::string(94, 'a') + "\xc3\xa7";
    EXPECT(Do(UI23_DO_PREVIOUS), "bt 20;");
    assert(strlen(seen.title) == 94);                          // whole characters only

    // Phone. Pairing is never confirmed and dialing needs a connection.
    bt->state.powered = true;
    BtDevice phone; phone.id = 3; phone.services = 0xffff; phone.name = "Telefone";
    bt->state.paired.push_back(phone);
    bt->state.discovered.push_back(phone);
    EXPECT(Do(UI23_DO_BT_SEARCH), "search;");
    assert(seen.paired_count == 1 && seen.paired[0].id == 3 && !seen.paired[0].connected && seen.found_count == 1);
    EXPECT(Do(UI23_DO_BT_CONNECT, 3, 0), "connect 3 6;");
    calls = Do(UI23_DO_BT_CONNECT, 0, 1); assert(calls.compare(0, 3, "bt ") == 0);
    EXPECT(Do(UI23_DO_BT_CONNECT, 1, 1), "");
    EXPECT(Do(UI23_DO_DIAL, 0, 0, "123"), "");
    EXPECT(Do(UI23_DO_HANG_UP), "");

    EXPECT(Do(UI23_DO_ANSWER), "");
    calls = Do(UI23_DO_BT_POWER, 0); assert(calls.compare(0, 3, "bt ") == 0);
    calls = Do(UI23_DO_BT_VISIBLE, 1); assert(calls.compare(0, 6, "bt 48;") == 0);

    // Setup.
    EXPECT(Do(UI23_DO_TOUCH_TONE, 0), "tone 0;");
    EXPECT(Do(UI23_DO_LANGUAGE, 0), "region 2;");
    assert(seen.language == 1 && seen.keyboard[1] == 2 && seen.keyboard[0] == 0);
    EXPECT(Do(UI23_DO_LANGUAGE, 3), "");
    VAppConnectProxy::Instance()->region = 0; EXPECT(Do(UI23_DO_LANGUAGE, 2), "");
    EXPECT(Do(UI23_DO_KEYBOARD, 0, 1), "keyboard 1 1;");
    EXPECT(Do(UI23_DO_KEYBOARD, 1, 0), "");
    EXPECT(Do(UI23_DO_UNIT, 4, 3), "unit 4 3;");
    EXPECT(Do(UI23_DO_UNIT, 0, 2), "");
    EXPECT(Do(UI23_DO_BACKLIGHT, 4), "setup 8 4;");
    EXPECT(Do(UI23_DO_BACKLIGHT, 5), "");
    Calendar& c = VSystemTimeCalendarProxy::Instance()->c;
    EXPECT(Do(UI23_DO_TIME, 0, 1), "");
    c.year = 2026; c.month = 12; c.day = 31; c.hour = 23; c.minute = 59; c.date_format = 0;
    c.time_state = c.date_state = c.format_state = 2;
    EXPECT(Do(UI23_DO_TIME, 1, 1), "time 23 0;");
    EXPECT(Do(UI23_DO_DATE, 1, -1), "date 30 11 2026;");
    EXPECT(Do(UI23_DO_DATE, 2, 1), "date 31 12 2027;");
    EXPECT(Do(UI23_DO_CLOCK12, 1), "format 1;");
    assert(seen.hour == 23 && seen.day == 31 && seen.time_editable == 1);

    // Car.
    CarStatus& car = VBAPProxy::Instance()->car;
    EXPECT(Do(UI23_DO_PROFILE, UI23_SPORT), "");
    car.fpaProfiles[2] = 1; car.drivingProfile = 3;
    EXPECT(Do(UI23_DO_PROFILE, UI23_SPORT), "profile 3;");
    EXPECT(Do(UI23_DO_PROFILE_RESET), "profilereset;");
    assert(seen.profile == UI23_SPORT && seen.profiles == 1u << UI23_SPORT);
    car.drivingLock = true; EXPECT(Do(UI23_DO_PROFILE, UI23_SPORT), "");
    EXPECT(Do(UI23_DO_SEAT, 0, 2), "");
    car.climSeatFunc[0] = 1; car.climSeatRR = 1;
    EXPECT(Do(UI23_DO_SEAT, 0, 2), "seat 3 2;");
    assert(seen.seat_ready[0] && seen.seat[0] == 1 && !seen.seat_ready[1]);
    car.climFuncMaster = 1; car.climTempLeft[0] = 2150 >> 8; car.climTempLeft[1] = 2150 & 255;
    car.climTempRight[1] = 100;
    car.tripEnabled[0] = true; car.trip[0].received = true; car.trip[0].consumption = 80;
    car.trip[0].distance = 1234; car.trip[0].speed = 455; car.trip[0].minutes = 90;
    car.fsg[0x20].status = car.fsg[0x21].status = 2;
    car.service[0].status = 2; car.service[0].value = 5000; car.service[1].status = 3; car.service[1].value = 9;
    car.range = 420;
    now += 200; Ui23CommandTick();
    assert(seen.climate_ready && seen.temp10[0] == 215 && seen.temp10[1] == -1000);
    // Zone bytes: windscreen, dash, feet, mode, and one without a known meaning.
    assert(seen.flow == 0 && !seen.automatic);
    for (int i = 0; i < 5; ++i) {
        memset(car.climZoneLeft, 0, sizeof car.climZoneLeft);
        car.climZoneLeft[i] = 3;
        now += 200; Ui23CommandTick();
        static const int flow[] = {4, 1, 2, 0, 0};
        assert(seen.flow == flow[i] && seen.automatic == (i == 3) && seen.climate_raw[i] == 3);
    }
    // The unit that asked for the seat display hears that it is over, once.
    // While the factory popup shows, that popup answers by itself.
    calls.clear();
    car.climSeatPopup[0] = car.climSeatPopup[1] = 1;
    VDisplayProxy::Instance()->popup = VDisplayProxy::kPopShown;
    for (int i = 0; i < 50; ++i) { now += 100; Ui23CommandTick(); }
    assert(calls.empty());
    VDisplayProxy::Instance()->popup = VDisplayProxy::kPopNone;
    for (int i = 0; i < 39; ++i) { now += 100; Ui23CommandTick(); }
    assert(calls.empty());
    for (int i = 0; i < 50; ++i) { now += 100; Ui23CommandTick(); }
    EXPECT(calls, "climate 030f0204 f;");
    calls.clear(); car.climSeatPopup[2] = 1;
    for (int i = 0; i < 50; ++i) { now += 100; Ui23CommandTick(); }
    EXPECT(calls, "climate 0f020f04 f;");
    assert(seen.trip_ready[0] && seen.trip[0].km10 == 1234 && seen.trip[0].kmh == 46 && seen.trip[0].km_l10 == 125);
    assert(seen.service_km == 5000 && seen.service_days == 0 && seen.oil_km == -1 && seen.range_km == 420);
    // Clearing a trip: only the two memories of the factory page, only while
    // the car announces the function and not under its driving lock.
    assert(!seen.trip_reset);
    EXPECT(Do(UI23_DO_TRIP_RESET, 0), "");
    car.fsg[0x1b].status = 1; EXPECT(Do(UI23_DO_TRIP_RESET, 0), "");
    car.fsg[0x1b].status = 2; car.tripEnabled[1] = car.tripEnabled[2] = true;
    car.trip[1].received = car.trip[2].received = true;
    EXPECT(Do(UI23_DO_TRIP_RESET, 0), "tripreset 1;");
    assert(seen.trip_reset == 5);
    EXPECT(Do(UI23_DO_TRIP_RESET, 2), "tripreset 2;");
    EXPECT(Do(UI23_DO_TRIP_RESET, 1), "");
    EXPECT(Do(UI23_DO_TRIP_RESET, 3), "");
    car.drivingLock = true; VDiagProxy::Instance()->bit = false;
    EXPECT(Do(UI23_DO_TRIP_RESET, 0), ""); assert(!seen.trip_reset);
    car.drivingLock = false; VDiagProxy::Instance()->bit = true;
    EXPECT(Do(UI23_DO_SOUND_RESET), "factory 5;");
    VPowerProxy::Instance()->ignition = 0;
    EXPECT(Do(UI23_DO_TRIP_RESET, 0), "");
    EXPECT(Do(UI23_DO_SEAT, 0, 2), "");
    assert(!seen.trip_ready[0] && seen.range_km == -1);

    // Phone on the USB port, synthetic connect_mgr messages.
    {
        const uint8_t iphone[] = {0, 1, 0, 0x1a, 0}, android[] = {0, 2, 0, 0x05, 0}, gone[] = {1, 2, 0, 0, 0};
        const uint8_t bad[] = {0, 3, 0, 0xff, 0};
        uint8_t name[20] = {'i','P','h','o','n','e',' ','d','e',' ','J','o','s','e',' ','S','i','l',0xc3,0xa1};
        assert(!Ui23PhoneLink(0xc9, 3, name, 20) && !Ui23PhoneLink(0xc8, 1, bad, 5) && !Ui23PhoneLink(0xc8, 1, iphone, 3) &&
               !Ui23PhoneLink(0xc8, 1, NULL, 5));
        now += 200; Ui23CommandTick(); assert(seen.usb_phone == -1);
        VAppConnectProxy::Instance()->region = 2;
        assert(Ui23PhoneLink(0xc8, 1, iphone, 5));
        now += 200; Ui23CommandTick(); assert(seen.usb_phone == 2 && seen.usb_apps == 2 && !seen.usb_name[0]);
        assert(!Ui23PhoneLink(0xc9, 3, name, 20));
        now += 200; Ui23CommandTick(); assert(!strcmp(seen.usb_name, "iPhone de Jose Sil\xc3\xa1"));
        name[18] = 'v'; name[19] = 0xc3; Ui23PhoneLink(0xc9, 3, name, 20);
        now += 200; Ui23CommandTick(); assert(!strcmp(seen.usb_name, "iPhone de Jose Silv"));
        VAppConnectProxy::Instance()->cp = 0;
        now += 200; Ui23CommandTick(); assert(seen.usb_phone == 2 && !seen.usb_apps);
        assert(Ui23PhoneLink(0xc8, 1, android, 5));
        now += 200; Ui23CommandTick(); assert(seen.usb_phone == 3 && seen.usb_apps == 5 && !seen.usb_name[0]);
        for (int i = 0; i < 10; ++i) { now += 200; Ui23CommandTick(); }
        assert(seen.usb_apps == 5 && VAppConnectProxy::Instance()->asked == 1);   // the getter logs every call
        assert(Ui23PhoneLink(0xc8, 1, android, 5));
        VAppConnectProxy::Instance()->aa = 0;
        now += 200; Ui23CommandTick(); assert(seen.usb_apps == 4 && VAppConnectProxy::Instance()->asked == 2);
        assert(!Ui23PhoneLink(0xc8, 1, gone, 5));
        now += 200; Ui23CommandTick(); assert(seen.usb_phone == 0 && !seen.usb_apps && !seen.usb_name[0]);
    }

    // CarPlay: synthetic carplay_App messages, group 0xc3.
    {
        Ui23CarPlay& cp = VCarPlayProxy::Instance()->Ui23Session();
        const uint8_t iphone[] = {0, 1, 0, 0x02, 0}, gone[] = {1, 1, 0, 0, 0}, yes[] = {1}, no[] = {0}, music[] = {1};
        VAppConnectProxy::Instance()->cp = 1;
        assert(seen.carplay == UI23_CP_NONE);
        EXPECT(Do(UI23_DO_CARPLAY, 1), "");                    // no phone
        Ui23PhoneLink(0xc8, 1, iphone, 5);
        EXPECT(Do(UI23_DO_CARPLAY, 1), "");                    // the program is not up yet
        assert(seen.carplay == UI23_CP_OPENING);
        calls.clear(); cp.Receive(0x16, NULL, 0);
        assert(calls.find("810e00020100") != std::string::npos && calls.find("81140000") != std::string::npos);
        calls.clear(); cp.Receive(0x15, yes, 1); assert(calls.find("81010000") != std::string::npos);
        calls.clear(); cp.Receive(0x05, NULL, 0); assert(calls.find("8104000100") != std::string::npos);
        cp.Receive(0x04, no, 1);                               // 0 is success here
        now += 200; Ui23CommandTick(); assert(seen.carplay == UI23_CP_SHOWN);
        // Contacts go out only while it has the screen, and a lift always follows.
        touch[0] = 1; touch[1] = 700; touch[2] = 300; now += 20; calls.clear(); Ui23CommandTick();
        assert(calls.find("810c000502bc012c01") != std::string::npos);
        VDisplayProxy::Instance()->page = 14; now += 20; calls.clear(); Ui23CommandTick();
        assert(calls.find("810a000100") != std::string::npos);
        touch[0] = 2; touch[1] = 10; touch[2] = 10; now += 20; calls.clear(); Ui23CommandTick();
        assert(calls.find("810c000502bc012c00") != std::string::npos);
        VDisplayProxy::Instance()->page = 0; now += 20; calls.clear(); Ui23CommandTick();
        assert(calls.find("810b000100") != std::string::npos);
        // Sound: the channel moves first, then the answer.
        cp.Receive(0x09, music, 1); assert(cp.Output() == 25);
        now += 20; calls.clear(); Ui23CommandTick();
        assert(calls.find("target") < calls.find("insert") && calls.find("insert") < calls.find("8108000100"));
        EXPECT(Do(UI23_DO_CARPLAY, 0), ""); assert(seen.carplay == UI23_CP_HIDDEN);
        EXPECT(Do(UI23_DO_CARPLAY, 1), ""); assert(seen.carplay == UI23_CP_SHOWN);
        cp.Receive(0x0a, NULL, 0); now += 20; calls.clear(); Ui23CommandTick();
        assert(calls.find("remove") < calls.find("8109000100"));
        cp.Receive(0x02, NULL, 0); Ui23PhoneLink(0xc8, 1, gone, 5);
        now += 200; Ui23CommandTick(); assert(seen.carplay == UI23_CP_READY);
        // Refusal and silence are failures, never a black page.
        Ui23PhoneLink(0xc8, 1, iphone, 5);
        Do(UI23_DO_CARPLAY, 1); cp.Receive(0x15, no, 1); now += 200; Ui23CommandTick(); assert(seen.carplay == UI23_CP_FAILED);
        Do(UI23_DO_CARPLAY, 1); assert(seen.carplay == UI23_CP_OPENING);
        now += 20001; Ui23CommandTick(); now += 200; Ui23CommandTick(); assert(seen.carplay == UI23_CP_FAILED);
    }

    // OBD bridge: only its descriptor, only whole packets, newest first.
    {
        uint8_t d[18] = {18, 1, 0, 2, 255, 0, 0, 64, 0x09, 0x12, 1, 0}, p[CAR_PACKET], q[CAR_PACKET];
        uint64_t time = 0;
        assert(Ui23CarLink::IsBridge(d, 18) && !Ui23CarLink::IsBridge(d, 17));
        d[8] = 0xac; assert(!Ui23CarLink::IsBridge(d, 18));
        Ui23CarLink link;
        car_engine e; memset(&e, 0, sizeof e);
        car_pack_engine(p, &e, 1); link.Store(p, 31, 5); assert(!link.Take(0, q, &time));
        p[7] ^= 1; link.Store(p, 32, 5); assert(!link.Take(0, q, &time));
        car_pack_engine(p, &e, 2); link.Store(p, 32, 6); car_pack_engine(p, &e, 3); link.Store(p, 32, 7);
        assert(link.Take(0, q, &time) && time == 7 && q[4] == 3 && !link.Take(0, q, &time));
    }

    // Mirroring receiver: one word in a file and the order pipe.
    {
        ui23_state s;
        memset(&s, 0, sizeof s);
        mkdir(UI23_MIRROR_DIR, 0700);
        unlink(UI23_MIRROR_DIR "/status");
        ReadMirror(&s); assert(s.mirror == UI23_MR_OFF);
        const char* const words[] = {"no-bridge", "waiting", "linked", "showing", "no-video", "restarting"};
        for (int i = 0; i < 6; ++i) {
            FILE* f = fopen(UI23_MIRROR_DIR "/status", "w");
            fprintf(f, "%s\n", words[i]); fclose(f);
            ReadMirror(&s); assert(s.mirror == i + 1);
        }
        FILE* f = fopen(UI23_MIRROR_DIR "/status", "w"); fputs("something else entirely\n", f); fclose(f);
        ReadMirror(&s); assert(s.mirror == UI23_MR_OFF);
        OrderMirror(true); assert(!g_mirrorShown);           // no receiver: refused, no wait
        unlink(UI23_MIRROR_DIR "/cmd");
        assert(!mkfifo(UI23_MIRROR_DIR "/cmd", 0600));
        const int fd = open(UI23_MIRROR_DIR "/cmd", O_RDONLY | O_NONBLOCK);
        char got[8] = "";
        OrderMirror(false); OrderMirror(true); assert(g_mirrorShown);
        OrderMirror(false); assert(!g_mirrorShown); OrderMirror(false);
        assert(read(fd, got, sizeof got) == 2 && got[0] == 's' && got[1] == 'h');
        close(fd);
        unlink(UI23_MIRROR_DIR "/cmd"); unlink(UI23_MIRROR_DIR "/status"); rmdir(UI23_MIRROR_DIR);
    }
    // Spotify on the radio: files of the launcher (synthetic) and the order pipe.
    {
        const char* const dir = UI23_SPOTIFY_DIR;
        char status[80], track[80], cmd[80];
        snprintf(status, sizeof status, "%s/status", dir); snprintf(track, sizeof track, "%s/track", dir); snprintf(cmd, sizeof cmd, "%s/cmd", dir);
        mkdir(dir, 0700); remove(cmd); assert(!mkfifo(cmd, 0600));
        struct { static void Put(const char* name, const char* text) { FILE* f = fopen(name, "w"); assert(f); fputs(text, f); fclose(f); } } files;
        ui23_state s;
        ReadSpotify(&s); assert(s.spotify == UI23_SP_OFF && !*s.spotify_title);
        files.Put(status, "no-network\n"); files.Put(track, "Can\xc3\xa7\xc3\xa3o \nArtista \n");
        ReadSpotify(&s); assert(s.spotify == UI23_SP_NO_NETWORK && !*s.spotify_title);
        files.Put(status, "playing\n");
        ReadSpotify(&s); assert(s.spotify == UI23_SP_PLAYING && !strcmp(s.spotify_title, "Can\xc3\xa7\xc3\xa3o") && !strcmp(s.spotify_artist, "Artista"));
        char big[200]; memset(big, 'a', 94); strcpy(big + 94, "\xc3\xa7\xc3\xa7\nB\n"); files.Put(track, big);
        ReadSpotify(&s); assert(strlen(s.spotify_title) == 94 && !strcmp(s.spotify_artist, "B"));
        files.Put(status, "something else\n"); ReadSpotify(&s); assert(s.spotify == UI23_SP_OFF);
        assert(!OrderSpotify(0));                        // nobody reads: refused, no wait
        const int reader = open(cmd, O_RDWR | O_NONBLOCK); char got[4] = "";
        EXPECT(Do(UI23_DO_SPOTIFY, -1), ""); EXPECT(Do(UI23_DO_SPOTIFY, 0), ""); EXPECT(Do(UI23_DO_SPOTIFY, 1), "");
        assert(read(reader, got, 3) == 3 && !strcmp(got, "bpn"));
        close(reader); remove(status); remove(track); remove(cmd); rmdir(dir);
    }

    // The lists of the phone over Bluetooth.
    {
        VBTProxy* bt = VBTProxy::Instance();
        const BtState saved = bt->state;
        struct { static void Row(uint8_t* r, unsigned i, bool folder, const char* name) {
            r[0] = static_cast<uint8_t>(i + 1); r[8] = folder ? 0 : 1; r[10] = 0x6a;
            r[12] = static_cast<uint8_t>(strlen(name)); memcpy(r + 14, name, strlen(name)); r[272] = static_cast<uint8_t>(i); } } rows;
        bt->state = BtState();
        EXPECT(Do(UI23_DO_LIBRARY, UI23_LIB_OPEN), ""); assert(seen.library != UI23_LIB_LOADING);   // no phone
        bt->state.connected[0].id = 3; bt->state.connected[0].services = kBtProfileA2dp;
        bt->state.browse_connection = 0;
        EXPECT(Do(UI23_DO_LIBRARY, UI23_LIB_OPEN), ""); assert(seen.library == UI23_LIB_NONE);
        bt->state.browse_connection = 2;
        EXPECT(Do(UI23_DO_LIBRARY, UI23_LIB_OPEN), "bt 116;bt 30;"); assert(seen.library == UI23_LIB_LOADING);
        const uint8_t seven[4] = {7, 0, 0, 0};
        Ui23BtBrowse(0x1f, 0x2e, seven, 4);
        std::vector<uint8_t> list(0x680); list[0] = 6;
        for (unsigned i = 0; i < 6; ++i) rows.Row(&list[4 + 0x114 * i], i, i == 0, i ? "Faixa" : "Playlists");
        Ui23BtBrowse(0x1f, 0x0f, &list[0], 0x67f); Ui23BtBrowse(0x1f, 0x0f, NULL, 0x680);
        now += 200; Ui23CommandTick(); assert(seen.library == UI23_LIB_LOADING);           // malformed
        Ui23BtBrowse(0x1f, 0x0f, &list[0], 0x680);
        now += 200; Ui23CommandTick();
        assert(seen.library == UI23_LIB_READY && seen.library_total == 7 && !seen.library_first && !seen.library_depth);
        assert(seen.library_rows[0].kind == UI23_ROW_FOLDER && !strcmp(seen.library_rows[0].text, "Playlists") &&
               seen.library_rows[1].kind == UI23_ROW_TRACK);
        EXPECT(Do(UI23_DO_LIBRARY, UI23_LIB_ROWS, 7), ""); EXPECT(Do(UI23_DO_LIBRARY, UI23_LIB_ROWS, -1), "");
        EXPECT(Do(UI23_DO_LIBRARY, UI23_LIB_ROWS, 4), "bt 132;"); assert(seen.library_rows[2].kind == UI23_ROW_EMPTY);
        std::vector<uint8_t> window(0x8ac); window[0] = 3; window[0x8a8] = 3; window[0x8a4] = 3;
        for (unsigned i = 0; i < 3; ++i) rows.Row(&window[4 + 0x114 * i], i + 4, false, "Fim");
        Ui23BtBrowse(0x20, 0x82, &window[0], 0x8ac);
        now += 200; Ui23CommandTick(); assert(seen.library_rows[2].kind == UI23_ROW_EMPTY);  // another window
        window[0x8a4] = 4; Ui23BtBrowse(0x20, 0x82, &window[0], 0x8ac);
        now += 200; Ui23CommandTick(); assert(seen.library_first == 4 && !strcmp(seen.library_rows[2].text, "Fim"));
        EXPECT(Do(UI23_DO_LIBRARY, UI23_LIB_CHOOSE, 9), "");
        VAudioProxy::Instance()->mode = 8;
        EXPECT(Do(UI23_DO_LIBRARY, UI23_LIB_CHOOSE, 6), "bt 133;bt 75;");
        EXPECT(Do(UI23_DO_LIBRARY, UI23_LIB_UP), "");                                       // already at the root
        EXPECT(Do(UI23_DO_LIBRARY, UI23_LIB_CHOOSE, 0), "bt 133;bt 31;"); assert(seen.library == UI23_LIB_LOADING);
        now += 9000; Ui23CommandTick(); assert(seen.library == UI23_LIB_NONE);               // no answer
        EXPECT(Do(UI23_DO_LIBRARY, UI23_LIB_CLOSE), "bt 116;"); EXPECT(Do(UI23_DO_LIBRARY, UI23_LIB_CLOSE), "");
        Ui23BtBrowse(0x1f, 0x2e, seven, 4); now += 200; Ui23CommandTick(); assert(seen.library == UI23_LIB_CLOSED);
        bt->state = saved;
    }

    // Preferences go to the named file only.
    EXPECT(Do(UI23_DO_STORE), "");
    FILE* f = fopen(path, "rb"); assert(f); assert(fgetc(f) == 7); fclose(f); remove(path);
    unsetenv("UI23_PREFERENCES_FILE");
    EXPECT(Do(UI23_DO_STORE), "");
    f = fopen(path, "rb"); assert(!f);
    // A busy display never blocks and never loses the order.
    lockable = false; pending.command = UI23_DO_MUTE; calls.clear(); now += 500;
    Ui23CommandTick(); assert(calls.empty() && pending.command == UI23_DO_MUTE);
    printf("OK: UI23 orders, unknown values, limits, station list and preferences\n");
    return 0;
}
