// Included in field after the main device objects.
extern "C" {
int field_phone_pin(uint32_t);
int field_phone_open(const char *);
void field_phone_close(void);
int field_phone_state(char *);
int field_phone_read(uint8_t *);
int field_phone_send(uint8_t *, uint16_t);
}
uint32_t phoneStart = 0, lastPhoneWrite = 0;
void stopPhone() {
    field_phone_close();
    chat.phone.disconnect();
    app.phoneState = 0;
    app.keyAction = 0;
    if (app.panel >= 9 && app.panel <= 12)
        app.panel = 6;
    memset(app.pairing, 0, sizeof app.pairing);
}
void togglePhone() {
    if (app.phoneState) {
        stopPhone();
        return;
    }
    if (app.radio.mode != Chat || !chat.active)
        return;
    if (!field_phone_pin(chat.store.cfg.pin) || !field_phone_open(fmt("MeshCore-%.15s", app.node))) {
        notice("BLE unavailable / retry");
        return;
    }
    app.phoneState = 1;
    phoneStart = millis();
}
void tickPhone(uint32_t now) {
    auto &p = chat.phone;
    if (app.keyAction && (app.asleep || int32_t(app.keyUntil - now) <= 0))
        app.keyAction = 0;
    if (app.rebootPhone) {
        stopPhone();
        delay(150);
        api.system.reboot();
        return;
    }
    app.queuedPhone = p.inbox.count;
    if (!app.phoneState)
        return;
    int state = field_phone_state(app.pairing);
    if (state <= 0 || (state < 4 && now - phoneStart >= 120000)) {
        stopPhone();
        notice(state < 0 ? "BLE queue full" : "Phone link closed");
        return;
    }
    if (state == 2 && app.phoneState != 2) {
        app.asleep = false;
        app.panel = 6;
        app.editMode = 0;
        lastTouch = now;
        brightness();
    }
    app.phoneState = state;
    if (state != 4) {
        app.keyAction = 0;
        return;
    }
    if (!p.reply.len) {
        static uint8_t command[176];
        int n = field_phone_read(command);
        if (n) {
            p.request(chat, command, n);
            volatile uint8_t *wipe = command;
            for (unsigned i = 0; i < sizeof command; i++)
                wipe[i] = 0;
        } else
            p.next(chat);
        lastPhoneWrite = now;
    }
    if (p.reply.len) {
        int result = field_phone_send(p.reply.data, p.reply.len);
        if (result == 1) {
            p.accepted();
            if (app.rebootPhone)
                delay(250);
        } else if (result < 0 || now - lastPhoneWrite > 5000) {
            stopPhone();
            notice("BLE send failed / reconnect");
        }
    }
}
bool checkRange(int id) {
    return chat.rangeTest(id);
}
int repeaters() {
    static ContactInfo c;
    int count = 0;
    for (int i = 0; i < chat.getNumContacts(); i++)
        if (chat.getContactByIdx(MAX_ANON_CONTACTS + i, c) && c.type == 2)
            count++;
    return count;
}
int distanceMeters(int id) {
    static ContactInfo c;
    if (!app.gps.ok || id < 2 || !chat.getContactByIdx(MAX_ANON_CONTACTS + id - 2, c) ||
        (!c.gps_lat && !c.gps_lon))
        return -1;
    double lat = app.gps.lat * 1e-7, lon = app.gps.lon * 1e-7;
    double dy = (c.gps_lat * 1e-6 - lat) * 0.01745329252, dx = (c.gps_lon * 1e-6 - lon) * 0.01745329252;
    double a = sin(dy / 2) * sin(dy / 2) +
               cos(lat * 0.01745329252) * cos(c.gps_lat * 1.745329252e-8) * sin(dx / 2) * sin(dx / 2);
    return int(12742000 * asin(sqrt(a > 1 ? 1 : a)));
}
