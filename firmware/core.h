#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace field {
enum Mode : uint8_t { Home, Chat, Monitor, Scan, Meter, Survey, Settings };
struct Config {
    uint32_t magic = 0x464C4403;
    uint16_t low = 9020, high = 9280, meter = 9039, interval = 60;
    uint8_t step = 2, dwell = 40, bw = 0, bank = 2, light = 8, preset = 0, sleep = 2;
    bool valid() const {
        return magic == Config().magic && low >= 9020 && low < high && high <= 9280 && meter >= 9020 &&
               meter <= 9280 && interval >= 30 && interval <= 600 && step && step <= 10 &&
               dwell >= 20 && dwell <= 200 && bw < 3 && bank >= 1 && bank <= 8 && light &&
               light <= 10 && preset < 2 && sleep <= 5;
    }
};
inline uint32_t crc(const void *ptr, size_t n) {
    auto p = static_cast<const uint8_t *>(ptr);
    uint32_t c = ~0u;
    while (n--) {
        c ^= *p++;
        for (int i = 0; i < 8; i++)
            c = (c >> 1) ^ ((c & 1) ? 0xedb88320u : 0);
    }
    return ~c;
}
template <class T, int N> struct Ring {
    T items[N]{};
    int head = 0, count = 0;
    void push(const T &v) {
        items[head] = v;
        head = (head + 1) % N;
        if (count < N)
            ++count;
    }
    const T &at(int age) const { return items[(head + N - 1 - age) % N]; }
};
struct Frame {
    uint32_t ms, khz;
    int rssi, snr, sf, bw;
    char id[17], join[17];
    uint8_t type;
    uint8_t length = 0, start = 0, size = 0, raw[255]{};
    int port = -1;
    uint16_t counter = 0;
    int slot = 0;
};
#include "activity.h"
inline void reverseHex(char *out, const uint8_t *p, int n) {
    const char *hex = "0123456789ABCDEF";
    while (n) {
        uint8_t v = p[--n];
        *out++ = hex[v >> 4];
        *out++ = hex[v & 15];
    }
    *out = 0;
}
// Parsing exposes unauthenticated metadata. Decryption is separate and opt-in.
inline bool parse(Frame &f, const uint8_t *p, size_t n) {
    if (!p || !n || n > 255 || (p[0] & 31))
        return false;
    const uint8_t type = p[0] >> 5;
    if (type == 0 && n == 23) {
        f.type = type;
        reverseHex(f.join, p + 1, 8);
        reverseHex(f.id, p + 9, 8);
        return true;
    }
    if ((type == 2 || type == 4) && n >= 12 && n >= size_t(12 + (p[5] & 15))) {
        f.type = type;
        f.join[0] = 0;
        f.counter = p[6] | (p[7] << 8);
        f.length = n;
        memcpy(f.raw, p, n);
        int offset = 8 + (p[5] & 15);
        f.port = offset < int(n) - 4 ? p[offset] : -1;
        f.start = offset + 1;
        f.size = f.port < 0 ? 0 : n - f.start - 4;
        reverseHex(f.id, p + 1, 4);
        return true;
    }
    return false;
}
struct Tune {
    uint32_t khz;
    int sf, bw, cr;
};
struct RadioManager {
    Mode mode = Home;
    Config cfg;
    Tune phoneTune{};
    int phonePower = 10;
    bool pendingTune = false;
    Tune chatTune() const {
        return phoneTune.khz ? phoneTune : cfg.preset ? Tune{910525, 7, 0, 5} : Tune{910525, 7, 9, 5};
    }
    uint32_t due = 0;
    int bin = 0;
    bool locked = false, fault = false;
    int dwellMs = 1800;
    int bins() const { return 1 + (cfg.high - cfg.low) / cfg.step; }
    int slots() const { return mode == Scan ? bins() : mode == Monitor ? 33 : 1; }
    Tune tune() const {
        if (mode == Chat)
            return chatTune();
        if (mode == Monitor) {
            if (bin == 32)
                return {uint32_t(903000 + (cfg.bank - 1) * 1600), 8, 2, 5};
            return {uint32_t(902300 + ((cfg.bank - 1) * 8 + bin % 8) * 200), 10 - bin / 8, 0, 5};
        }
        if (mode == Scan)
            return {uint32_t(cfg.low + bin * cfg.step) * 100, 7, 0, 5};
        return {uint32_t(cfg.meter) * 100, 7, cfg.bw, 5};
    }
    void enter(Mode m, uint32_t now) {
        mode = m;
        bin = 0;
        locked = fault = false;
        due = now;
    }
    void schedule(uint32_t now) {
        due = now + (fault ? 1500 : mode == Monitor ? dwellMs : mode == Scan ? cfg.dwell : 120);
    }
    bool ready(uint32_t now) const { return int32_t(now - due) >= 0; }
};
struct Levels {
    int lo = 0, hi = -150, last = -150;
    int64_t sum = 0;
    uint32_t n = 0;
    Ring<int8_t, 120> trace;
    int8_t live[261]{}, peak[261]{}, water[8][100]{};
    int floor = -115;
    uint16_t total[261]{}, busy[261]{};
    int occupancy(int i) const { return total[i] ? int(100u * busy[i] / total[i]) : -1; }
    int extreme(int bins, bool high) const {
        int choice = -1;
        for (int i = 0; i < bins; i++) {
            if (!total[i])
                continue;
            if (choice < 0 ||
                (high ? occupancy(i) > occupancy(choice) : occupancy(i) < occupancy(choice)) ||
                (occupancy(i) == occupancy(choice) && total[i] > total[choice]))
                choice = i;
        }
        return choice;
    }
    int strongest(int bins) const {
        int best = -1;
        for (int i = 0; i < bins; i++)
            if (peak[i] && (best < 0 || peak[i] > peak[best]))
                best = i;
        return best;
    }
    void sample(int db, int bin) {
        if (db > 0 || db < -150 || bin < 0 || bin >= 261)
            return;
        if (total[bin] == 65535) {
            total[bin] /= 2;
            busy[bin] /= 2;
        }
        total[bin]++;
        if (db > -100)
            busy[bin]++;
        last = db;
        if (db < lo)
            lo = db;
        if (db > hi)
            hi = db;
        sum += db;
        ++n;
        trace.push(db);
        int v = db < -127 ? -127 : db;
        live[bin] = v;
        if (!peak[bin] || peak[bin] < v)
            peak[bin] = v;
    }
    void sweep(int bins) {
        memmove(water[1], water[0], 7 * sizeof water[0]);
        int hist[129] = {};
        for (int i = 0; i < bins; i++)
            ++hist[-live[i]];
        for (int i = 0, k = 0; i < 129; i++)
            if ((k += hist[i]) > bins / 2) {
                floor = -i;
                break;
            }
        for (int i = 0; i < 100; i++)
            water[0][i] = live[i * bins / 100];
    }
};
struct Fix {
    int32_t lat = 0, lon = 0;
    bool ok = false;
};
struct Point {
    uint32_t ms, seq;
    Fix pos;
    int rssi, snr;
    bool received, ack;
};
inline void payload(uint8_t *p, uint16_t seq, Fix f) {
    p[0] = seq >> 8;
    p[1] = seq;
    p[2] = f.ok;
    for (int i = 0; i < 4; i++) {
        p[3 + i] = f.ok ? uint32_t(f.lat) >> (24 - i * 8) : 0;
        p[7 + i] = f.ok ? uint32_t(f.lon) >> (24 - i * 8) : 0;
    }
}
struct Line {
    char s[96];
    char room[32];
    int rssi, snr;
    uint32_t utc;
};
constexpr char needUtc[] = "Wait for GPS or tap Set UTC";
struct State {
    RadioManager radio;
    Levels levels;
    Ring<Frame, 32> frames;
    ActivityBook book;
    int eventAge = 0;
    Ring<Line, 32> messages;
    Ring<Point, 128> log;
    Fix gps;
    uint32_t acks = 0, packets = 0, sent = 0, down = 0, failed = 0, nextTx = 0;
    bool packetSnr = false, hold = false, localAdvert = false;
    int cursor = 0;
    uint32_t joins = 0;
    uint32_t lastSignal = 0;
    char node[16] = "Field", hashtag[16] = "#field", edit[16]{};
    int editMode = 0;
    bool lower = false;
    int battery = -1, rssi = 0, snr = 0, recipient = 0, age = 0;
    bool sharing = false, running = false, joined = false, asleep = false;
    char filter[17]{}, draft[65]{}, notice[40]{};
    int panel = 0;
    bool gpsTime = false, phoneTime = false;
    int phoneState = 0, batteryMv = 0, queuedPhone = 0;
    char pairing[7]{};
    uint32_t keyUntil = 0;
    uint8_t keyAction = 0;
    bool phoneGps = true, rebootPhone = false, customChannel[2]{};
    char groupName[2][32]{"Public", "#field"};
    uint32_t meshRx = 0, meshTx = 0, meshErrors = 0;
    int16_t chipTemp = INT16_MIN;
    uint32_t directSent = 0, directAck = 0, lastAckMs = 0, rangeSent = 0, rangeAck = 0;
    int rangePeer = -1, lastHops = -1;
    bool directPending = false;
    char utcInput[13]{};
    const char *txError = nullptr;
    bool reject(const char *reason) {
        txError = reason;
        return false;
    }
    void synced() {
        gpsTime = true;
        if (txError == needUtc)
            txError = nullptr;
    }
    void message(const char *who, const char *body, const char *room = "", uint32_t utc = 0,
                 bool rx = false) {
        Line l{};
        snprintf(l.s, sizeof l.s, "%.20s > %.70s", who, body);
        snprintf(l.room, sizeof l.room, "%.31s", room);
        l.utc = utc;
        if (rx) {
            l.rssi = rssi;
            l.snr = snr;
        }
        messages.push(l);
        if (radio.mode == Chat && age && age + 1 < messages.count)
            ++age;
    }
    void filterTo(const char *id) {
        snprintf(filter, sizeof filter, "%.16s", id);
        age = 0;
        int kept = 0;
        for (int i = 0; i < frames.count; i++) {
            const Frame &f = frames.at(i);
            if (!strcmp(filter, f.id)) {
                frames.items[(frames.head + 31 - kept) % 32] = f;
                kept++;
            }
        }
        frames.count = kept;
    }
    void monitor(const uint8_t *bytes, int n, uint32_t now, int db, int ratio) {
        Tune t = radio.tune();
        Frame f{now, t.khz, db, ratio, t.sf, 125 << t.bw, {}, {}, 0};
        if (!parse(f, bytes, n))
            return;
        f.slot = radio.bin;
        f.length = n;
        book.receive(f);
        ++packets;
        if (!f.type)
            ++joins;
        if (!filter[0] || !strcmp(f.id, filter)) {
            frames.push(f);
            if (age && age + 1 < frames.count)
                ++age;
        }
    }
};
} // namespace field
