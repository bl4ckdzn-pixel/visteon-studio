// Reads the OBD bridge (tools/jetta_bridge) on the USB port through usbfs,
// which 5532 mounts on /proc/bus/usb. Bulk IN only: nothing is ever sent to
// the bridge, so nothing on this side can ask the car for anything.
#ifndef JETTA_UI23_CARLINK_H
#define JETTA_UI23_CARLINK_H
#include <pthread.h>
#include <stdint.h>
#include <string.h>
#include "../../jetta_bridge/main/car_packet.h"

class Ui23CarLink {
public:
    enum { kClimate = 1 + CAR_MODULES, kSlots };
    Ui23CarLink() : m_started(false) { pthread_mutex_init(&m_lock, 0); memset(m_new, 0, sizeof m_new); }
    static bool IsBridge(const uint8_t* d, int size) {
        return size >= 18 && d[0] == 18 && d[1] == 1 && d[8] == (CAR_USB_VENDOR & 255) && d[9] == CAR_USB_VENDOR >> 8 &&
               d[10] == (CAR_USB_PRODUCT & 255) && d[11] == CAR_USB_PRODUCT >> 8;
    }
    // Reader thread. Only the newest packet of each kind is kept.
    void Store(const uint8_t* packet, int size, uint64_t now) {
        if (size != CAR_PACKET) return;
        const int type = car_check(packet);
        const int slot = type == CAR_ENGINE ? 0 : type == CAR_CLIMATE ? int(kClimate) : type == CAR_MODULE && packet[6] < CAR_MODULES ? 1 + packet[6] : -1;
        if (slot < 0) return;
        pthread_mutex_lock(&m_lock);
        memcpy(m_packet[slot], packet, CAR_PACKET);
        m_time[slot] = now;
        m_new[slot] = true;
        pthread_mutex_unlock(&m_lock);
    }
    bool Take(int slot, uint8_t* packet, uint64_t* time) {
        pthread_mutex_lock(&m_lock);
        const bool fresh = m_new[slot];
        if (fresh) { memcpy(packet, m_packet[slot], CAR_PACKET); *time = m_time[slot]; m_new[slot] = false; }
        pthread_mutex_unlock(&m_lock);
        return fresh;
    }
    void Start(uint64_t (*clock)());

private:
    static void* Run(void* self);
    pthread_mutex_t m_lock;
    bool m_started, m_new[kSlots];
    uint8_t m_packet[kSlots][CAR_PACKET];
    uint64_t m_time[kSlots];
    uint64_t (*m_clock)();
};

#if defined(__linux__) && !defined(UI23_COMMANDS_TEST)
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/usbdevice_fs.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <unistd.h>
namespace {
int OpenBridge() {
    int found = -1;
    DIR* buses = opendir("/proc/bus/usb");
    if (!buses) return -1;
    while (dirent* bus = found < 0 ? readdir(buses) : 0) {
        if (bus->d_name[0] < '0' || bus->d_name[0] > '9') continue;
        char path[64];
        snprintf(path, sizeof path, "/proc/bus/usb/%.8s", bus->d_name);
        DIR* devices = opendir(path);
        if (!devices) continue;
        while (dirent* entry = found < 0 ? readdir(devices) : 0) {
            if (entry->d_name[0] < '0' || entry->d_name[0] > '9') continue;
            snprintf(path, sizeof path, "/proc/bus/usb/%.8s/%.8s", bus->d_name, entry->d_name);
            uint8_t descriptor[18];
            const int fd = open(path, O_RDONLY);       // other devices: descriptor only
            if (fd < 0) continue;
            const bool ours = Ui23CarLink::IsBridge(descriptor, static_cast<int>(read(fd, descriptor, sizeof descriptor)));
            close(fd);
            if (ours) found = open(path, O_RDWR);
        }
        closedir(devices);
    }
    closedir(buses);
    unsigned interface = 0;
    if (found >= 0 && ioctl(found, USBDEVFS_CLAIMINTERFACE, &interface) < 0) { close(found); found = -1; }
    return found;
}
}
inline void* Ui23CarLink::Run(void* self) {
    Ui23CarLink* const link = static_cast<Ui23CarLink*>(self);
    for (;;) {
        const int fd = OpenBridge();
        while (fd >= 0) {
            uint8_t packet[64];
            usbdevfs_bulktransfer in;
            in.ep = 0x81; in.len = sizeof packet; in.timeout = 2000; in.data = packet;
            const int size = ioctl(fd, USBDEVFS_BULK, &in);
            if (size < 0 && errno != ETIMEDOUT) break;
            // Two packets can share one transfer.
            for (int at = 0; at + CAR_PACKET <= size; at += CAR_PACKET) link->Store(packet + at, CAR_PACKET, link->m_clock());
        }
        if (fd >= 0) close(fd);
        sleep(3);
    }
    return 0;
}
inline void Ui23CarLink::Start(uint64_t (*clock)()) {
    if (m_started) return;
    m_started = true;
    m_clock = clock;
    pthread_t thread;
    if (pthread_create(&thread, 0, Run, this) == 0) pthread_detach(thread);
}
#else
inline void Ui23CarLink::Start(uint64_t (*clock)()) { m_started = true; m_clock = clock; }
#endif
#endif
