#ifndef UI23_TEST_WRAPPER_SUPPORT_H
#define UI23_TEST_WRAPPER_SUPPORT_H

// Private declarations for the macOS probe. No Qt event thread, hardware,
// tuning, page creation, focus or touch dispatch is provided here.
#include "control_logic/mode/vbasefilter.h"
#include <cstdlib>

#define Q_OBJECT
#define signals public
#define slots
#define emit
#define SIGNAL(name) #name
#define SLOT(name) #name

class QObject {
public:
    explicit QObject(QObject*) {}
    void moveToThread(QObject*) {}
    void connect(QObject*, const char*, QObject*, const char*) {}
};
class QThread : public QObject {
public:
    enum { InheritPriority };
    explicit QThread(QObject* p) : QObject(p) {}
    void setStackSize(unsigned) {}
    void start(int) { std::abort(); } // the test must tick explicitly
};
class QTimer : public QObject {
public:
    explicit QTimer(QObject* p) : QObject(p) {}
    void start(int = 0) { std::abort(); }
    bool isActive() const { return false; }
    int interval() const { return 32; }
    void setInterval(int) { std::abort(); }
};
class QString {
public:
    int size() const { return 0; }
    QString left(int) const { return *this; }
    int toWCharArray(wchar_t*) const { std::abort(); }
};

#include "../surface23.h"
// The probe has no vehicle bus: the factory picture stays.
inline bool Ui23TestParking(ui23_parking&) { return false; }

template<class T> struct Ui23TestService {
    static T* Instance() { static T service; return &service; }
};
struct VDisplayProxy : Ui23TestService<VDisplayProxy> {
    enum { kPopPageCount = 0xb4 };
    VDisplayProxy() : lock(0xff), popup(kPopPageCount), off(false) {}
    unsigned lock, popup;
    bool off;
    unsigned GetSafeCodeLockState() const { return lock; }
    bool ScreenOffEnabled() const { return off; }
    unsigned GetTopPopPage() const { return popup; }
    void SetIgdtShown(int) {}
    void UpdateBacklight() {}
};
struct VDiagProxy : Ui23TestService<VDiagProxy> {
    int GetDiagMode() const { return 0; }
    int GetEolTouchBlock() const { return 0; }
};
struct VControlTask : Ui23TestService<VControlTask> {
    void KeySubsystemNotifyMsg(const FILTER_MSG&) { std::abort(); }
};
struct VBasePage { virtual ~VBasePage() {} };
struct VTunerMainPage : VBasePage { bool IsUpdating() const { return false; } };
struct VPageManager : Ui23TestService<VPageManager> {
    // Optional forwarding to the single-thread lifecycle probe. The other
    // probes mount their fixtures directly and keep the original defaults.
    bool (*insert)(uint8_t, int, uint8_t, VBasePage*);
    bool (*remove)(uint8_t);
    void (*raw)(int32_t, int32_t, int);
    VPageManager() : insert(0), remove(0), raw(0) {}
    VBasePage* FindPage(uint8_t) const { return 0; }
    bool Ui23TunerUpdating() const { return false; }
    bool InsertPage(uint8_t id, int mode, uint8_t layer, VBasePage* p) {
        if (!insert) std::abort();
        return insert(id,mode,layer,p);
    }
    bool RemovePage(uint8_t id) { return remove && remove(id); }
    void OnTouchEvent(int32_t x, int32_t y, int type) { if (raw) raw(x,y,type); }
};

#endif
