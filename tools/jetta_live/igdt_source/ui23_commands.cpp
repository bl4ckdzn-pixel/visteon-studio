// See ui23_commands.h. Reads the proxies, reports a copy to the renderer and
// carries out the orders that a real tap queued there.
#include "ui23_commands.h"
#include "ui23_display.h"
#include "command23.h"
#include "ui23_carlink.h"
#include "ui23_mirror.h"
#include "ui23_spotify.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#ifdef UI23_COMMANDS_TEST
#include "test_commands_host.h"
#else
#include "control_logic/subsystem/amfm/vamfmproxy.h"
#include "control_logic/subsystem/appconnect/vappconnectproxy.h"
#include "control_logic/subsystem/audio/vaudioproxy.h"
#include "control_logic/subsystem/bap/vbapproxy.h"
#include "control_logic/subsystem/bt/bt_browse.h"
#include "control_logic/subsystem/bt/vbtproxy.h"
#include "control_logic/subsystem/diag/vdiagproxy.h"
#include "control_logic/subsystem/display/vdisplayproxy.h"
#include "control_logic/subsystem/media/vmediaproxy.h"
#include "control_logic/subsystem/phase3_stubs.h"
#include "control_logic/subsystem/power/vpowerproxy.h"
#include "control_logic/subsystem/pss/vpssproxy.h"
#include "control_logic/subsystem/system_time_calendar/vsystemtimecalendarproxy.h"
#include "display/page/media/media_format.h"
#include "display/page/tuner/tuner_format.h"
#include "display/page/tuner/vtunerdata.h"
#endif

namespace {
const unsigned kSeatPopupMs = 4000;
const unsigned kSampleMs = 200, kIdleMs = 1000, kOrdersPerTick = 4;

class Guard {
public:
    const bool held;
    Guard() : held(Ui23LockDisplay()) {}
    ~Guard() { if (held) Ui23UnlockDisplay(); }
private:
    Guard(const Guard&);
    Guard& operator=(const Guard&);
};

// ---- station list, written by the VMF thread ----
pthread_mutex_t g_listLock = PTHREAD_MUTEX_INITIALIZER;
struct Station { unsigned khz; char name[9]; };
Station g_stations[UI23_STATIONS];
int g_stationCount = -1;
bool g_stationsAsked;

void AskStations() {
    pthread_mutex_lock(&g_listLock);
    g_stationCount = -1;
    g_stationsAsked = true;
    pthread_mutex_unlock(&g_listLock);
}

// ---- phone on the USB port, written by the VMF thread ----
pthread_mutex_t g_linkLock = PTHREAD_MUTEX_INITIALIZER;
int g_linkKind = -1;           // as ui23_state::usb_phone
uint8_t g_linkApps;            // connect_mgr's bits, see Ui23PhoneLink
std::string g_linkName;
unsigned g_linkSerial;         // one per plug or unplug

// ---- small helpers ----
void Copy(char* out, size_t size, const std::string& text) {
    size_t n = text.size() < size - 1 ? text.size() : size - 1;
    // Never leave half of a UTF-8 character at the end.
    if (n < text.size()) while (n && (static_cast<unsigned char>(text[n]) & 0xc0) == 0x80) --n;
    memcpy(out, text.data(), n);
    out[n] = 0;
}
void CopyBytes(char* out, size_t size, const uint8_t* text, unsigned length, unsigned capacity) {
    if (length > capacity) length = capacity;
    unsigned n = 0;
    while (n < length && text[n]) ++n;
    Copy(out, size, std::string(reinterpret_cast<const char*>(text), n));
}
int Kilometres(unsigned value, bool miles) {
    return static_cast<int>(miles ? (static_cast<uint64_t>(value) * 1609 + 500) / 1000 : value);
}
int BankOf(uint8_t band) {               // VTunerMainPage's kBandBank
    static const int bank[6] = {0, 1, 2, 0, 1, 2};
    return band < 6 ? bank[band] : 0;
}
bool Seeking(uint8_t s) { return s == 2 || s == 3; }
bool Scanning(uint8_t s) { return s == 6 || s == 7 || s == 8; }
bool CallChannel(uint8_t mode) { return mode == 9 || mode == 0x0e || mode == 0x11; }

const struct { ui23_source source; int channel, device; } kSources[] = {
    {UI23_SRC_FM, 1, -1}, {UI23_SRC_AM, 2, -1}, {UI23_SRC_CD, 3, 0}, {UI23_SRC_USB, 5, 2},
    {UI23_SRC_SD, 7, 3}, {UI23_SRC_IPOD, 6, 1}, {UI23_SRC_BT, 8, 5}, {UI23_SRC_AUX, 4, 4}};
const unsigned kSourceCount = sizeof kSources / sizeof *kSources;

// UI23 mode -> code of the factory profile page and index in fpaProfiles.
const struct { ui23_mode mode; uint8_t code, offered; } kProfiles[] = {
    {UI23_ECO, 5, 3}, {UI23_COMFORT, 1, 0}, {UI23_NORMAL, 2, 1}, {UI23_SPORT, 3, 2},
    {UI23_INDIVIDUAL, 7, 6}};
const unsigned kProfileCount = sizeof kProfiles / sizeof *kProfiles;

// UI23 language -> HMI language, and its keyboard slot (-1 always present).
const struct { int hmi, keyboard; } kLanguages[3] = {{2, 1}, {0, -1}, {4, 0}};

// Devices found by the last search, in the order the page shows them.
std::vector<BtDevice> g_found;

bool Ignition() { return VPowerProxy::Instance()->GetIgnitionStatus() != 0; }
// VCarMfaPage::CheckOperable(2): the same conditions as its reset buttons.
bool TripClears(const CarStatus& car) {
    return car.fsg[0x1b].status > 1 && !(car.drivingLock && !VDiagProxy::Instance()->AdaptationBit(0x0a, 1));
}

#include "ui23_library.h"

// ---- state ----
void ReadAudio(ui23_state* s) {
    VAudioProxy* audio = VAudioProxy::Instance();
    for (unsigned i = 0; i < UI23_AUDIO_VALUES; ++i)
        s->audio[i] = audio->GetSetting(static_cast<uint8_t>(i));
    // The proxy starts with zeros. Balance, fader and the three tones rest
    // at 9, so zero in all five means that the amplifier has not answered.
    if (!s->audio[0x0b] && !s->audio[0x0c] && !s->audio[0x0e] && !s->audio[0x0f] && !s->audio[0x10])
        for (unsigned i = 0; i < UI23_AUDIO_VALUES; ++i) s->audio[i] = -1;
    const uint8_t mode = audio->GetAudioMode();
    s->source = UI23_SRC_NONE;
    s->devices = 1u << UI23_SRC_FM | 1u << UI23_SRC_AM;
    for (unsigned i = 0; i < kSourceCount; ++i) {
        if (mode == kSources[i].channel) s->source = kSources[i].source;
        if (kSources[i].device >= 0 && audio->IsMediaDeviceAvailable(kSources[i].device))
            s->devices |= 1u << kSources[i].source;
    }
}

void ReadTuner(ui23_state* s) {
    VAMFMProxy* amfm = VAMFMProxy::Instance();
    const uint8_t tuner = amfm->GetTunerState();
    s->seek_mode = amfm->GetSeekModeType();
    s->seeking = Seeking(tuner);
    s->scanning = Scanning(tuner);
    VTunerData* data = VTunerData::Instance();
    if (data->HasStationInfo()) {
        uint8_t info[kAmfmStatusLen], presets[kAmfmPresetsLen];
        data->GetStationInfo(info);
        data->GetPresets(presets);
        const uint8_t band = info[kAmfmStatusBand];
        if (band < 6) {
            s->bank = BankOf(band);
            s->preset = info[kAmfmStatusPreset];
            unsigned stored = 0;
            for (int i = 0; i < UI23_PRESETS; ++i) {
                const unsigned f = TunerPresetFreq(presets, band, i);
                s->presets[i] = band < 3 ? f * 10 : f;
                stored |= f;
            }
            // The matrix is all zero until its first report. An empty radio
            // looks the same, so only a stored station proves it arrived.
            s->presets_known = stored != 0;
        }
    }
    pthread_mutex_lock(&g_listLock);
    s->station_count = g_stationCount;
    for (int i = 0; i < g_stationCount; ++i) {
        s->stations[i].khz = g_stations[i].khz;
        memcpy(s->stations[i].name, g_stations[i].name, sizeof g_stations[i].name);
    }
    pthread_mutex_unlock(&g_listLock);
}

void ReadMedia(ui23_state* s, const BtState& bt) {
    if (s->source == UI23_SRC_BT) {
        s->playing = bt.IsPlaying();
        s->shuffle = bt.shuffle_supported ? bt.shuffle > 1 : -1;
        s->repeat = bt.repeat_supported ? bt.repeat > 1 : -1;
        s->elapsed = static_cast<int>(bt.elapsed_ms / 1000);
        s->total = static_cast<int>(bt.duration_ms / 1000);
        Copy(s->title, sizeof s->title, bt.title);
        Copy(s->artist, sizeof s->artist, bt.artist);
        Copy(s->album, sizeof s->album, bt.album);
        return;
    }
    if (s->source != UI23_SRC_CD && s->source != UI23_SRC_USB && s->source != UI23_SRC_SD &&
        s->source != UI23_SRC_IPOD) return;
    VMediaProxy* media = VMediaProxy::Instance();
    MediaPlayTime time;
    memset(&time, 0, sizeof time);
    if (media->GetMediaPlayTime(&time)) {
        s->playing = time.playing == 1;
        s->elapsed = static_cast<int>(time.elapsed_seconds);
        s->total = static_cast<int>(time.total_seconds);
    }
    int mix = -1, repeat = -1;
    if (MediaPlayModeIndices(media->GetAutoMode(), &mix, &repeat)) {
        s->shuffle = mix < 0 ? -1 : mix != 0;
        s->repeat = repeat < 0 ? -1 : repeat != 0;
    }
    s->folders = media->GetSubfolderScope() != 0;
    MediaTagInfo tags;
    memset(&tags, 0, sizeof tags);
    if (media->GetMediaTagInfo(&tags)) {
        CopyBytes(s->title, sizeof s->title, tags.title, tags.title_len, sizeof tags.title);
        CopyBytes(s->artist, sizeof s->artist, tags.artist, tags.artist_len, sizeof tags.artist);
        CopyBytes(s->album, sizeof s->album, tags.album, tags.album_len, sizeof tags.album);
    }
    if (!s->title[0]) {
        MediaNameInfo name;
        memset(&name, 0, sizeof name);
        if (media->GetMediaNameInfo(&name))
            CopyBytes(s->title, sizeof s->title, name.file, name.file_len, sizeof name.file);
    }
}

void ReadPhoneLink(ui23_state* s) {
    pthread_mutex_lock(&g_linkLock);
    const int kind = g_linkKind;
    const uint8_t apps = g_linkApps;
    const std::string name = g_linkName;
    const unsigned serial = g_linkSerial;
    pthread_mutex_unlock(&g_linkLock);
    s->usb_phone = kind;
    s->carplay = VCarPlayProxy::Instance()->Ui23Session().Now();
    Copy(s->usb_name, sizeof s->usb_name, name);
    const VAppConnectProxy* link = VAppConnectProxy::Instance();
    const int region = link->GetRegionMode();
    if (kind < 2 || (region != 1 && region != 2)) return;
    uint8_t carplay = 0, mirror = 0, other = 0;
    link->GetAvailableApps(&other, &carplay, &mirror);
    // Only this getter has Android Auto, and it logs every call: once per phone.
    static unsigned asked;
    static uint8_t android;
    if (kind == 3 && region == 2 && asked != serial) {
        uint8_t c = 0, m = 0;
        link->GetFMAvailableAppRow(&android, &c, &m);
        asked = serial;
    }
    if (kind == 3 && region == 2 && android && (apps & 0x01)) s->usb_apps |= 1;
    if (kind == 2 && carplay && (apps & 0x02)) s->usb_apps |= 2;
    if (kind == 3 && mirror && (apps & 0x04)) s->usb_apps |= 4;
}

void ReadPhone(ui23_state* s, const BtState& bt) {
    s->bt_power = bt.powered;
    s->bt_visible = bt.discoverable;
    s->bt_searching = bt.searching;
    Copy(s->bt_name, sizeof s->bt_name, bt.friendly_name);
    const BtDevice* phone = bt.Connected(kBtProfileHfp);
    if (phone) Copy(s->phone, sizeof s->phone, phone->name);
    s->call = 0;
    const BtCall* call = bt.IncomingCall();
    if (call) s->call = 1;
    else if ((call = bt.CurrentCall()) != 0) s->call = 2;
    if (call) Copy(s->caller, sizeof s->caller, call->name.empty() ? call->number : call->name);
    const BtDevice* audio = bt.Connected(kBtProfileA2dp);
    for (size_t i = 0; i < bt.paired.size() && s->paired_count < UI23_NAMES; ++i) {
        ui23_name* out = &s->paired[s->paired_count++];
        out->id = bt.paired[i].id;
        out->connected = (phone && phone->id == out->id) || (audio && audio->id == out->id);
        Copy(out->text, sizeof out->text, bt.paired[i].name);
    }
    g_found = bt.discovered;
    for (size_t i = 0; i < g_found.size() && s->found_count < UI23_NAMES; ++i) {
        ui23_name* out = &s->found[s->found_count++];
        out->id = static_cast<uint8_t>(i);      // the list position, not a bus id
        out->connected = 0;
        Copy(out->text, sizeof out->text, g_found[i].name);
    }
}

void ReadSetup(ui23_state* s) {
    VDisplayProxy* display = VDisplayProxy::Instance();
    VPSSProxy* setup = VPSSProxy::Instance();
    const int language = display->GetLanguage();
    for (int i = 0; i < 3; ++i) {
        if (language == kLanguages[i].hmi) s->language = i;
        // 2: always present, or in use as the interface language.
        s->keyboard[i] = kLanguages[i].keyboard < 0 || language == kLanguages[i].hmi ? 2 :
                         setup->GetSpellerLanguage(static_cast<unsigned>(kLanguages[i].keyboard));
    }
    s->touch_tone = display->GetTouchTone();
    const uint8_t light = setup->GetSetupField(kSetupBrightness);
    if (light < 5) s->backlight = light;
    for (unsigned i = 0; i < 6; ++i) s->units[i] = VBAPProxy::Instance()->GetUnit(i);
    const Calendar c = VSystemTimeCalendarProxy::Instance()->GetCalendar();
    if (c.time_state) {
        s->hour = c.hour;
        s->minute = c.minute;
        s->clock12 = c.twelve_hour;
        s->time_editable = c.time_state == 2;
    }
    if (c.date_state && Calendar::ValidDate(c.year, c.month, c.day)) {
        s->day = c.day;
        s->month = c.month;
        s->year = c.year;
        s->date_editable = c.date_state == 2;
    }
}

int Temperature(const uint8_t raw[3]) {
    const unsigned value = raw[0] * 256u + raw[1];
    if (!value) return -1;                // initial value, nothing reported
    if (raw[2] == 1 && value <= 5000) return -1000;
    if (raw[2] == 1) return static_cast<int>(((static_cast<int>(value) - 3200) * 5 + 45) / 90);
    if (value <= 1000) return -1000;
    if (value >= 0xdde) return 1000;
    return static_cast<int>((value + 5) / 10);
}

int Economy(const CarStatus::Trip& t) {
    if (!t.consumption || t.consumption == 0xffff) return -1;
    if (t.unit == 0) return static_cast<int>((10000u + t.consumption / 2) / t.consumption);
    return t.unit == 1 ? t.consumption : -1;   // l/h and the two mpg are not comparable
}

int Service(const CarStatus::Service& v, bool distance) {
    if (v.status == 3) return 0;               // overdue
    if (v.status != 2) return -1;
    return distance ? Kilometres(v.value, v.unit == 1) : static_cast<int>(v.value);
}

void ReadCar(ui23_state* s) {
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (car.fsg[0x20].status && car.fsg[0x21].status) {
        s->service_km = Service(car.service[0], true);
        s->service_days = Service(car.service[1], false);
    }
    if (car.fsg[0x1e].status && car.fsg[0x1f].status) {
        s->oil_km = Service(car.service[2], true);
        s->oil_days = Service(car.service[3], false);
    }
    if (!Ignition()) return;
    const unsigned function[3] = {0x19, 0x18, 0x17};
    for (int i = 0; i < 3; ++i) {
        const CarStatus::Trip& t = car.trip[i];
        s->trip_ready[i] = car.tripEnabled[i] && car.fsg[function[i]].status != 1 && t.received;
        s->trip[i].km10 = s->trip[i].minutes = s->trip[i].kmh = s->trip[i].km_l10 = -1;
        if (!s->trip_ready[i]) continue;
        if (i != 1 && TripClears(car)) s->trip_reset |= 1 << i;
        s->trip[i].km10 = Kilometres(t.distance, t.distanceUnit == 1);
        s->trip[i].minutes = static_cast<int>(t.minutes);
        s->trip[i].kmh = (Kilometres(t.speed, t.speedUnit == 1) + 5) / 10;
        s->trip[i].km_l10 = Economy(t);
    }
    if (car.range && car.range < 0xfffe && car.fsg[0x1a].status != 1 &&
        VDiagProxy::Instance()->AdaptationBit(0x0a, 0))
        s->range_km = Kilometres(car.range, car.rangeUnit == 1);
    s->profile_ready = VBAPProxy::Instance()->IsFpaAvailable() && !car.drivingLock;
    for (unsigned i = 0; i < kProfileCount; ++i) {
        if (car.fpaProfiles[kProfiles[i].offered]) s->profiles |= 1u << kProfiles[i].mode;
        if (s->profile_ready && car.drivingProfile == kProfiles[i].code) s->profile = kProfiles[i].mode;
    }
    s->temp10[0] = Temperature(car.climTempLeft);
    s->temp10[1] = Temperature(car.climTempRight);
    s->climate_ready = car.climFuncMaster && s->temp10[0] != -1;
    if (s->climate_ready) {
        s->climate_power = car.climMaster == 0;
        s->climate_sync = car.climSync != 0;
        // Windscreen, dash, feet and mode, in the order that the factory page
        // reads them (0x00273420..0x0027452c). It never reads the fifth byte.
        s->automatic = car.climZoneLeft[3] == 3;
        s->flow = (car.climZoneLeft[0] ? 4 : 0) | (car.climZoneLeft[1] ? 1 : 0) |
                  (car.climZoneLeft[2] ? 2 : 0);
        for (int i = 0; i < 5; ++i) s->climate_raw[i] = car.climZoneLeft[i];
    }
    // The heater halves of the factory popup: left 0x52, right 0x4f.
    const uint8_t level[2] = {car.climSeatRR, car.climSeatFL};
    const bool offered[2] = {car.climSeatFunc[0] != 0, car.climSeatFunc[2] != 0};
    for (int i = 0; i < 2; ++i) {
        s->seat_ready[i] = offered[i] && level[i] <= 3;
        if (s->seat_ready[i]) s->seat[i] = level[i];
    }
}

void ReadState(ui23_state* s) {
    memset(s, 0xff, sizeof *s);
    s->devices = s->profiles = 0;
    memset(s->presets, 0, sizeof s->presets);
    memset(s->stations, 0, sizeof s->stations);
    memset(s->title, 0, sizeof s->title);
    memset(s->artist, 0, sizeof s->artist);
    memset(s->album, 0, sizeof s->album);
    memset(s->phone, 0, sizeof s->phone);
    memset(s->bt_name, 0, sizeof s->bt_name);
    memset(s->caller, 0, sizeof s->caller);
    memset(s->paired, 0, sizeof s->paired);
    memset(s->found, 0, sizeof s->found);
    memset(s->trip_ready, 0, sizeof s->trip_ready);
    memset(s->seat_ready, 0, sizeof s->seat_ready);
    s->presets_known = s->paired_count = s->found_count = 0;
    s->time_editable = s->date_editable = s->profile_ready = s->climate_ready = 0;
    s->trip_reset = 0;
    s->usb_apps = 0;
    memset(s->usb_name, 0, sizeof s->usb_name);
    ReadPhoneLink(s);
    const BtState bt = VBTProxy::Instance()->GetState();
    ReadAudio(s);
    ReadTuner(s);
    ReadMedia(s, bt);
    ReadPhone(s, bt);
    ReadSetup(s);
    ReadCar(s);
    ReadSpotify(s);
    ReadMirror(s);
    ReadLibrary(s, bt);
}

// ---- orders ----
// VCarMfaPage 0x002971ac: 1 since start, 2 long term, nothing since refuelling.
void ResetTrip(int memory) {
    if ((memory != 0 && memory != 2) || !Ignition()) return;
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (!car.tripEnabled[memory] || !TripClears(car)) return;
    VBAPProxy::Instance()->OnSetBAPResetDriveData(memory == 0 ? 1 : 2);
}

void StopTuner() {
    VAMFMProxy* amfm = VAMFMProxy::Instance();
    const uint8_t s = amfm->GetTunerState();
    if (Scanning(s)) amfm->OnScanStopOpera();
    if (Seeking(s)) amfm->OnSeekStopOpera();
}

void SelectSource(int source) {
    VAudioProxy* audio = VAudioProxy::Instance();
    if (CallChannel(audio->GetAudioMode())) return;
    for (unsigned i = 0; i < kSourceCount; ++i) {
        if (kSources[i].source != source) continue;
        if (kSources[i].device >= 0 && !audio->IsMediaDeviceAvailable(kSources[i].device)) return;
        if (kSources[i].device < 0) {
            VAMFMProxy* amfm = VAMFMProxy::Instance();
            amfm->OnGetSeekmodeOpera();
            amfm->OnStationListTypeOpera(source == UI23_SRC_AM ? 1 : 0);
            AskStations();
        }
        // SetAudioMediaChannelForMediaPage without its last step, which
        // would replace this page with the factory media page.
        audio->SetTargetPrimaryAudioChannel(kSources[i].channel);
        audio->InsertAudioMode(static_cast<uint8_t>(kSources[i].channel));
        if (kSources[i].device >= 0) VMediaProxy::Instance()->clearMediaData(0);
        return;
    }
}

void Preset(int index, bool store) {
    if (index < 0 || index >= UI23_PRESETS || !VTunerData::Instance()->HasStationInfo()) return;
    uint8_t info[kAmfmStatusLen];
    VTunerData::Instance()->GetStationInfo(info);
    VAMFMProxy* amfm = VAMFMProxy::Instance();
    const bool other = index / 5 != BankOf(info[kAmfmStatusBand]);
    if (store) {
        VAudioProxy::Instance()->onSetBeepCmd();
        amfm->OnPrestSetOpera(static_cast<char>(index));
        StopTuner();
        return;
    }
    StopTuner();
    if (other) amfm->OnBandModeOpera(index / 5 + 1);
    amfm->OnPrestCallOpera(static_cast<char>(index));
}

void Seek(int direction) {
    VAMFMProxy* amfm = VAMFMProxy::Instance();
    if (Scanning(amfm->GetTunerState())) { amfm->OnScanStopOpera(); return; }
    if (Seeking(amfm->GetTunerState())) { amfm->OnSeekStopOpera(); return; }
    // As on the factory page: mode 0 seeks, 1 and 2 step through the list.
    if (amfm->GetSeekModeType() != 0) {
        if (direction < 0) amfm->OnStationOrPresetPreviousOpera();
        else amfm->OnStationOrPresetNextOpera();
    } else if (direction < 0) amfm->OnSeekDnOpera();
    else amfm->OnSeekUpOpera();
}

void Skip(bool next) {
    VAudioProxy* audio = VAudioProxy::Instance();
    if (audio->GetAudioMode() == 8) {
        if (!VBTProxy::Instance()->SendCommand(BtMakeCommand(next ? 0x15 : 0x14))) return;
        if (!VPowerProxy::Instance()->GetECallMuteStatus() && audio->GetHmiMute() == 1) audio->onSetUnMuteCmd();
    } else if (next) VMediaProxy::Instance()->OnNextOpera();
    else VMediaProxy::Instance()->OnPreviousOpera();
}

void PlayMode(bool shuffle) {
    if (VAudioProxy::Instance()->GetAudioMode() != 8) {
        if (shuffle) VMediaProxy::Instance()->OnShuffleOpera();
        else VMediaProxy::Instance()->OnRepeatOpera();
        return;
    }
    const BtState bt = VBTProxy::Instance()->GetState();
    const BtCommand command = shuffle ? BtCyclePlayerMode(3, bt.shuffle, bt.shuffle_supported)
                                      : BtCyclePlayerMode(2, bt.repeat, bt.repeat_supported);
    if (!command.empty()) VBTProxy::Instance()->SendCommand(command);
}

void Connect(int id, bool found) {
    VBTProxy* bt = VBTProxy::Instance();
    if (!bt->GetState().powered || id < 0) return;
    const uint16_t profile = kBtProfileHfp | kBtProfileAvrcp;
    if (!found) { bt->RequestConnect(static_cast<uint8_t>(id), profile); return; }
    if (static_cast<size_t>(id) < g_found.size()) bt->SendCommand(BtConnectCommand(g_found[id], profile));
}

void Dial(const char* text) {
    std::string number;
    for (const char* p = text; *p && number.size() < 31; ++p) {
        if ((*p >= '0' && *p <= '9') || *p == '*' || *p == '#' || (*p == '+' && number.empty())) number += *p;
        else return;
    }
    const BtState bt = VBTProxy::Instance()->GetState();
    if (number.empty() || !bt.Connected(kBtProfileHfp) || bt.CurrentCall() || bt.IncomingCall()) return;
    VBTProxy::Instance()->SendCommand(BtDialCommand(number));
}

void Answer(bool accept) {
    VBTProxy* bt = VBTProxy::Instance();
    const BtState state = bt->GetState();
    if (const BtCall* call = state.IncomingCall()) bt->SendCommand(BtIncomingCallCommand(call->state, accept));
    else if (!accept && state.CurrentCall()) bt->SendCommand(BtMakeCommand(0x0c));
}

void SetLanguage(int language) {
    if (language < 0 || language > 2) return;
    // The factory list offers Portuguese and Spanish in this region only.
    if (language != 1 && VAppConnectProxy::Instance()->GetRegionMode() != 2) return;
    VDisplayProxy::Instance()->ApplyRegion(kLanguages[language].hmi);
}

void SetUnit(int row, int code) {
    static const int codes[6] = {2, 2, 2, 3, 4, 3};
    if (row < 0 || row > 5 || code < 0 || code >= codes[row]) return;
    VBAPProxy::Instance()->SetUnit(static_cast<unsigned>(row), static_cast<uint8_t>(code));
}

void SetClock(const ui23_order& o) {
    VSystemTimeCalendarProxy* proxy = VSystemTimeCalendarProxy::Instance();
    Calendar c = proxy->GetCalendar();
    if (o.command == UI23_DO_CLOCK12) {
        if (c.format_state != 2) return;
        c.twelve_hour = o.a != 0;
        proxy->SendTimeDateFormatToBap(c);
        return;
    }
    if (o.b != 1 && o.b != -1) return;
    if (o.command == UI23_DO_TIME) {
        if (c.time_state != 2 || o.a < 0 || o.a > 1) return;
        c.StepTime(o.a, o.b);
        proxy->SendTimeValueToBap(c);
        return;
    }
    static const int order[3][3] = {{0, 1, 2}, {2, 1, 0}, {1, 0, 2}};
    if (c.date_state != 2 || c.date_format < 0 || c.date_format > 2) return;
    for (int column = 0; column < 3; ++column) {
        if (order[c.date_format][column] != o.a) continue;
        c.StepDate(column, o.b);
        proxy->SendDateValueToBap(c);
        return;
    }
}

// ---- CarPlay ----
const uint8_t kCarPlayChannel = 12;
const int kReversingPage = 14;

// The same conditions as the factory popup 156: a phone that connect_mgr
// offers for CarPlay. The driver has already agreed to lose Bluetooth.
void CarPlay(bool open) {
    Ui23CarPlay& session = VCarPlayProxy::Instance()->Ui23Session();
    if (!open) { session.Hide(); return; }
    ui23_state s;
    memset(&s, 0, sizeof s);
    ReadPhoneLink(&s);
    if (s.usb_phone != 2 || !(s.usb_apps & 2)) return;
    if (session.Now() != Ui23CarPlay::kHidden) {
        VBTProxy* bt = VBTProxy::Instance();          // 0x000c9d78
        const BtState state = bt->GetState();
        const BtDevice* phone = state.Connected(kBtProfileHfp);
        if (phone && phone->id) bt->OnBTDisConnectCmd(phone->id, kBtProfileHfp, 0);
    }
    session.Open(Ui23Clock());
}

// Every display tick: contacts for the phone, the reversing page and the
// sound channel that CarPlay asked for or gave back.
void CarPlayTick(uint64_t now) {
    Ui23CarPlay& session = VCarPlayProxy::Instance()->Ui23Session();
    struct { int kind, x, y; } contact[8];
    unsigned contacts = 0;
    {
        Guard guard;
        while (guard.held && contacts < 8 &&
               ui23_take_contact(&contact[contacts].kind, &contact[contacts].x, &contact[contacts].y)) ++contacts;
    }
    for (unsigned i = 0; i < contacts; ++i) session.Touch(contact[i].kind, contact[i].x, contact[i].y);
    pthread_mutex_lock(&g_linkLock);
    const bool phone = g_linkKind == 2;
    pthread_mutex_unlock(&g_linkLock);
    session.Tick(now, phone, VDisplayProxy::Instance()->GetCurDisplayPage() == kReversingPage);
    const Ui23CarPlay::Sound sound = session.TakeSound();
    if (sound == Ui23CarPlay::kNoChange) return;
    VAudioProxy* audio = VAudioProxy::Instance();
    if (sound == Ui23CarPlay::kTake) {
        audio->SetTargetPrimaryAudioChannel(kCarPlayChannel);
        audio->InsertAudioMode(kCarPlayChannel);
    } else {
        audio->RemoveAudioMode(kCarPlayChannel);
    }
    session.SoundDone(sound, true);
}

// The plane below the interface serves the reversing picture and CarPlay.
bool PlaneTaken() {
    const int carplay = VCarPlayProxy::Instance()->Ui23Session().Now();
    return VDisplayProxy::Instance()->GetCurDisplayPage() == kReversingPage ||
           carplay == Ui23CarPlay::kOpening || carplay == Ui23CarPlay::kShown;
}

// ---- OBD bridge on the USB port ----
Ui23CarLink g_carLink;
void CarLinkTick() {
    g_carLink.Start(Ui23Clock);
    for (int slot = 0; slot < Ui23CarLink::kSlots; ++slot) {
        uint8_t packet[CAR_PACKET];
        uint64_t time;
        if (!g_carLink.Take(slot, packet, &time)) continue;
        Guard guard;
        if (guard.held) ui23_car_link(packet, time);
    }
}

// The factory popup tells the climate unit when it closes. In its place UI23
// shows the change for the same four seconds, so it has to answer as well
// (0x002b8f88). Otherwise the unit would count the popup as open for good.
void SeatPopupTick(uint64_t now) {
    static uint64_t since;
    VBAPProxy* bap = VBAPProxy::Instance();
    const CarStatus car = bap->GetCarStatus();
    const bool left = car.climSeatPopup[0] != 0, right = car.climSeatPopup[2] != 0;
    if ((!left && !right) ||
        VDisplayProxy::Instance()->GetPopPageState(UI23_SEATS_POPUP) == VDisplayProxy::kPopShown) {
        since = 0;
        return;
    }
    if (!since) since = now;
    if (now - since < kSeatPopupMs) return;
    since = 0;
    uint32_t word = 0x0f0f0f04u;
    if (left) {
        word = car.climSeatPopup[1] ? 0x030f0204u : 0x0f0f0204u;
        bap->OnSetBAPClimateCMD(word, 0x0f);
    }
    if (right) {
        word = (word & 0xff00ffffu) | 0x00020000u;
        bap->OnSetBAPClimateCMD(word, car.climSeatPopup[3] ? 3 : 0x0f);
    }
    bap->ClearSeatPopupFlags();
}

void SelectProfile(int mode) {
    VBAPProxy* bap = VBAPProxy::Instance();
    const CarStatus car = bap->GetCarStatus();
    if (!bap->IsFpaAvailable() || car.drivingLock) return;
    for (unsigned i = 0; i < kProfileCount; ++i)
        if (kProfiles[i].mode == mode && car.fpaProfiles[kProfiles[i].offered])
            bap->OnsetBapSelectProfile(kProfiles[i].code);
}

void SeatHeater(int side, int level) {
    if (side < 0 || side > 1 || level < 0 || level > 3 || !Ignition()) return;
    const CarStatus car = VBAPProxy::Instance()->GetCarStatus();
    if (!car.climSeatFunc[side ? 2 : 0]) return;
    VBAPProxy::Instance()->OnSetBAPClimateSeatHeaterLevel(side ? 4 : 3, static_cast<uint8_t>(level));
}

void SetAudio(int selector, int value) {
    VAudioProxy* audio = VAudioProxy::Instance();
    if (selector == 0) {
        // Active volume, scale 0..30. Operation 4 sets it: 0x0004af4c sends
        // 4 with the current level to hold it. Same guards as the knob
        // (VolumeKeySlot). One tap never raises it by more than five.
        if (VPowerProxy::Instance()->GetECallMuteStatus() || audio->GetVolumeFocus()) return;
        const int level = audio->GetSetting(0);
        if (value < 0 || value > 30 || level > 30) return;
        audio->SetSetting(0, value > level + 5 ? level + 5 : value);
        return;
    }
    // The rest: only what the factory sound pages offer.
    static const uint32_t kOffered = 1u << 2 | 1u << 3 | 1u << 6 | 1u << 7 | 1u << 8 | 1u << 9 |
                                     0x3fu << 0x0b | 1u << 0x1c;
    if (selector < 0 || selector > 0x1c || !(kOffered >> selector & 1) || value < 0 || value > 255) return;
    audio->SetSetting(static_cast<uint8_t>(selector), value);
}

// ---- preferences of the interface ----
// A plain file of the bench, named by the environment. The settings store
// and the persistent areas of the radio are never touched from here.
const char* PreferenceFile() {
    const char* path = getenv("UI23_PREFERENCES_FILE");
    return path && path[0] == '/' ? path : 0;
}
void Store() {
    const char* path = PreferenceFile();
    uint8_t data[UI23_PREFERENCES];
    unsigned size = 0;
    {
        Guard guard;
        if (guard.held) size = ui23_preferences(data);
    }
    if (!path || !size) return;
    const std::string temporary = std::string(path) + ".new";
    FILE* f = fopen(temporary.c_str(), "wb");
    if (!f) return;
    const bool written = fwrite(data, 1, size, f) == size;
    if (fclose(f) == 0 && written) rename(temporary.c_str(), path);
    else remove(temporary.c_str());
}
void Restore() {
    const char* path = PreferenceFile();
    FILE* f = path ? fopen(path, "rb") : 0;
    if (!f) return;
    uint8_t data[UI23_PREFERENCES];
    const size_t size = fread(data, 1, sizeof data, f);
    fclose(f);
    Guard guard;
    if (guard.held) ui23_restore_preferences(data, static_cast<unsigned>(size));
}

void Execute(const ui23_order& o) {
    VAudioProxy* audio = VAudioProxy::Instance();
    VAMFMProxy* amfm = VAMFMProxy::Instance();
    VMediaProxy* media = VMediaProxy::Instance();
    VBTProxy* bt = VBTProxy::Instance();
    switch (o.command) {
    case UI23_DO_NONE: break;
    case UI23_DO_AUDIO: SetAudio(o.a, o.b); break;
    case UI23_DO_MUTE: if (o.a) audio->onSetMuteCmd(); else audio->onSetUnMuteCmd(); break;
    case UI23_DO_SOURCE: SelectSource(o.a); break;
    case UI23_DO_SPOTIFY: OrderSpotify(o.a); break;
    // The reversing picture and CarPlay use the same plane and come first.
    case UI23_DO_MIRROR: OrderMirror(o.a == 1 && !PlaneTaken()); break;
    case UI23_DO_LIBRARY: OrderLibrary(o.a, o.b); break;
    case UI23_DO_PRESET: Preset(o.a, false); break;
    case UI23_DO_PRESET_SAVE: Preset(o.a, true); break;
    case UI23_DO_PRESET_CLEAR: amfm->OnDeletePresetAllOpera(); break;
    case UI23_DO_SEEK: Seek(o.a); break;
    case UI23_DO_STEP: StopTuner(); if (o.a) amfm->OnStepOpera(o.a); break;
    case UI23_DO_SCAN: StopTuner(); if (o.a) amfm->OnScanOpera(); break;
    case UI23_DO_SEEK_MODE: if (o.a == 1 || o.a == 2) amfm->OnSetSeekmodeOpera(o.a); break;
    case UI23_DO_TUNE:
        if (o.a < 522 || o.a > 10800) break;
        StopTuner();
        amfm->SetSettingFreq(static_cast<uint16_t>(o.a));
        amfm->OnSetFrequencyOpera();
        break;
    case UI23_DO_STATIONS:
        StopTuner();
        AskStations();
        amfm->OnGetStaionListInfoOpera();
        break;
    case UI23_DO_STATION:
        if (o.a >= 0 && o.a < UI23_STATIONS) amfm->OnStationListParamOpera(static_cast<uint8_t>(o.a + 1));
        break;
    case UI23_DO_PLAY: media->ControlHMIPlayMode(1, 1, false); break;
    case UI23_DO_PAUSE: media->ControlHMIPlayMode(0, 1, false); break;
    case UI23_DO_NEXT: Skip(true); break;
    case UI23_DO_PREVIOUS: Skip(false); break;
    case UI23_DO_SHUFFLE: PlayMode(true); break;
    case UI23_DO_REPEAT: PlayMode(false); break;
    case UI23_DO_FOLDERS: media->OnAutoModeScopeCmd(o.a != 0); break;
    case UI23_DO_EJECT:
        if (o.a == UI23_SRC_USB) media->OnUnmountOpera(1);
        else if (o.a == UI23_SRC_SD) media->OnUnmountOpera(2);
        else if (o.a == UI23_SRC_IPOD) media->OnUnmountOpera(4);
        break;
    case UI23_DO_POSITION: if (o.a >= 0) media->OnDirectSeekOpera(static_cast<uint32_t>(o.a)); break;
    case UI23_DO_BT_POWER: bt->SendCommand(BtPowerCommand(o.a != 0)); break;
    case UI23_DO_BT_VISIBLE: {
        const uint8_t visible = o.a != 0;
        bt->SendCommand(BtMakeCommand(0x30, &visible, 1));
        break;
    }
    case UI23_DO_BT_SEARCH: bt->StartSearch(); break;
    case UI23_DO_BT_CONNECT: Connect(o.a, o.b == 1); break;
    case UI23_DO_DIAL: Dial(o.text); break;
    case UI23_DO_ANSWER: Answer(true); break;
    case UI23_DO_HANG_UP: Answer(false); break;
    case UI23_DO_LANGUAGE: SetLanguage(o.a); break;
    case UI23_DO_UNIT: SetUnit(o.a, o.b); break;
    case UI23_DO_KEYBOARD:
        if (o.a >= 0 && o.a < 3 && kLanguages[o.a].keyboard >= 0 &&
            VDisplayProxy::Instance()->GetLanguage() != kLanguages[o.a].hmi)
            VPSSProxy::Instance()->SetSpellerLanguage(static_cast<unsigned>(kLanguages[o.a].keyboard), o.b != 0);
        break;
    case UI23_DO_TOUCH_TONE: VDisplayProxy::Instance()->SetTouchTone(o.a != 0); break;
    case UI23_DO_BACKLIGHT:
        if (o.a >= 0 && o.a < 5) VPSSProxy::Instance()->SetSetupField(kSetupBrightness, static_cast<uint8_t>(o.a));
        break;
    case UI23_DO_TIME: case UI23_DO_CLOCK12: case UI23_DO_DATE: SetClock(o); break;
    case UI23_DO_PROFILE: SelectProfile(o.a); break;
    case UI23_DO_PROFILE_RESET:
        if (VBAPProxy::Instance()->IsFpaAvailable()) VBAPProxy::Instance()->OnSetBAPResetIndividualProfile();
        break;
    case UI23_DO_TRIP_RESET: ResetTrip(o.a); break;
    case UI23_DO_SOUND_RESET: VPSSProxy::Instance()->ResetFactoryCategory(5); break;
    case UI23_DO_CARPLAY: CarPlay(o.a == 1); break;
    case UI23_DO_SEAT: SeatHeater(o.a, o.b); break;
    case UI23_DO_STORE: Store(); break;
    }
}
} // namespace

// connect_mgr 0xdb84 and the original handler 0x00349ef8 / 0x003474f4:
// 0xc8:0x01 = [0 plugged, 1 removed][0 media, 1 iOS, 2 Android][?][functions][?]
// functions: 0x01 Android Auto, 0x02 CarPlay, 0x04 MirrorLink.
// 0xc9:0x03 = name in 20 bytes, the answer to 0x82:0x02.
bool Ui23PhoneLink(uint8_t group, uint8_t event, const uint8_t* data, unsigned size) {
    if (!data) return false;
    bool ask = false;
    pthread_mutex_lock(&g_linkLock);
    if (group == 0xc8 && event == 1 && size >= 4 && data[0] <= 1 && data[1] <= 2) {
        g_linkName.clear();
        ++g_linkSerial;
        g_linkKind = data[0] ? 0 : data[1] + 1;
        g_linkApps = data[0] ? 0 : data[3];
        ask = !data[0];
    } else if (group == 0xc9 && event == 3 && g_linkKind > 0) {
        unsigned n = 0;
        while (n < size && n < 20 && data[n]) ++n;
        // The 20 bytes can end in the middle of a UTF-8 character.
        unsigned lead = n;
        while (lead && (data[lead - 1] & 0xc0) == 0x80) --lead;
        if (lead && data[lead - 1] >= 0xc0) {
            const unsigned need = data[lead - 1] >= 0xf0 ? 4 : data[lead - 1] >= 0xe0 ? 3 : 2;
            if (n - lead + 1 < need) n = lead - 1;
        }
        bool plain = true;
        for (unsigned i = 0; i < n; ++i) plain = plain && data[i] >= 32 && data[i] != 127;
        if (plain) g_linkName.assign(reinterpret_cast<const char*>(data), n);
    }
    pthread_mutex_unlock(&g_linkLock);
    return ask;
}

void Ui23BtBrowse(uint8_t group, uint8_t event, const uint8_t* data, unsigned size) {
    if (!data || size > 0xffff) return;
    pthread_mutex_lock(&g_libLock);
    // Only the answers this page asked for, as the factory page checks.
    const bool window = event == 0x82;
    const bool wanted = g_libState == UI23_LIB_LOADING || g_libState == UI23_LIB_READY;
    const bool ours = !window || (g_libWindow >= 0 && size == 0x8ac && data[0x8a4] + 256 * data[0x8a5] == g_libWindow);
    if (wanted && ours && g_lib.Apply(group, event, data, static_cast<uint16_t>(size))) {
        if (event == 0x2e) {
            g_libFirst = 0;
            g_libWindow = -1;
            if (!g_lib.total) g_libState = UI23_LIB_READY;
        } else if (event == 0x0f || window) {
            if (window) g_libWindow = -1;
            if (g_lib.total) g_libState = UI23_LIB_READY;
        }
    }
    pthread_mutex_unlock(&g_libLock);
}

void Ui23StationList(const uint8_t* data, unsigned size) {
    // [band 1 FM / 2 AM][header: active, count, ..., chunk at 11][12-byte records]
    if (!data || size < 13) return;
    const bool fm = data[0] == 1;
    const unsigned count = data[2], chunk = data[12];
    pthread_mutex_lock(&g_listLock);
    if (!count) {
        // An empty message also closes a list that was already received.
        if (g_stationsAsked && g_stationCount < 0) g_stationCount = 0;
    } else if (chunk == 1) {
        unsigned n = (size - 13) / 12;
        if (n > count) n = count;
        if (n > UI23_STATIONS) n = UI23_STATIONS;
        for (unsigned i = 0; i < n; ++i) {
            const uint8_t* record = data + 13 + 12 * i;
            const unsigned f = record[0] + 256u * record[1];
            g_stations[i].khz = fm ? f * 10 : f;
            memset(g_stations[i].name, 0, sizeof g_stations[i].name);
            for (int k = 0; fm && k < 8 && record[3 + k] >= 32 && record[3 + k] < 127; ++k)
                g_stations[i].name[k] = static_cast<char>(record[3 + k]);
        }
        g_stationCount = static_cast<int>(n);
    }
    pthread_mutex_unlock(&g_listLock);
}

void Ui23CommandTick() {
    static uint64_t sampled;
    static bool present, restored;
    const uint64_t now = Ui23Clock();
    if (!now) return;
    CarPlayTick(now);
    if (g_mirrorShown && PlaneTaken()) OrderMirror(false);
    if (present) CarLinkTick();
    SeatPopupTick(now);
    bool acted = false;
    for (unsigned i = 0; present && i < kOrdersPerTick; ++i) {
        ui23_order order;
        {
            Guard guard;
            if (!guard.held || !ui23_take_order(&order)) break;
        }
        Execute(order);
        acted = true;
    }
    if (!acted && sampled && now - sampled < (present ? kSampleMs : kIdleMs)) return;
    sampled = now;
    static ui23_state state;
    ReadState(&state);
    state.sampled_ms = now;
    {
        Guard guard;
        if (!guard.held) return;
        present = ui23_update_state(&state) != 0;
    }
    if (present && !restored) {
        restored = true;
        Restore();
    }
}
