// Doubles of the proxies for test_commands.cpp. Same names and argument
// lists as the reconstruction. Every call is written to one log.
#ifndef TEST_COMMANDS_HOST_H
#define TEST_COMMANDS_HOST_H
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "control_logic/subsystem/bap/vbap_com_if.h"
#include "control_logic/subsystem/proxy_decoders.h"
#include "control_logic/subsystem/bt/bt_browse.h"
#include "control_logic/subsystem/bt/bt_state.h"
#include "control_logic/subsystem/system_time_calendar/calendar.h"
#include "display/page/media/media_format.h"
#include "display/page/tuner/tuner_format.h"
#include "ui23_carplay.h"

extern std::string calls;
inline void Log(const char* name, int a = -99, int b = -99, int c = -99) {
    char s[96];
    int n = snprintf(s, sizeof s, "%s", name);
    if (a != -99) n += snprintf(s + n, sizeof s - n, " %d", a);
    if (b != -99) n += snprintf(s + n, sizeof s - n, " %d", b);
    if (c != -99) n += snprintf(s + n, sizeof s - n, " %d", c);
    calls += std::string(s) + ";";
}
#define SINGLE(T) static T* Instance() { static T x; return &x; }

struct VAudioProxy {
    SINGLE(VAudioProxy)
    VAudioProxy() : mode(1), mute(0), devices(0), answered(false) {}
    uint8_t mode, mute; unsigned devices; bool answered;
    int GetSetting(uint8_t s) const { return !answered ? 0 : s ? s : 12; }
    uint8_t GetVolumeFocus() const { return 0; }
    uint8_t GetAudioMode() const { return mode; }
    uint8_t GetHmiMute() const { return mute; }
    bool IsMediaDeviceAvailable(int i) const { return devices >> i & 1; }
    void SetSetting(uint8_t s, int v, uint8_t op = 4) { Log("setting", s, v, op); }
    void onSetMuteCmd() { Log("mute"); }
    void onSetUnMuteCmd() { Log("unmute"); }
    void onSetBeepCmd() { Log("beep"); }
    void SetTargetPrimaryAudioChannel(int c) { Log("target", c); }
    void InsertAudioMode(uint8_t c) { Log("insert", c); }
    void RemoveAudioMode(uint8_t c) { Log("remove", c); }
};
struct VAMFMProxy {
    SINGLE(VAMFMProxy)
    VAMFMProxy() : state(0), seek(0) {}
    uint8_t state, seek;
    uint8_t GetTunerState() const { return state; }
    uint8_t GetSeekModeType() const { return seek; }
    void OnScanStopOpera() { Log("scanstop"); }
    void OnSeekStopOpera() { Log("seekstop"); }
    void OnGetSeekmodeOpera() { Log("getseekmode"); }
    void OnStationListTypeOpera(int m) { Log("listtype", m); }
    void OnPrestSetOpera(char i) { Log("presetset", i); }
    void OnPrestCallOpera(char i) { Log("presetcall", i); }
    void OnBandModeOpera(int m) { Log("bandmode", m); }
    void OnStationOrPresetPreviousOpera() { Log("previous"); }
    void OnStationOrPresetNextOpera() { Log("next"); }
    void OnSeekDnOpera() { Log("seekdown"); }
    void OnSeekUpOpera() { Log("seekup"); }
    void OnDeletePresetAllOpera() { Log("clearpresets"); }
    void OnStepOpera(int n) { Log("step", n); }
    void OnScanOpera() { Log("scan"); }
    void OnSetSeekmodeOpera(int m) { Log("seekmode", m); }
    void SetSettingFreq(uint16_t f) { Log("freq", f); }
    void OnSetFrequencyOpera() { Log("setfreq"); }
    void OnGetStaionListInfoOpera() { Log("getlist"); }
    void OnStationListParamOpera(uint8_t i) { Log("station", i); }
};
struct VTunerData {
    SINGLE(VTunerData)
    VTunerData() : has(false) { memset(info, 0, sizeof info); memset(presets, 0, sizeof presets); }
    bool has; uint8_t info[kAmfmStatusLen], presets[kAmfmPresetsLen];
    bool HasStationInfo() const { return has; }
    void GetStationInfo(uint8_t* out) const { memcpy(out, info, sizeof info); }
    void GetPresets(uint8_t* out) const { memcpy(out, presets, sizeof presets); }
};
struct VMediaProxy {
    SINGLE(VMediaProxy)
    VMediaProxy() : autoMode(0) { memset(&time, 0, sizeof time); memset(&tags, 0, sizeof tags); memset(&name, 0, sizeof name); }
    uint8_t autoMode; MediaPlayTime time; MediaTagInfo tags; MediaNameInfo name;
    bool GetMediaPlayTime(MediaPlayTime* o) const { *o = time; return true; }
    bool GetMediaTagInfo(MediaTagInfo* o) const { *o = tags; return true; }
    bool GetMediaNameInfo(MediaNameInfo* o) const { *o = name; return true; }
    uint8_t GetAutoMode() const { return autoMode; }
    uint8_t GetSubfolderScope() const { return 1; }
    void clearMediaData(int m) { Log("clearmedia", m); }
    void OnNextOpera() { Log("medianext"); }
    void OnPreviousOpera() { Log("mediaprevious"); }
    void OnShuffleOpera() { Log("shuffle"); }
    void OnRepeatOpera() { Log("repeat"); }
    void ControlHMIPlayMode(uint8_t p, uint8_t u, bool i) { Log("play", p, u, i); }
    void OnAutoModeScopeCmd(bool b) { Log("folders", b); }
    void OnUnmountOpera(int d) { Log("eject", d); }
    void OnDirectSeekOpera(uint32_t s) { Log("position", static_cast<int>(s)); }
};
struct VBTProxy {
    SINGLE(VBTProxy)
    BtState state;
    BtState GetState() const { return state; }
    bool SendCommand(const BtCommand& c) { Log("bt", c.size() > 1 ? c[1] : -1); last = c; return true; }
    bool StartSearch() { Log("search"); return true; }
    bool RequestConnect(uint8_t id, uint16_t p) { Log("connect", id, p); return true; }
    void OnBTDisConnectCmd(uint8_t id, uint16_t s, uint8_t r) { Log("disconnect", id, s, r); }
    BtCommand last;
};
struct VCarPlayProxy {
    SINGLE(VCarPlayProxy)
    VCarPlayProxy() : session(Send, 0) {}
    static bool Send(void*, const uint8_t* p, unsigned n) {
        char text[40]; int used = 0;
        for (unsigned i = 0; i < n; ++i) used += snprintf(text + used, sizeof text - used, "%02x", p[i]);
        Log(text); return true;
    }
    Ui23CarPlay& Ui23Session() { return session; }
    Ui23CarPlay session;
};
struct VPowerProxy {
    SINGLE(VPowerProxy)
    VPowerProxy() : ignition(1) {}
    uint8_t ignition;
    uint8_t GetIgnitionStatus() const { return ignition; }
    bool GetECallMuteStatus() const { return false; }
};
struct VDiagProxy {
    SINGLE(VDiagProxy)
    VDiagProxy() : bit(true) {}
    bool bit;
    bool AdaptationBit(unsigned, unsigned = 0) const { return bit; }
};
struct VAppConnectProxy {
    SINGLE(VAppConnectProxy)
    VAppConnectProxy() : region(2), aa(1), cp(1), ml(1), asked(0) {}
    int region; uint8_t aa, cp, ml; mutable int asked;
    void GetFMAvailableAppRow(uint8_t* a, uint8_t* c, uint8_t* m) const { ++asked; *a = aa; *c = cp; *m = ml; }
    void GetAvailableApps(uint8_t* l, uint8_t* c, uint8_t* m) const { *l = 0; *c = cp; *m = ml; }
    int GetRegionMode() const { return region; }
};
struct VBAPProxy {
    SINGLE(VBAPProxy)
    VBAPProxy() : fpa(true) { memset(&car, 0, sizeof car); }
    CarStatus car; bool fpa;
    CarStatus GetCarStatus() const { return car; }
    bool IsFpaAvailable() const { return fpa; }
    uint8_t GetUnit(unsigned row) const { return static_cast<uint8_t>(row & 1); }
    void SetUnit(unsigned r, uint8_t c) { Log("unit", static_cast<int>(r), c); }
    void OnsetBapSelectProfile(uint8_t p) { Log("profile", p); }
    void OnSetBAPResetIndividualProfile() { Log("profilereset"); }
    void OnSetBAPResetDriveData(uint8_t w) { Log("tripreset", w); }
    void OnSetBAPClimateCMD(uint32_t word, uint8_t last) {
        char text[40]; snprintf(text, sizeof text, "climate %08x %x;", unsigned(word), unsigned(last)); calls += text;
    }
    void ClearSeatPopupFlags() { memset(car.climSeatPopup, 0, sizeof car.climSeatPopup); }
    void OnSetBAPClimateSeatHeaterLevel(uint8_t s, uint8_t l) { Log("seat", s, l); }
};
struct VDisplayProxy {
    SINGLE(VDisplayProxy)
    enum { kPopNone, kPopShown };
    VDisplayProxy() : language(0), page(0), popup(kPopNone) {}
    int language, page, popup;
    int GetPopPageState(uint8_t) const { return popup; }
    int GetCurDisplayPage() const { return page; }
    int GetLanguage() const { return language; }
    bool GetTouchTone() const { return true; }
    void SetTouchTone(bool b) { Log("tone", b); }
    void ApplyRegion(int r) { Log("region", r); }
};
struct VPSSProxy {
    SINGLE(VPSSProxy)
    uint8_t GetSetupField(SetupField) const { return 3; }
    void SetSetupField(SetupField f, uint8_t v) { Log("setup", f, v); }
    bool ResetFactoryCategory(int row) { Log("factory", row); return true; }
    bool GetSpellerLanguage(unsigned) const { return false; }
    void SetSpellerLanguage(unsigned i, bool b) { Log("keyboard", static_cast<int>(i), b); }
};
struct VSystemTimeCalendarProxy {
    SINGLE(VSystemTimeCalendarProxy)
    VSystemTimeCalendarProxy() { memset(&c, 0, sizeof c); }
    Calendar c;
    Calendar GetCalendar() const { return c; }
    void SendTimeValueToBap(const Calendar& n) { Log("time", n.hour, n.minute); }
    void SendDateValueToBap(const Calendar& n) { Log("date", n.day, n.month, n.year); }
    void SendTimeDateFormatToBap(const Calendar& n) { Log("format", n.twelve_hour); }
};
#undef SINGLE
#endif
