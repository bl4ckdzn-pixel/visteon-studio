// The part of VCarPlayProxy that the reconstruction left out: opening the
// factory CarPlay program and sharing screen and sound with it. The bytes
// were read from the 5532 hmi, 0x0032cd7c..0x00330dfc. Only group 0x81 (and
// the factory's 22:96 notice to Bluetooth) leaves here. carplay_App keeps
// the pairing, Apple's authentication and the video for itself.
//
// Names in the original: "release" and "acquire" are asked of the HMI. The
// request to release the screen therefore means that CarPlay gets it.
// In answers 0 is success. Only the answer to Establish uses 1.
#ifndef JETTA_UI23_CARPLAY_H
#define JETTA_UI23_CARPLAY_H
#include <pthread.h>
#include <stdint.h>
#include <string.h>

class Ui23CarPlay {
public:
    typedef bool (*Send)(void* ctx, const uint8_t* packet, unsigned size);
    // Same order as ui23_state::carplay.
    enum Status { kUnavailable, kReady, kOpening, kShown, kHidden, kFailed };
    enum Sound { kNoChange, kTake, kGiveBack };
    enum { kTimeoutMs = 20000 };          // stock timer after Start

    Ui23CarPlay(Send send, void* ctx) : m_send(send), m_ctx(ctx), m_ready(false) {
        pthread_mutex_init(&m_lock, 0);
        Forget();
    }
    ~Ui23CarPlay() { pthread_mutex_destroy(&m_lock); }

    // VMF thread, group 0xc3.
    void Receive(uint8_t event, const uint8_t* data, unsigned size) {
        Lock lock(m_lock);
        const int first = data && size ? data[0] : -1;
        switch (event) {
        case 0x16:                        // INITIALIZATION_COMPLETE
            m_ready = true;
            if (m_pending) { m_pending = false; Launch(); }
            break;
        case 0x02:                        // the phone left
            End(kReady);
            m_linked = m_established = false;
            break;
        case 0x03:                        // left by CarPlay's own icon
            if (m_shown || m_session) { m_shown = m_session = m_want = false; m_status = kReady; }
            break;
        case 0x15:                        // RES_ESTABLISH, 1 = accepted
            if (!m_establishing) break;
            m_establishing = false;
            m_established = first == 1;
            Notice(m_established);
            if (!m_established) End(kFailed);
            else if (m_want) Start();
            break;
        case 0x04:                        // RES_START, 0 = running
            if (!m_established || !m_starting) break;
            m_starting = false;
            if (first == 0) { m_session = m_shown = true; m_status = kShown; }
            else End(kFailed);
            break;
        case 0x05:                        // CarPlay gets the screen
            Answer(0x04, m_established ? 0 : 1);
            if (m_established) { m_session = m_shown = m_want = true; m_starting = false; m_status = kShown; }
            break;
        case 0x06:                        // the car gets it back
            m_shown = m_session = false;
            if (m_status == kShown || m_status == kHidden) m_status = kReady;
            Answer(0x05, 0);
            break;
        case 0x08:                        // the car asked and got it
            m_shown = m_session = false;
            if (m_status == kShown || m_status == kHidden) m_status = kReady;
            break;
        case 0x09:                        // CarPlay gets the sound
            if (!m_established || first < 0) { Answer(0x08, 1); break; }
            m_type = static_cast<uint8_t>(first);
            m_sound = kTake;              // answered after the channel moved
            break;
        case 0x0a:                        // the car gets it back
            m_type = 0;
            m_sound = kGiveBack;
            break;
        default: break;
        }
    }

    // Display thread. A tap on CarPlay with a phone that connect_mgr offers.
    void Open(uint64_t now) {
        Lock lock(m_lock);
        m_want = true;
        m_since = now;
        if (m_session) { m_shown = true; m_status = kShown; return; }
        if (m_pending || m_establishing || m_starting) return;
        m_status = kOpening;
        if (!m_ready) { m_pending = true; return; }
        Launch();
    }
    // Our pages cover the video. The session and its sound go on, as with
    // the factory HOME key.
    void Hide() {
        Lock lock(m_lock);
        m_shown = m_want = false;
        if (m_session) m_status = kHidden;
        else if (m_status == kOpening || m_status == kFailed) m_status = kReady;
    }
    void Tick(uint64_t now, bool phone, bool parking) {
        Lock lock(m_lock);
        if (m_status == kOpening && now - m_since >= kTimeoutMs) End(kFailed);
        if (!phone && (m_status == kFailed || m_pending)) End(kReady);
        if (m_established && parking != m_parking) {
            // The reversing page needs the video plane: 0a busy, 0b idle.
            const uint8_t packet[5] = {0x81, static_cast<uint8_t>(parking ? 0x0a : 0x0b), 0, 1, 0};
            m_send(m_ctx, packet, sizeof packet);
        }
        m_parking = parking;
    }
    // kind: 1 press, 2 move, 3 release. Nothing goes out unless CarPlay is
    // what the driver sees, except the release of a contact it already has.
    void Touch(int kind, int x, int y) {
        Lock lock(m_lock);
        if (kind < 1 || kind > 3 || (kind != 1 && !m_contact)) return;
        const bool visible = m_shown && !m_parking;
        if (!visible) { if (!m_contact) return; kind = 3; x = m_x; y = m_y; }
        if (x < 0 || x >= 800 || y < 0 || y >= 480) { if (!m_contact) return; kind = 3; x = m_x; y = m_y; }
        m_x = x; m_y = y; m_contact = kind != 3;
        const uint8_t packet[9] = {0x81, 0x0c, 0, 5, static_cast<uint8_t>(x >> 8), static_cast<uint8_t>(x),
                                   static_cast<uint8_t>(y >> 8), static_cast<uint8_t>(y),
                                   static_cast<uint8_t>(m_contact)};   // 0x00330fbc: 1 on the glass, 0 lifted
        m_send(m_ctx, packet, sizeof packet);
    }
    // One change at a time. Call SoundDone after moving the audio channel.
    Sound TakeSound() { Lock lock(m_lock); const Sound s = m_sound; m_sound = kNoChange; return s; }
    void SoundDone(Sound change, bool ok) {
        Lock lock(m_lock);
        if (change != kNoChange) Answer(change == kTake ? 0x08 : 0x09, ok ? 0 : 1);
    }
    Status Now() const { Lock lock(m_lock); return m_ready || m_status == kOpening || m_status == kFailed ? m_status : kUnavailable; }
    // channel_switch_out 0x000469b8: output of channel 12 by kind of sound.
    uint8_t Output() const {
        Lock lock(m_lock);
        static const uint8_t output[8] = {14, 25, 14, 15, 16, 22, 22, 13};
        return m_type < 8 ? output[m_type] : 14;
    }

private:
    class Lock {
    public:
        explicit Lock(pthread_mutex_t& m) : m_m(m) { pthread_mutex_lock(&m_m); }
        ~Lock() { pthread_mutex_unlock(&m_m); }
    private:
        Lock(const Lock&);
        Lock& operator=(const Lock&);
        pthread_mutex_t& m_m;
    };
    void Forget() {
        m_pending = m_linked = m_established = m_establishing = m_starting = false;
        m_session = m_shown = m_want = m_parking = m_contact = false;
        m_status = kReady; m_sound = kNoChange; m_type = 0; m_since = 0; m_x = m_y = 0;
    }
    void End(Status status) {
        if (m_type) m_sound = kGiveBack;
        if (m_established || m_establishing) Notice(false);
        m_pending = m_establishing = m_starting = m_session = m_shown = m_want = m_contact = false;
        m_type = 0;
        m_status = status;
    }
    void Launch() {                       // LanuchCarPlay 0x0032fb20
        m_status = kOpening;
        if (!m_linked) {
            const uint8_t connected[6] = {0x81, 0x0e, 0, 2, 1, 0};
            m_send(m_ctx, connected, sizeof connected);
            m_linked = true;
        }
        if (m_established) { Start(); return; }
        const uint8_t establish[4] = {0x81, 0x14, 0, 0};
        Notice(true);
        m_establishing = m_send(m_ctx, establish, sizeof establish);
        if (!m_establishing) End(kFailed);
    }
    void Start() {
        const uint8_t start[4] = {0x81, 0x01, 0, 0};
        m_starting = m_send(m_ctx, start, sizeof start);
        if (!m_starting) End(kFailed);
    }
    void Answer(uint8_t event, uint8_t result) {
        const uint8_t packet[5] = {0x81, event, 0, 1, result};
        m_send(m_ctx, packet, sizeof packet);
    }
    void Notice(bool on) {                // CarPlaySessionNotify 0x000c971c
        const uint8_t packet[5] = {0x22, 0x96, 0, 1, static_cast<uint8_t>(on)};
        m_send(m_ctx, packet, sizeof packet);
    }

    const Send m_send;
    void* const m_ctx;
    mutable pthread_mutex_t m_lock;
    bool m_ready, m_pending, m_linked, m_established, m_establishing, m_starting;
    bool m_session, m_shown, m_want, m_parking, m_contact;
    Status m_status;
    Sound m_sound;
    uint8_t m_type;
    uint64_t m_since;
    int m_x, m_y;
    Ui23CarPlay(const Ui23CarPlay&);
    Ui23CarPlay& operator=(const Ui23CarPlay&);
};
#endif
