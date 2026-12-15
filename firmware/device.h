#pragma once
#include "startup.h"
#include "storage.h"
namespace field {
State app;
Clock rtc;
Entropy rng;
Link port(app);
StaticPoolPacketManager pool(8);
SimpleMeshTables tables;
Messenger chat(app, port, rtc, rng, pool, tables);
SFE_UBLOX_GNSS gps;
Adafruit_ST7789 lcd(WB_SPI_CS, WB_IO4, WB_IO5);
bool hasGps = false, waiting = false, joining = false, pressed = false;
uint32_t lastTouch = 0, lastFix = 0, redraw = 0, started = 0;
RadioEvents_t events{};
Point inflight{};
Startup startup;
bool touchDetected = false;
// RUI's linker exports the address of the same string used by AT+BOOTVER=?.
extern "C" const char BOOT_VERSION[];
const char *bootVersion() {
    static char value[33];
    for (unsigned i = 0; i < 32; i++) {
        unsigned char b = BOOT_VERSION[i];
        if (b == 0) {
            value[i] = 0;
            break;
        }
        if (b < 32 || b > 126)
            return "Unavailable";
        value[i] = b;
    }
    return value[0] ? value : "Unavailable";
}
const char *hardwareStatus() {
    return fmt("Touch  %s   GNSS  %s", touchDetected ? "FT6336U" : "unconfirmed",
               hasGps ? "online" : "missing");
}
bool usbPowered() {
    uint32_t status = 0;
    return sd_power_usbregstatus_get(&status) == NRF_SUCCESS &&
           (status & POWER_USBREGSTATUS_VBUSDETECT_Msk);
}
void requestDfu() {
    if (!usbPowered() || app.radio.mode != Settings || waiting || joining || port.sending) {
        notice("Check USB power and radio");
        return;
    }
    // Identical RUI entry point to AT+BOOT. No erase or package transfer.
    udrv_enter_dfu();
    notice("DFU request failed");
}

// A four-bit indexed screen fits in static RAM, with no whole-frame SPI flicker.
class Canvas : public Adafruit_GFX {
    uint16_t palette[16]{};
    int used = 0;
    // Reuse one indexed buffer for three passes over a stable UI state.
    int top = 0;
    static constexpr int rows = 80;
    uint8_t pixels[rows][160]{};
    uint32_t previous[240]{};

  public:
    Canvas() : Adafruit_GFX(320, 240) {}
    uint8_t color(int rgb) {
        uint16_t c = lcd.color565(rgb >> 16, rgb >> 8, rgb);
        for (int i = 0; i < used; i++)
            if (palette[i] == c)
                return i;
        if (used == 16)
            return 0;
        palette[used] = c;
        return used++;
    }
    bool visible(int y, int height) const { return y + height > top && y < top + rows; }
    void beginBand(int origin) { top = origin; }
    void drawPixel(int16_t x, int16_t y, uint16_t v) override {
        y -= top;
        if (x < 0 || y < 0 || x >= 320 || y >= rows)
            return;
        auto &p = pixels[y][x / 2];
        p = x & 1 ? (p & 15) | (v << 4) : (p & 240) | v;
    }
    void flush() {
        uint16_t line[320];
        for (int y = top; y < top + rows; y++) {
            auto *p = pixels[y - top];
            uint32_t h = crc(p, 160);
            if (h == previous[y])
                continue;
            previous[y] = h;
            for (int i = 0; i < 160; i++) {
                line[2 * i] = palette[p[i] & 15];
                line[2 * i + 1] = palette[p[i] >> 4];
            }
            lcd.drawRGBBitmap(0, y, line, 320, 1);
        }
    }
} canvas;
void box(int x, int y, int w, int h, int rgb, int radius) {
    if (!canvas.visible(y, h))
        return;
    if (radius)
        canvas.fillRoundRect(x, y, w, h, radius, canvas.color(rgb));
    else
        canvas.fillRect(x, y, w, h, canvas.color(rgb));
}
void text(int x, int y, int size, int rgb, const char *t) {
    if (!canvas.visible(y, 8 * size))
        return;
    canvas.setCursor(x, y);
    canvas.setTextColor(canvas.color(rgb));
    canvas.setTextSize(size);
    while (*t) {
        unsigned char ch = *t++;
        canvas.write(ch >= 32 && ch <= 126 ? ch : '?');
    }
}
bool store(Mode m) {
    Record rec{app.radio.cfg, m, 0};
    rec.check = crc(&rec, offsetof(Record, check));
    return writePage(api.system.flash, prefsOffset, (uint8_t *)&rec, sizeof rec);
}
void brightness() {
    analogWrite(WB_IO3, app.asleep ? 0 : 100 + app.radio.cfg.light * 15);
}
#include "phone_device.h"
uint32_t uptime() {
    return millis();
}
void exportActivity() {
    const auto &h = app.book.nodes[app.book.selected];
    Serial.println(activityHeader);
    for (int i = h.recent.count - 1; i >= 0; i--)
        Serial.println(activityRow(h, h.recent.at(i)));
    notice("Activity sent to USB");
}
bool restoreGroup(int idx) {
    return chat.restoreGroup(idx);
}
bool resetPhoneRadio() {
    if (!app.radio.phoneTune.khz && app.radio.phonePower == 10)
        return true;
    auto &v = chat.store.beginEdit();
    v.freq = 0;
    v.repeat = 0;
    v.power = 10;
    if (!chat.store.commit())
        return false;
    chat.loadRadio();
    return true;
}
void save() {
    if (!store(Home))
        notice("Preferences write failed");
    brightness();
}
void exportLog() {
    Serial.println("uptime_ms,seq,fix,latitude_e7,longitude_e7,downlink,rssi_dbm,snr_db,ack");
    for (int i = app.log.count - 1; i >= 0; i--) {
        const auto &p = app.log.at(i);
        Serial.printf("%lu,%lu,%d,%ld,%ld,%d,%d,%d,%d\r\n", (unsigned long)p.ms, (unsigned long)p.seq,
                      p.pos.ok, (long)p.pos.lat, (long)p.pos.lon, p.received, p.rssi, p.snr, p.ack);
    }
    notice("CSV sent to USB serial");
}
int contacts() {
    return chat.getNumContacts();
}
const char *destination(int id) {
    static ContactInfo c;
    if (id < 2)
        return app.groupName[id];
    return chat.getContactByIdx(MAX_ANON_CONTACTS + id - 2, c) ? c.name : "Unknown";
}
const char *peerInfo(int id, bool reset) {
    const uint8_t *key = chat.self_id.pub_key;
    int route = -1;
    if (id >= 2) {
        static ContactInfo c;
        if (!chat.getContactByIdx(MAX_ANON_CONTACTS + id - 2, c))
            return "Unavailable";
        ContactInfo *contact = chat.lookupContactByPubKey(c.id.pub_key, PUB_KEY_SIZE);
        if (!contact)
            return "Unavailable";
        if (reset)
            chat.resetPathTo(*contact);
        key = contact->id.pub_key;
        route = contact->out_path_len;
    }
    return fmt("%02X%02X%02X%02X%02X%02X   %s", key[0], key[1], key[2], key[3], key[4], key[5],
               route < 0      ? "My public key"
               : route == 255 ? "Flood"
                              : "Learned route");
}
bool pinned(int id, bool toggle) {
    return chat.pinned(id, toggle);
}
bool profileSave(const char *name, const char *tag) {
    static Profile p;
    p = chat.profile;
    strcpy(p.name, name);
    strcpy(p.tag, tag);
    return chat.saveProfile(p);
}
uint32_t meshTime() {
    return rtc.getCurrentTime();
}
void setMeshTime(uint32_t utc) {
    rtc.setCurrentTime(utc);
}
bool transmit(bool adv) {
    return chat.send(adv);
}
void received(uint8_t *p, uint16_t n, int16_t db, int8_t snr) {
    if (!n || n > 255)
        return;
    if (app.radio.mode == Monitor)
        app.monitor(p, n, millis(), db, snr);
    else if (app.radio.mode == Meter) {
        if (app.hold)
            return;
        app.snr = snr;
        app.lastSignal = millis();
        app.packetSnr = true;
    } else if (app.radio.mode == Chat && !port.len) {
        memcpy(port.data, p, n);
        port.len = n;
        app.rssi = db;
        app.snr = snr;
    }
}
void tuneRadio(bool init) {
    auto &r = app.radio;
    Tune t = r.tune();
    if (init) {
        events.RxDone = received;
        events.TxDone = []() { port.sending = false; };
        events.TxTimeout = []() {
            port.sending = false;
            app.radio.fault = true;
        };
        events.RxError = []() {
            if (app.radio.mode == Chat)
                app.meshErrors++;
            if (app.radio.mode >= Chat && app.radio.mode <= Meter)
                Radio.Rx(0);
        };
        Radio.Init(&events);
    }
    Radio.Standby();
    Radio.SetChannel(t.khz * 1000);
    bool meshMode = r.mode == Chat;
    if (meshMode)
        Radio.SetTxConfig(MODEM_LORA, r.phonePower, 0, t.bw, t.sf, t.cr - 4, 16, false, true, 0, 0,
                          false, 60000);
    Radio.SetRxConfig(MODEM_LORA, t.bw, t.sf, meshMode ? t.cr - 4 : 1, 0, meshMode ? 16 : 8, 0, false,
                      0, true, 0, 0, false, true);
    Radio.SetMaxPayloadLength(MODEM_LORA, 255);
    Radio.SetPublicNetwork(r.mode == Monitor);
    uint16_t sync = r.mode == Monitor ? 0x3444 : 0x1424;
    r.fault = Radio.Read(0x740) != (sync >> 8) || Radio.Read(0x741) != (sync & 255);
    if (!r.fault)
        Radio.Rx(0);
    r.schedule(millis());
}
void retune() {
    tuneRadio(false);
}
bool change(Mode m) {
    auto &r = app.radio;
    if (waiting || joining || port.sending || pool.getOutboundTotal() || chat.pending) {
        notice("Radio busy / wait");
        return false;
    }
    if (r.mode == Chat && m != Chat)
        stopPhone();
    bool raw = m >= Chat && m <= Meter;
    if (m == Survey)
        app.joined = false;
    if (raw || m == Survey) {
        int wan = m == Survey;
        if (api.lorawan.nwm.get() != wan) {
            if (!store(m) || !api.lorawan.nwm.set(wan)) {
                notice("Mode switch failed");
                return false;
            }
            delay(150);
            api.system.reboot();
            return false;
        }
    }
    if (r.mode >= Chat && r.mode <= Meter)
        Radio.Sleep();
    port.len = 0;
    app.packetSnr = false;
    r.enter(m, millis());
    if (raw) {
        if (m == Chat && !chat.init()) {
            r.enter(Home, millis());
            notice("Identity error");
            return false;
        }
        tuneRadio(true);
    }
    return true;
}
void survey() {
    if (app.running) {
        app.running = false;
        return;
    }
    if (joining || waiting)
        return;
    if (app.joined) {
        app.running = true;
        app.nextTx = millis();
        return;
    }
    auto &wan = api.lorawan;
    uint16_t mask = 1 << (app.radio.cfg.bank - 1);
    if (!wan.band.set(RAK_REGION_US915) || !wan.njm.set(RAK_LORA_OTAA) ||
        !wan.deviceClass.set(RAK_LORA_CLASS_A) || !wan.mask.set(&mask)) {
        notice("US915 setup failed");
        return;
    }
    joining = wan.join(1, 0, 30, 1);
    started = millis();
    notice(joining ? "Joining..." : "Check OTAA provisioning");
}
void joined(int32_t status) {
    joining = false;
    app.joined = status == 0;
    notice(app.joined ? "Joined / tap Start" : "Join failed");
}
void uplink(int32_t status) {
    if (!waiting)
        return;
    waiting = false;
    if (status == 0) {
        ++app.sent;
        inflight.ack = api.lorawan.cfs.get();
        if (inflight.ack)
            ++app.acks;
        app.log.push(inflight);
    } else
        ++app.failed;
}
void downlink(SERVICE_LORA_RECEIVE_T *d) {
    if (app.radio.mode != Survey)
        return;
    ++app.down;
    app.rssi = d->Rssi;
    app.snr = d->Snr;
    if (waiting) {
        inflight.received = true;
        inflight.rssi = d->Rssi;
        inflight.snr = d->Snr;
    } else if (app.log.count && millis() - inflight.ms < 10000) {
        auto &last = app.log.items[(app.log.head + 127) % 128];
        if (last.seq == inflight.seq) {
            last.received = true;
            last.rssi = d->Rssi;
            last.snr = d->Snr;
        }
    }
}
void tickRadio(uint32_t now) {
    auto &r = app.radio;
    if (r.mode == Survey) {
        if ((joining || waiting) && now - started > 90000) {
            app.running = false;
            notice("MAC timeout / restarting");
            api.system.reboot();
            return;
        }
        if (app.running && !waiting && int32_t(now - app.nextTx) >= 0) {
            static uint8_t bytes[11];
            inflight = {now, app.sent + app.failed + 1, app.gps, 0, 0, false};
            payload(bytes, inflight.seq, inflight.pos);
            started = now;
            waiting = true;
            if (!api.lorawan.send(11, bytes, 10, true, 1)) {
                waiting = false;
                ++app.failed;
            }
            app.nextTx = now + r.cfg.interval * 1000u;
        }
        return;
    }
    if (r.mode < Chat || r.mode > Meter)
        return;
    if (r.fault) {
        if (r.ready(now))
            tuneRadio(true);
        return;
    }
    if (r.mode == Chat) {
        if (r.pendingTune && !chat.radioBusy()) {
            port.len = 0;
            tuneRadio(false);
            r.pendingTune = false;
            return;
        }
        chat.loop();
        return;
    }
    if (r.mode == Meter && !app.hold && now - app.lastSignal > 5000)
        app.packetSnr = false;
    if (!r.ready(now))
        return;
    if (r.mode == Meter && app.hold) {
        r.schedule(now);
        return;
    }
    if (r.mode == Scan || r.mode == Meter)
        app.levels.sample(Radio.Rssi(MODEM_LORA), r.bin);
    if (r.mode == Meter || r.locked) {
        r.schedule(now);
        return;
    }
    r.bin = (r.bin + 1) % r.slots();
    if (!r.bin && r.mode == Scan)
        app.levels.sweep(r.bins());
    tuneRadio(false);
}
int startupCommand(SERIAL_PORT source, char *, stParam *param) {
    if (!param || param->argc != 1 || !startup.command(source == SERIAL_USB0, param->argv[0]))
        return AT_PARAM_ERROR;
    Serial.printf("ATC+FIELD=%s\r\n", startup.status());
    return AT_OK;
}
void startDevice() {
    Serial.begin(115200, RAK_AT_MODE);
    uint32_t reason = 0;
    bool dog = sd_power_reset_reason_get(&reason) == NRF_SUCCESS && (reason & POWER_RESETREAS_DOG_Msk);
    if (dog)
        sd_power_reset_reason_clr(POWER_RESETREAS_DOG_Msk);
    api.system.wdt.enable(16000);
    startup.begin(millis(), usbPowered(), dog, bootVersion());
    static char cmd[] = "FIELD", usage[] = "USB startup status (?), HOLD or RUN";
    if (!api.system.atMode.add(cmd, usage, cmd, startupCommand))
        Serial.println("Field: USB hold command unavailable");
}
void startPeripherals() {
    pinMode(WB_IO2, OUTPUT);
    digitalWrite(WB_IO2, HIGH);
    pinMode(WB_IO3, OUTPUT);
    digitalWrite(WB_IO3, LOW);
    Wire.begin();
    analogReadResolution(10);
    udrv_trng_init();
    lcd.init(240, 320);
    lcd.setRotation(3);
    pinMode(WB_IO5, INPUT_PULLUP);
    pinMode(WB_IO6, INPUT_PULLUP);
    canvas.setTextWrap(false);
    delay(100);
    Wire.beginTransmission(0x38);
    Wire.write((uint8_t)0xa0);
    touchDetected =
        !Wire.endTransmission() && Wire.requestFrom((uint8_t)0x38, (uint8_t)1) == 1 && Wire.read() == 2;
    api.system.wdt.reset();
    hasGps = gps.begin();
    if (hasGps) {
        gps.setI2COutput(COM_TYPE_UBX);
        enableNavigation(gps);
    }
    api.lorawan.registerJoinCallback(joined);
    api.lorawan.registerRecvCallback(downlink);
    api.lorawan.registerSendCallback(uplink);
    static Profile profile{};
    if (api.system.flash.get(profileOffset, (uint8_t *)&profile, sizeof profile) && profile.valid()) {
        chat.profile = profile;
        strcpy(app.node, profile.name);
        strcpy(app.hashtag, profile.tag);
    }
    Record rec{};
    if (api.system.flash.get(prefsOffset, (uint8_t *)&rec, sizeof rec) && rec.valid()) {
        app.radio.cfg = rec.cfg;
        if (rec.resume >= Chat && rec.resume <= Survey &&
            (rec.resume == Survey) == (api.lorawan.nwm.get() == 1) && store(Home))
            change(Mode(rec.resume));
    }
    brightness();
    lastTouch = millis();
}
void pollDevice() {
    api.system.wdt.reset();
    uint32_t now = millis();
    if (startup.startOnce(now)) {
        startPeripherals();
        startup.ready();
        return;
    }
    if (!startup.running()) {
        // Return to rui_running() so USB commands work before any external I/O.
        static uint32_t report = 0;
        if (now - report >= 5000) {
            report = now;
            Serial.printf("Field: %s / USB console\r\n", startup.status());
        }
        delay(10);
        return;
    }
    tickRadio(now);
    if (app.radio.mode == Chat)
        tickPhone(now);
    static uint32_t poll = 0;
    static bool button = false;
    if (now - poll >= 30) {
        bool held = digitalRead(WB_IO5) == LOW;
        if (button && !held) {
            app.asleep = !app.asleep;
            if (app.asleep && app.radio.mode == Monitor) {
                inspector.close();
                inspector.session.clear();
                app.book.selected = -1;
                app.editMode = 0;
                app.panel = 0;
            }
            brightness();
            lastTouch = now;
            redraw = now;
        }
        button = held;
        poll = now;
        Wire.beginTransmission(0x38);
        Wire.write((uint8_t)2);
        if (!Wire.endTransmission() && Wire.requestFrom((uint8_t)0x38, (uint8_t)5) == 5) {
            bool down = (Wire.read() & 15) == 1;
            int y = (Wire.read() & 15) << 8;
            y |= Wire.read();
            int x = (Wire.read() & 15) << 8;
            x |= Wire.read();
            if (down && !pressed && x < 320 && y < 240) {
                lastTouch = now;
                tap(319 - x, y);
                brightness();
                redraw = now;
            }
            pressed = down;
        }
    }
    static uint32_t sensors = 0;
    if (now - sensors >= 500) {
        sensors = now;
        int32_t temp;
        if (app.radio.mode == Chat && sd_temp_get(&temp) == NRF_SUCCESS)
            app.chipTemp = temp * 10 / 4;
        int bat = analogRead(WB_A0);
        app.batteryMv = (bat * 6300 + 500) / 1000;
        app.battery = bat >= 635 ? 100 : bat >= 604 ? 75 : bat >= 584 ? 50 : bat >= 562 ? 25 : 0;
        if (hasGps) {
            uint32_t utc = readNavigation(gps, app.gps, now, lastFix);
            if (utc) {
                setMeshTime(utc);
                app.synced();
            }
        }
        if (app.radio.cfg.sleep && now - lastTouch >= 60000u * app.radio.cfg.sleep) {
            if (app.radio.mode == Monitor) {
                inspector.close();
                inspector.session.clear();
                app.book.selected = -1;
                app.editMode = 0;
                app.panel = 0;
            }
            app.asleep = true;
            brightness();
        }
    }
    if (!app.asleep && int32_t(now - redraw) >= 0) {
        for (int y = 0; y < 240; y += 80) {
            canvas.beginBand(y);
            render();
            canvas.flush();
        }
        redraw = now + 250;
    }
    delay(2);
}
} // namespace field
