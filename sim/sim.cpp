#include <initializer_list>
#define FIELD_SIMULATOR
#include "ui.h"
extern "C" {
void rect(int, int, int, int, int, int);
void label(int, int, int, int, const char *);
void download(const char *);
void persist(const void *, int);
}
namespace field {
State app;
const char *bootVersion() {
    return "Simulated";
}
const char *hardwareStatus() {
    return "Browser simulation / no hardware";
}
bool usbPowered() {
    return true;
}
void requestDfu() {
    notice("Simulation only / no DFU");
}
uint32_t now = 0, lastRx = 0;
void box(int x, int y, int w, int h, int rgb, int radius) {
    rect(x, y, w, h, rgb, radius);
}
void text(int x, int y, int size, int rgb, const char *s) {
    label(x, y, size, rgb, s);
}
void retune() {
    app.radio.schedule(now);
}
uint32_t uptime() {
    return now;
}
void exportActivity() {
    const auto &h = app.book.nodes[app.book.selected];
    static char csv[1024];
    snprintf(csv, sizeof csv, "%s\n", activityHeader);
    for (int i = h.recent.count - 1; i >= 0; i--)
        snprintf(csv + strlen(csv), sizeof csv - strlen(csv), "%s\n", activityRow(h, h.recent.at(i)));
    download(csv);
    notice("Activity CSV saved");
}
bool restoreGroup(int) {
    return false;
}
bool resetPhoneRadio() {
    return true;
}
void togglePhone() {
    app.keyAction = 0;
    app.phoneState = app.phoneState ? 0 : 1;
    notice("Simulation only / no Bluetooth");
}
int repeaters() {
    return 0;
}
int distanceMeters(int id) {
    return id >= 2 && app.gps.ok ? 438 : -1;
}
bool checkRange(int id) {
    if (id < 2 || !meshTime())
        return false;
    if (app.rangePeer != id) {
        app.rangePeer = id;
        app.rangeSent = app.rangeAck = 0;
    }
    app.rangeSent++;
    app.rangeAck++;
    app.directSent++;
    app.directAck++;
    app.lastAckMs = 321;
    return true;
}
bool change(Mode m) {
    if (m != Chat)
        app.phoneState = 0;
    app.radio.enter(m, now);
    app.radio.schedule(now);
    lastRx = now;
    return true;
}
void save() {
    persist(&app.radio.cfg, sizeof(Config));
}
int contacts() {
    return 2;
}
const char *peerInfo(int id, bool reset) {
    return id < 2  ? "EE015AE00019  My public key"
           : reset ? "Path cleared"
                   : "A0310EE7C009  Learned route";
}
bool pinned(int id, bool toggle) {
    static bool saved[4]{};
    if (id < 2 || id >= 4)
        return false;
    if (toggle) {
        saved[id] = !saved[id];
        return true;
    }
    return saved[id];
}
bool profileSave(const char *name, const char *tag) {
    if (name != app.node)
        strcpy(app.node, name);
    if (tag != app.hashtag)
        strcpy(app.hashtag, tag);
    return true;
}
const char *destination(int id) {
    return id == 0 ? "Public" : id == 1 ? app.hashtag : id == 2 ? "Hilltop" : "Base";
}
uint32_t epoch = 0, clockStart = 0;
uint32_t meshTime() {
    return epoch ? epoch + (now - clockStart) / 1000 : 0;
}
void setMeshTime(uint32_t utc) {
    epoch = utc;
    clockStart = now;
}
bool transmit(bool) {
    return meshTime() || app.reject(needUtc);
}
void survey() {
    if (!app.joined) {
        app.joined = true;
        notice("Simulated join / tap Start");
    } else {
        app.running = !app.running;
        app.nextTx = now;
    }
}
void exportLog() {
    static char csv[12000];
    strcpy(csv, "sim_ms,seq,fix,latitude_e7,longitude_e7,downlink,rssi_dbm,snr_db,ack\n");
    for (int i = app.log.count - 1; i >= 0; i--) {
        auto &p = app.log.at(i);
        snprintf(csv + strlen(csv), sizeof csv - strlen(csv), "%lu,%lu,%d,%ld,%ld,%d,%d,%d,%d\n",
                 (unsigned long)p.ms, (unsigned long)p.seq, p.pos.ok, (long)p.pos.lat, (long)p.pos.lon,
                 p.received, p.rssi, p.snr, p.ack);
    }
    download(csv);
    notice("Simulation CSV saved");
}
uint32_t seed = 17;
int noise() {
    seed = 1664525 * seed + 1013904223;
    return (seed >> 24) % 10;
}
void simulate() {
    auto &s = app;
    auto &r = s.radio;
    auto t = r.tune();
    if (r.mode == Monitor && now - lastRx >= 900) {
        lastRx = now;
        uint8_t p[23] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88};
        if (s.packets % 2) {
            p[0] = 0x40;
            p[5] = 0;
            p[8] = 10;
            p[6] = s.packets;
            p[7] = 0;
        }
        s.monitor(p, sizeof p, now, -95 + noise(), 5);
    }
    if (r.mode == Survey && s.running && int32_t(now - s.nextTx) >= 0) {
        s.nextTx = now + r.cfg.interval * 1000;
        ++s.sent;
        bool rx = s.sent % 3 != 0;
        if (rx) {
            ++s.acks;
            ++s.down;
            s.rssi = -93 + noise();
            s.snr = 7;
        }
        s.log.push({now, s.sent, s.gps, rx ? s.rssi : 0, rx ? s.snr : 0, rx, rx});
    }
    if (r.mode < Monitor || r.mode > Meter || !r.ready(now))
        return;
    if (r.mode == Meter && s.hold)
        return;
    if (r.mode != Monitor) {
        int k = t.khz, db = -122 + noise();
        for (int center : {903900, 910525, 915500, 923300}) {
            int d = k - center;
            if (d < 0)
                d = -d;
            if (d < 500)
                db += ((500 - d) * (35 + noise())) / 500;
        }
        s.levels.sample(db, r.bin);
    }
    if (!r.locked) {
        r.bin = (r.bin + 1) % r.slots();
        if (r.mode == Scan && !r.bin)
            s.levels.sweep(r.bins());
    }
    r.schedule(now);
}
} // namespace field
using namespace field;
extern "C" {
void *config() {
    return &app.radio.cfg;
}
void init() {
    if (!app.radio.cfg.valid())
        app.radio.cfg = Config();
    app.battery = 82;
    app.gps = {410000000, -930000000, true};
    app.message("Hilltop", "Signal check from the ridge.");
    app.rssi = -82;
    app.snr = 8;
    render();
}
void touch(int x, int y) {
    tap(x, y);
    render();
}
int frame(int dt, int fix) {
    if (app.keyAction && int32_t(app.keyUntil - now) <= 0)
        app.keyAction = 0;
    app.gps.ok = fix;
    if (!fix)
        app.gps.lat = app.gps.lon = 0;
    else {
        if (!app.gpsTime) {
            setMeshTime(utcSeconds(2026, 1, 1, 12, 0, 0));
            app.synced();
        }
        app.gps.lat = 410000000 + now / 100;
        app.gps.lon = -930000000;
    }
    while (dt > 0) {
        int step = dt > 20 ? 20 : dt;
        now += step;
        dt -= step;
        simulate();
    }
    render();
    return app.asleep ? 0 : app.radio.cfg.light;
}
}
