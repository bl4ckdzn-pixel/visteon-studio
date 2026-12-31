#ifndef UI23_PENDING_OPS_H
#define UI23_PENDING_OPS_H

// Phase 3g VDisplayProxy stores requests made before m_main_page exists.
// Requeue only its own sensor popup, through the normal arbiter. No
// synthetic VMF events, sensor values, camera mode or manual page switch.
enum { Ui23OpsSlot = 0x0b };

// The singleton display proxy holds m_lock for every access. A ticket
// prevents a delayed BAP sample from re-opening a cancelled request or
// cancelling another one. Other startup messages retain their normal slot.
class Ui23PendingOps {
    unsigned serial, pending;
public:
    Ui23PendingOps() : serial(0), pending(0) {}

    void defer(int slot, int& other) {
        if (slot != Ui23OpsSlot) {
            other = slot;
            return;
        }
        if (++serial == 0) ++serial;
        pending = serial;
    }
    unsigned ticket() const { return pending; }
    void clear(int slot) {
        if (slot == Ui23OpsSlot) pending = 0;
    }
    bool active(unsigned id, bool on, int mode) {
        if (!id || pending != id) return false;
        if (!on || (mode != 1 && mode != 2)) pending = 0;
        return pending != 0;
    }
    // A successful check is not delivery. Only clear after the native
    // arbiter accepts the request with a sink, or on explicit cancellation.
    bool eligible(unsigned id, bool ready, int lockState, bool uncovered) const {
        return id && pending == id && ready && lockState == 0 && uncovered;
    }
};
#endif
