#pragma once
#include "navigation.h"
#include "uplink.h"
#include <stdarg.h>
namespace field {
// Logical 320 x 240 display. Device and browser supply only drawing and I/O.
void box(int x, int y, int w, int h, int color, int radius = 0);
void text(int x, int y, int size, int color, const char *s);
bool change(Mode mode);
void save();
bool resetPhoneRadio();
void exportLog();
void survey();
const char *bootVersion();
const char *hardwareStatus();
bool usbPowered();
void requestDfu();
uint32_t meshTime();
void setMeshTime(uint32_t utc);
bool transmit(bool advert);
int contacts();
const char *destination(int id);
const char *peerInfo(int id, bool reset);
bool pinned(int id, bool toggle);
bool profileSave(const char *name, const char *tag);
extern State app;
constexpr int bg = 0x09121e, card = 0x142437, white = 0xf1f6fc, muted = 0x93adc2, mint = 0x52edba,
              blue = 0x63b8ff, gold = 0xffc267, pink = 0xff7d89;
const char *const titles[] = {"Idle",         "MeshCore",      "LoRaWAN Monitor", "Freq Scanner",
                              "Signal Meter", "Field Testing", "Settings"};
const int colors[] = {mint, mint, blue, 0xc19afe, gold, 0x61e3ef, 0xacbdcc};
enum Action {
    Back = 10,
    Left,
    Middle,
    Right,
    More,
    Extra,
    Less,
    Plus,
    Prev,
    Next,
    Option,
    Confirm,
    Dfu,
    EnterDfu,
    EditUtc,
    ProfileMenu,
    Case,
    Hold,
    Peak,
    Records,
    Health,
    Phone,
    Diagnostic,
    Range,
    Occupancy,
    Security,
    Graph = 50,
    Key = 100
};
struct Hit {
    int x, y, w, h, id;
};
Hit hits[48];
int numHits;
char buffer[96];
const char *fmt(const char *format, ...) {
    va_list a;
    va_start(a, format);
    vsnprintf(buffer, sizeof buffer, format, a);
    va_end(a);
    return buffer;
}
void hit(int x, int y, int w, int h, int id) {
    if (numHits < 48)
        hits[numHits++] = {x, y, w, h, id};
}
void button(int x, int y, int w, int h, int id, const char *label, int color = white) {
    hit(x, y, w, h, id);
    box(x, y, w, h, card, 6);
    int size = int(strlen(label)) * 12 <= w - 6 ? 2 : 1;
    text(x + (w - strlen(label) * 6 * size) / 2, y + (h - 7 * size) / 2, size, color, label);
}
void row(int a, const char *l, int b, const char *m, int c, const char *r) {
    button(6, 194, 99, 41, a, l);
    button(110, 194, 100, 41, b, m, blue);
    button(215, 194, 99, 41, c, r, mint);
}
int height(int db, int maxH) {
    return db >= -40 ? maxH : db < -130 ? 1 : 1 + (db + 130) * (maxH - 1) / 90;
}
int strength(int db) {
    return db < -105 ? pink : db < -85 ? gold : mint;
}
// Simple pixel glyphs shared by the TFT and simulator.
void glyph(int x, int y, int id, int a) {
    static const uint16_t icons[][9] = {
        {0x7fe, 0x801, 0x801, 0x949, 0x801, 0x801, 0x7be, 0x060, 0x040},
        {0x204, 0x492, 0x801, 0x891, 0x801, 0x492, 0x204, 0x090, 0x090},
        {0x020, 0x020, 0x020, 0x120, 0x128, 0x528, 0x52a, 0x52a, 0xfff},
        {0x003, 0x003, 0x01b, 0x01b, 0x0db, 0x0db, 0x6db, 0x6db, 0x6db},
        {0x0f0, 0x108, 0x264, 0x264, 0x204, 0x108, 0x090, 0x060, 0x060},
        {0x300, 0xfff, 0x300, 0x00c, 0xfff, 0x00c, 0x060, 0xfff, 0x060}};
    for (int j = 0; j < 9; j++)
        for (int i = 0; i < 12; i++)
            if (icons[id - 1][j] & (2048 >> i))
                box(x + i * 2, y + j * 2, 2, 2, a);
}
bool digits = false;
const char *keyset() {
    return digits      ? "1234567890@#$/%&*()_+=:;,.'!?-"
           : app.lower ? "qwertyuiopasdfghjkl.zxcvbnm?!-"
                       : "QWERTYUIOPASDFGHJKL.ZXCVBNM?!-";
}
void notice(const char *);
void retune();
#include "monitor_ui.h"
#include "chat_ui.h"
void render() {
    auto &s = app;
    auto &r = s.radio;
    auto &c = r.cfg;
    auto &v = s.levels;
    numHits = 0;
    box(0, 0, 320, 240, bg);
    if (s.asleep)
        return;
    Mode mode = r.mode;
    int accent = colors[mode];
    text(8, 8, 1, accent, mode == Home ? (s.notice[0] ? "ERROR" : "FIELD / 01") : titles[mode]);
    text(122, 8, 1, r.fault ? pink : muted,
         r.fault                            ? "RETRY"
         : mode == Survey                   ? (s.joined ? "JOINED" : "OTAA")
         : mode == Chat                     ? (s.phoneState == 4 ? "MESH+BLE" : "MESH")
         : mode == Home || mode == Settings ? "IDLE"
                                            : "RX");
    text(191, 8, 1, s.gps.ok ? mint : muted, s.gps.ok ? "GPS FIX" : "GPS --");
    text(262, 8, 1, white, s.battery < 0 ? "BAT --" : fmt("BAT %d%%", s.battery));
    box(0, 22, 320, 1, card);
    if (mode == Home) {
        for (int i = 1; i <= 6; i++) {
            int x = 6 + (i - 1) % 2 * 157, y = 29 + (i - 1) / 2 * 70;
            hit(x, y, 151, 64, i);
            box(x, y, 151, 64, card, 8);
            int a = colors[i];
            glyph(x + 12, y + 6, i, a);
            text(x + 121, y + 11, 1, a, fmt("0%d", i));
            const char *main[] = {"",       "MeshCore",   "LoRaWAN", "Scanner",
                                  "Signal", "Field Test", "Settings"};
            const char *sub[] = {"", "MESSAGES", "MONITOR", "FREQUENCY", "METER", "US915", "DEVICE"};
            text(x + 12, y + 28, 2, white, main[i]);
            text(x + 12, y + 48, 1, a, sub[i]);
        }
        return;
    }
    if (mode == Chat && s.panel == 2) {
        button(6, 28, 69, 36, Back, "Back", accent);
        text(86, 30, 1, s.notice[0] ? gold : muted,
             s.notice[0] ? s.notice : "UTC   YYYY-MM-DD HH:MM   /   24 hour");
        char value[] = "____-__-__ __:__";
        for (int i = 0, j = 0; value[i] && s.utcInput[j]; ++i)
            if (value[i] == '_')
                value[i] = s.utcInput[j++];
        text(86, 47, 2, white, value);
        for (int i = 0; i < 9; ++i)
            button(6 + 104 * (i % 3), 70 + 42 * (i / 3), 100, 38, Key + i + 1, fmt("%d", i + 1));
        row(Less, "Del", Key, "0", Confirm, "Set");
        return;
    }
    if ((mode == Chat && s.panel == 1) || (mode == Monitor && s.panel == 6)) {
        text(8, 31, 1, muted,
             s.editMode ? (s.editMode == 3   ? "DEVICE LABEL"
                           : s.editMode == 1 ? "NODE NAME"
                                             : "OPEN HASHTAG")
                        : fmt("TO %.26s", target()));
        text(8, 49, 2, white,
             s.editMode ? s.edit : s.draft + (strlen(s.draft) > 15 ? strlen(s.draft) - 15 : 0));
        button(193, 29, 54, 37, Case, s.lower ? "Aa" : "aA", blue);
        button(252, 29, 62, 37, Option, digits ? "ABC" : "123", blue);
        const char *keys = keyset();
        for (int i = 0; i < 30; i++)
            button(2 + 32 * (i % 10), 72 + 40 * (i / 10), 29, 37, Key + i, fmt("%c", keys[i]));
        button(2, 194, 64, 42, Back, "Back");
        if (!s.editMode)
            button(69, 194, 90, 42, More, "Space");
        button(162, 194, 66, 42, Less, "Del");
        button(231, 194, 87, 42, Confirm, s.editMode ? "Save" : "Send", mint);
        return;
    }
    button(6, 28, 69, 36, Back, s.panel ? "Back" : "Home", accent);
    if (s.notice[0])
        text(81, 42, 1, gold,
             (mode == Survey && !s.panel) || (mode == Settings && s.panel < 2) ? fmt("%.25s", s.notice)
                                                                               : s.notice);
    else if (mode == Chat && s.txError)
        text(81, 42, 1, gold, s.txError);
    else if (mode == Chat)
        text(84, 40, 2, mint, fmt(s.panel ? "%.19s" : "%.11s", target()));
    else if (mode == Settings && s.panel == 4)
        text(86, 40, 2, white, "Diagnostics");
    else if (mode == Settings)
        text(86, 40, 2, white, "FIELD   v0.4");
    else if (mode == Survey)
        text(86, 40, 2, white, fmt("SB%d  %ds", c.bank, c.interval));
    else {
        auto t = r.tune();
        text(84, 33, 2, white,
             fmt("%lu.%03lu MHz", (unsigned long)t.khz / 1000, (unsigned long)t.khz % 1000));
        text(84, 52, 1, muted,
             fmt("SF%d / %d kHz   %s", t.sf, 125 << t.bw,
                 mode == Monitor ? "UPLINK"
                 : mode == Scan  ? "ENERGY"
                                 : "RSSI"));
    }
    if (mode == Chat && s.panel >= 3) {
        chatPanel();
        return;
    }
    if (mode == Settings && s.panel == 4) {
        text(8, 76, 1, muted, hardwareStatus());
        text(8, 97, 2, mint, s.gps.ok ? "Position fix" : "No position fix");
        text(8, 119, 1, white,
             s.gps.ok ? fmt("E7   %ld   %ld", (long)s.gps.lat, (long)s.gps.lon)
                      : "Use open sky for a fix");
        text(8, 140, 1, blue,
             fmt("UTC source   %s", s.gpsTime     ? "GPS"
                                    : s.phoneTime ? "Phone"
                                    : meshTime()  ? "Manual"
                                                  : "Waiting"));
        auto mt = r.chatTune();
        text(8, 159, 1, white,
             fmt("Mesh %lu.%03lu MHz SF%d CR4/%d %d dBm", (unsigned long)mt.khz / 1000,
                 (unsigned long)mt.khz % 1000, mt.sf, mt.cr, r.phonePower));
        button(6, 194, 308, 41, Option, "About & update", blue);
        return;
    }
    if (mode == Settings && s.panel == 2) {
        text(10, 79, 2, white, "RAK10701 Plus");
        text(10, 106, 1, muted, "RUI3 4.1.0   /   nRF52840   /   US915");
        text(10, 126, 1, blue, fmt("Boot   %.32s", bootVersion()));
        text(10, 146, 1, white, hardwareStatus());
        text(10, 168, 1, usbPowered() ? mint : gold,
             usbPowered() ? "USB power detected" : "Connect USB data cable");
        button(6, 194, 308, 41, Dfu, "USB firmware update", blue);
        return;
    }
    if (mode == Settings && s.panel == 3) {
        text(10, 79, 2, gold, "Enter USB DFU?");
        text(10, 107, 1, white, "This restarts the device in update mode.");
        text(10, 125, 1, white, "Unsaved logs and chat history will be lost.");
        text(10, 143, 1, white, "Use a verified application ZIP only.");
        if (usbPowered())
            button(6, 194, 308, 41, EnterDfu, "Restart in DFU", gold);
        else
            text(10, 177, 1, pink, "USB power required");
        return;
    }
    if (mode == Monitor) {
        monitorScreen();
    } else if (mode == Scan && s.panel == 5) {
        text(10, 77, 2, white, "Channel occupancy");
        text(10, 101, 1, muted, "Samples above -100 dBm / tap to lock");
        for (int k = 0; k < 2; k++) {
            int slot = v.extreme(r.bins(), k);
            if (slot < 0) {
                text(10, 138, 1, muted, "Waiting for samples");
                break;
            }
            int f = c.low + slot * c.step;
            button(6, 118 + k * 54, 308, 47, k ? Plus : Less,
                   fmt("%s %d.%d MHz  %d%%  n=%u", k ? "Busy" : "Quiet", f / 10, f % 10,
                       v.occupancy(slot), unsigned(v.total[slot])),
                   k ? gold : mint);
        }
    } else if (mode == Scan && !s.panel) {
        int n = r.bins();
        for (int i = 0; i < n; i++)
            if (v.live[i]) {
                int x = 10 + 300 * i / n, w = 300 * (i + 1) / n - 300 * i / n,
                    h = height(v.live[i], 64);
                box(x, 140 - h, w, h, v.live[i] > v.floor + 10 ? gold : blue);
                box(x, 140 - height(v.peak[i], 64), w, 1, white);
            }
        box(10 + 300 * r.bin / n, 70, 1, 71, mint);
        for (int j = 0; j < 8; j++)
            for (int i = 0; i < 100; i++) {
                int db = v.water[j][i];
                if (db)
                    box(10 + i * 3, 144 + j * 3, 3, 3,
                        db > v.floor + 15  ? gold
                        : db > v.floor + 6 ? blue
                                           : card);
            }
        for (int i = 0; i < 10; i++)
            hit(10 + i * 30, 70, 30, 97, Graph + i);
        hit(6, 168, 308, 25, Occupancy);
        int peak = v.strongest(n);
        text(10, 176, 1, white,
             peak < 0 ? "Scanning for energy"
                      : fmt("Busy %d%%   Peak %d dBm   %d.%d MHz   > Stats", v.occupancy(peak),
                            v.peak[peak], (c.low + peak * c.step) / 10, (c.low + peak * c.step) % 10));
        if (!s.notice[0])
            button(234, 28, 80, 36, Peak, "Peak", gold);
        row(Left, "Setup", Middle, r.locked ? "Sweep" : "Lock", Right, "Reset");
    } else if (mode == Scan) {
        const char *fields[] = {"Start / MHz", "End / MHz", "Step / kHz", "Dwell / ms"};
        int val[] = {c.low, c.high, c.step * 100, c.dwell};
        text(10, 86, 2, muted, fields[s.panel - 1]);
        int z = val[s.panel - 1];
        text(10, 119, 4, white, s.panel < 3 ? fmt("%d.%d", z / 10, z % 10) : fmt("%d", z));
        row(Less, "-", More, "Next", Plus, "+");
    } else if (mode == Meter) {
        text(8, 72, 4, strength(v.last), v.n ? fmt("%d", v.last) : "--");
        text(131, 86, 2, muted, "dBm");
        if (s.packetSnr)
            text(131, 72, 1, blue, fmt("SNR %d", s.snr));
        button(200, 69, 50, 37, Less, "-");
        button(258, 69, 54, 37, Plus, "+");
        button(234, 28, 80, 36, Hold, s.hold ? "Live" : "Hold", s.hold ? gold : blue);
        hit(6, 123, 308, 50, Extra);
        text(9, 139, 1, muted, "Tap to");
        text(9, 151, 1, muted, "reset");
        box(10, 111, 300, 10, card);
        box(10, 111, height(v.last, 300), 10, strength(v.last));
        for (int i = 0; i < v.trace.count; i++) {
            int h = height(v.trace.at(i), 43);
            box(308 - i * 2, 171 - h, 2, h, blue);
        }
        if (v.n)
            text(8, 177, 1, white, fmt("MIN %d    AVG %d    PEAK %d", v.lo, int(v.sum / v.n), v.hi));
        row(Left, "-1 MHz", Middle, "BW", Right, "+1 MHz");
    } else if (mode == Survey) {
        if (s.panel == 1) {
            if (s.log.count) {
                const Point &p = s.log.at(s.cursor);
                text(8, 75, 2, white,
                     fmt("TX %lu   %s", (unsigned long)p.seq, p.ack ? "ACK" : "No ACK"));
                text(8, 101, 1, muted,
                     fmt("Record %d / %d    Uptime %lu s", s.cursor + 1, s.log.count,
                         (unsigned long)p.ms / 1000));
                text(8, 123, 1, p.pos.ok ? mint : gold,
                     p.pos.ok ? fmt("GPS E7  %ld   %ld", (long)p.pos.lat, (long)p.pos.lon)
                              : "No GPS fix");
                text(8, 147, 1, blue,
                     p.received ? fmt("Downlink  %d dBm  SNR %d dB", p.rssi, p.snr)
                                : "No downlink sample");
            } else
                text(8, 107, 2, muted, "No records yet");
            row(Prev, "Older", Next, "Newer", Confirm, "Latest");
            return;
        }
        button(237, 28, 77, 36, Records, "Log", blue);
        text(9, 77, 1, muted, "UPLINKS          DOWNLINKS         FAILED");
        text(8, 93, 3, mint, fmt("%lu", (unsigned long)s.sent));
        text(112, 93, 3, blue, fmt("%lu", (unsigned long)s.down));
        text(222, 93, 3, gold, fmt("%lu", (unsigned long)s.failed));
        text(8, 130, 1, white,
             s.gps.ok ? fmt("GPS E7   %ld   %ld", (long)s.gps.lat, (long)s.gps.lon)
                      : "No fix / logging without coordinates");
        text(8, 151, 1, blue,
             fmt("%d RECORDS  %s  NO ACK %lu%%", s.log.count, s.running ? "ACTIVE" : "PAUSED",
                 s.sent ? (unsigned long)((s.sent - s.acks) * 100 / s.sent) : 0ul));
        text(8, 173, 1, muted,
             s.down ? fmt("LAST DOWNLINK   %d dBm    %d dB", s.rssi, s.snr) : "No downlink samples");
        row(Left, "Interval", Middle, "CSV", Right, s.running ? "Pause" : s.joined ? "Start" : "Join");
    } else if (mode == Chat) {
        if (!s.notice[0] && !s.txError)
            button(226, 28, 88, 36, Phone, s.phoneState ? "BLE on" : "Phone",
                   s.phoneState ? mint : blue);
        else
            hit(226, 28, 88, 36, Phone);
        button(6, 71, 97, 36, More, "To", blue);
        button(109, 71, 100, 36, ProfileMenu, "Profile", blue);
        button(215, 71, 99, 36, Extra, s.sharing ? "GPS shared" : "GPS private",
               s.sharing ? gold : mint);
        if (s.messages.count) {
            const char *m = s.messages.at(s.age).s;
            for (int i = 0; i < 3 && size_t(i * 45) < strlen(m); i++)
                text(8, 116 + i * 15, 1, white, fmt("%.45s", m + i * 45));
        } else
            text(8, 119, 1, muted, "Waiting for advertisements");
        text(8, 170, 1, muted, fmt("RX %d dBm  %d dB   %d peers", s.rssi, s.snr, contacts()));
        uint32_t t = meshTime();
        button(195, 156, 119, 35, EditUtc,
               t ? fmt("%02u:%02u UTC", unsigned(t / 3600 % 24), unsigned(t / 60 % 60)) : "Set UTC",
               s.gpsTime ? mint : gold);
        row(Left, "History", Middle, s.localAdvert ? "Local" : "Advert", Right, "Write");
    } else if (mode == Settings) {
        button(235, 28, 79, 36, Health, "Status", blue);
        button(6, 71, 151, 51, Left, fmt("Light %d", c.light));
        button(163, 71, 151, 51, Middle, fmt("Sleep %dm", c.sleep));
        button(6, 129, 151, 52, Right, fmt("US915 SB%d", c.bank));
        button(163, 129, 151, 52, More,
               r.phoneTune.khz ? "App radio"
               : c.preset      ? "125 kHz"
                               : "62.5 kHz");
        row(Extra, "Sleep", Option, "About", Confirm, s.panel ? "Confirm" : "Reset");
    }
}
void notice(const char *msg) {
    snprintf(app.notice, sizeof app.notice, "%.38s", msg);
}
void clearLevels() {
    static Levels empty;
    app.levels = empty;
}
void tap(int x, int y) {
    auto &s = app;
    auto &r = s.radio;
    auto &c = r.cfg;
    if (s.asleep) {
        s.asleep = false;
        return;
    }
    int id = 0;
    for (int i = 0; i < numHits; i++) {
        auto h = hits[i];
        if (x >= h.x && x < h.x + h.w && y >= h.y && y < h.y + h.h)
            id = h.id;
    }
    if (!id)
        return;
    notice("");
    s.txError = nullptr;
    if (id == Back && r.mode == Chat && s.panel == 13) {
        s.panel = 3;
        return;
    }
    if (id == Back && r.mode == Chat && s.panel >= 9) {
        s.panel = 6;
        s.keyAction = 0;
        return;
    }
    if (id == Back && s.panel) {
        if (r.mode == Monitor) {
            if (s.panel == 6) {
                s.editMode = 0;
                s.panel = 5;
                return;
            }
            if (s.panel == 5) {
                s.panel = 4;
                return;
            }
            s.book.selected = -1;
            inspector.close();
        }
        s.editMode = 0;
        s.panel = 0;
        if (r.mode == Scan)
            save();
        return;
    }
    if (id <= 6 || id == Back) {
        if (change(id == Back ? Home : Mode(id))) {
            inspector.close();
            inspector.session.clear();
            if (r.mode == Monitor)
                s.book.resume(uptime());
            s.hold = false;
            s.age = s.panel = 0;
            clearLevels();
            s.running = false;
            s.sharing = false;
        }
        return;
    }
    if (r.mode == Settings) {
        if (id == Health) {
            s.panel = 4;
            return;
        }
        if (id == Option) {
            s.panel = 2;
            return;
        }
        if (id == Dfu && s.panel == 2) {
            s.panel = 3;
            return;
        }
        if (id == EnterDfu && s.panel == 3) {
            s.panel = 2;
            if (usbPowered())
                requestDfu();
            else
                notice("USB power lost");
            return;
        }
        if (id == Confirm) {
            if (!s.panel) {
                s.panel = 1;
                notice("Reset preferences only?");
                return;
            }
            if (!resetPhoneRadio()) {
                notice("Mesh settings unavailable");
                return;
            }
            c = Config();
            s.joined = false;
            notice("Preferences reset");
        }
        s.panel = 0;
        if (id == Left)
            c.light = c.light % 10 + 1;
        if (id == Middle)
            c.sleep = (c.sleep + 1) % 6;
        if (id == Right) {
            c.bank = c.bank % 8 + 1;
            s.joined = false;
        }
        if (id == More) {
            bool custom = r.phoneTune.khz;
            if (!resetPhoneRadio()) {
                notice("Mesh settings unavailable");
                return;
            }
            if (!custom)
                c.preset ^= 1;
        }
        if (id == Extra)
            s.asleep = true;
        if (id != Extra)
            save();
    } else if (r.mode == Monitor) {
        monitorTap(id);
    } else if (r.mode == Scan) {
        if (id == Occupancy) {
            s.panel = 5;
            return;
        }
        if (s.panel == 5) {
            int slot = s.levels.extreme(r.bins(), id == Plus);
            if (slot >= 0) {
                r.bin = slot;
                r.locked = true;
                s.panel = 0;
                retune();
            }
            return;
        }
        if (id == Peak || (id >= Graph && id < Graph + 10)) {
            int slot =
                id == Peak ? s.levels.strongest(r.bins()) : ((id - Graph) * 2 + 1) * r.bins() / 20;
            if (slot < 0) {
                notice("No samples yet");
                return;
            }
            r.bin = slot;
            r.locked = true;
            retune();
            return;
        }
        if (id == Left)
            s.panel = 1;
        if (id == Middle)
            r.locked = !r.locked;
        if (id == Right)
            clearLevels();
        if (id == More)
            s.panel = s.panel % 4 + 1;
        if (id == Less || id == Plus) {
            int d = id == Plus ? 1 : -1;
            Config candidate = c;
            if (s.panel == 1)
                candidate.low += 10 * d;
            if (s.panel == 2)
                candidate.high += 10 * d;
            if (s.panel == 3)
                candidate.step += d;
            if (s.panel == 4)
                candidate.dwell += 20 * d;
            if (candidate.valid()) {
                c = candidate;
                change(Scan);
                clearLevels();
            }
        }
    } else if (r.mode == Meter) {
        if (id == Hold) {
            s.hold = !s.hold;
            return;
        }
        if (id == Extra) {
            clearLevels();
            s.hold = false;
            s.packetSnr = false;
            return;
        }
        s.hold = false;
        if (id == Middle)
            c.bw = (c.bw + 1) % 3;
        int f = c.meter + (id == Left ? -10 : id == Right ? 10 : id == Plus ? 1 : id == Less ? -1 : 0);
        if (f >= 9020 && f <= 9280)
            c.meter = f;
        change(Meter);
        clearLevels();
        save();
    } else if (r.mode == Survey) {
        if (id == Records) {
            s.cursor = 0;
            s.panel = 1;
            return;
        }
        if (s.panel == 1) {
            if (id == Confirm)
                s.cursor = 0;
            else if (s.log.count)
                s.cursor = (s.cursor + s.log.count + (id == Prev ? 1 : -1)) % s.log.count;
            return;
        }
        if (id == Left) {
            c.interval = c.interval >= 600 ? 30 : c.interval + 30;
            save();
        }
        if (id == Middle)
            exportLog();
        if (id == Right)
            survey();
    } else if (r.mode == Chat) {
        if (chatTap(id))
            return;
        if (id == EditUtc) {
            if (s.gpsTime)
                notice("Clock synced by GPS");
            else {
                s.utcInput[0] = 0;
                s.panel = 2;
            }
            return;
        }
        if (s.panel == 2) {
            size_t count = strlen(s.utcInput);
            if (s.gpsTime) {
                notice("Clock synced by GPS");
                s.panel = 0;
            } else if (id >= Key && id <= Key + 9 && count < 12) {
                s.utcInput[count] = '0' + (id - Key);
                s.utcInput[count + 1] = 0;
            } else if (id == Less && count)
                s.utcInput[count - 1] = 0;
            else if (id == Confirm) {
                uint32_t t = enteredUtc(s.utcInput);
                if (!t)
                    notice("Use UTC YYYY-MM-DD HH:MM (2024-2099)");
                else {
                    s.phoneTime = false;
                    setMeshTime(t);
                    s.panel = 0;
                    notice("UTC set / retry send");
                }
            }
            return;
        }
        size_t n = strlen(s.draft);
        if (id == Extra)
            s.sharing = !s.sharing;
        if (id == Option)
            digits = !digits;
        if ((id >= Key || id == More) && n < 64) {
            s.draft[n] = id == More ? ' ' : keyset()[id - Key];
            s.draft[n + 1] = 0;
        }
        if (id == Less && n)
            s.draft[n - 1] = 0;
        if (id == Left && s.messages.count)
            s.age = (s.age + 1) % s.messages.count;
        if (id == Right)
            s.panel = 1;
        if (id == Confirm || id == Middle) {
            bool adv = id == Middle;
            if (!adv && !n)
                return;
            s.panel = s.age = 0;
            if (transmit(adv)) {
                s.message("Queued", adv ? "Advertisement" : s.draft, adv ? "Advert" : target(),
                          meshTime());
                if (!adv)
                    s.draft[0] = 0;
            }
        }
    }
}
} // namespace field
