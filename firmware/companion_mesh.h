// Included in Messenger. Use the same dispatcher and identity for BLE and the TFT.
void loadRadio() {
    const auto &c = store.cfg;
    s.radio.phoneTune = {c.freq, c.sf, bwIndex(c.width), c.cr};
    s.radio.phonePower = c.power;
}
void restorePhonePeers() {
    for (const auto &item : store.cfg.peers)
        if (item.type) {
            ContactInfo c{};
            item.restore(c);
            addContact(c);
        }
}
void applyChannels() {
    for (int i = 0; i < 2; i++) {
        auto &slot = store.cfg.channels[i];
        s.customChannel[i] = slot.set;
        if (slot.set) {
            ChannelDetails ch{};
            memcpy(ch.name, slot.name, 32);
            memcpy(ch.channel.secret, slot.secret, 16);
            setChannel(i, ch);
            strcpy(s.groupName[i], slot.name[0] ? slot.name : "(empty)");
        }
    }
}
bool radioBusy() {
    return link.sending || _mgr->getOutboundTotal() || pending;
}
mesh::Packet *ownAdvert() {
    int32_t x, y;
    if (phone.position(s, x, y))
        return createSelfAdvert(s.node, x / 1e6, y / 1e6);
    return createSelfAdvert(s.node);
}
bool allowPacketForward(const mesh::Packet *) override {
    return store.cfg.repeat && s.radio.chatTune().khz == 918000;
}
float getAirtimeBudgetFactor() const override {
    return store.cfg.air / 1000.f;
}
int calcRxDelay(float score, uint32_t airTime) const override {
    if (!store.cfg.rx)
        return 0;
    float wait = powf(store.cfg.rx / 1000.f, 0.85f - score) - 1;
    return wait > 0 ? int(wait * airTime) : 0;
}
uint8_t getExtraAckTransmitCount() const override {
    return store.cfg.multi;
}
bool isAutoAddEnabled() const override {
    return !(store.cfg.manual & 1);
}
bool shouldAutoAddContactType(uint8_t type) const override {
    return isAutoAddEnabled() || (type >= 1 && type <= 4 && (store.cfg.autoAdd & (1 << type)));
}
uint8_t getAutoAddMaxHops() const override {
    return store.cfg.hops;
}
bool shouldOverwriteWhenFull() const override {
    return (store.cfg.autoAdd & 1) && !s.draft[0] && !pending && phone.iter < 0;
}
void scoped(mesh::Packet *pkt, uint32_t delayMs, bool advert = false) {
    const auto &cfg = store.cfg;
    const uint8_t *key = advert || phone.scopeMode == 0 ? cfg.scopeKey : phone.scope;
    static const uint8_t zero[16] = {};
    if ((!advert && phone.scopeMode == 2) || !memcmp(key, zero, 16)) {
        sendFlood(pkt, delayMs, cfg.hash + 1);
        return;
    }
    // TransportKey::calcTransportCode uses HMAC-SHA256 over type and payload.
    SHA256 h;
    uint8_t type = pkt->getPayloadType();
    uint16_t codes[2] = {};
    h.resetHMAC(key, 16);
    h.update(&type, 1);
    h.update(pkt->payload, pkt->payload_len);
    h.finalizeHMAC(key, 16, codes, 2);
    if (!codes[0])
        codes[0] = 1;
    if (codes[0] == 65535)
        codes[0] = 65534;
    sendFlood(pkt, codes, delayMs, cfg.hash + 1);
}
void sendFloodScoped(const ContactInfo &, mesh::Packet *p, uint32_t ms) override {
    scoped(p, ms);
}
void sendFloodScoped(const mesh::GroupChannel &, mesh::Packet *p, uint32_t ms) override {
    scoped(p, ms);
}
struct Advert {
    uint8_t key[32]{}, path[64]{}, route = OUT_PATH_UNKNOWN, len = 0, bytes[176]{};
    uint32_t received = 0;
};
Advert adverts[MAX_CONTACTS];
unsigned advertCursor = 0;
Advert *advertFor(const uint8_t *key, bool add = false) {
    for (auto &a : adverts)
        if ((a.len || a.route != OUT_PATH_UNKNOWN) && !memcmp(a.key, key, 32))
            return &a;
    if (!add)
        return nullptr;
    auto &a = adverts[advertCursor++ % MAX_CONTACTS];
    a = Advert{};
    memcpy(a.key, key, 32);
    return &a;
}
int getBlobByKey(const uint8_t k[], int n, uint8_t destBuf[]) override {
    auto a = n == 32 ? advertFor(k) : nullptr;
    if (!a)
        return 0;
    memcpy(destBuf, a->bytes, a->len);
    return a->len;
}
bool putBlobByKey(const uint8_t k[], int n, const uint8_t bytes[], int len) override {
    if (n != 32 || len <= 0 || len > 176)
        return false;
    auto a = advertFor(k, true);
    memcpy(a->bytes, bytes, len);
    a->len = len;
    return true;
}
void onDiscoveredContact(ContactInfo &c, bool fresh, uint8_t pathLen, const uint8_t *path) override {
    if (path && mesh::Packet::isValidPathLen(pathLen)) {
        auto a = advertFor(c.id.pub_key, true);
        a->received = clock.getCurrentTime();
        a->route = mesh::Packet::copyPath(a->path, path, pathLen);
    }
    if (phone.connected) {
        if (fresh)
            phone.advertNotice.contact(0x8a, c);
        else {
            phone.advertNotice.start(0x80, 33);
            memcpy(phone.advertNotice.data + 1, c.id.pub_key, 32);
        }
    }
    if (fresh || !c.last_advert_timestamp)
        s.message("Found", c.name, c.name, clock.getCurrentTime(), true);
}
void onContactOverwrite(const uint8_t *key) override {
    phone.keyEvent(0x8f, key);
    if (auto a = advertFor(key))
        *a = Advert{};
    if (s.recipient >= 2)
        s.recipient = 0;
    s.rangePeer = -1;
    if (store.cfg.find(key)) {
        *store.beginEdit().find(key) = StoredContact{};
        if (!store.commit())
            s.message("Phone", "Contact storage failed");
    }
}
void onContactsFull() override {
    s.message("System", "Contact list full / remove a peer");
    PhoneFrame f;
    f.start(0x90, 1);
    phone.event(f);
}
void onContactPathUpdated(const ContactInfo &c) override {
    phone.keyEvent(0x81, c.id.pub_key);
}
void logRxRaw(float snr, float rssi, const uint8_t raw[], int n) override {
    if (!phone.connected || n < 1 || n > 173)
        return;
    auto &f = phone.log;
    f.start(0x88, n + 3);
    f.data[1] = int8_t(snr * 4);
    f.data[2] = int8_t(rssi);
    memcpy(f.data + 3, raw, n);
}
void onCommandDataRecv(const ContactInfo &c, mesh::Packet *pkt, uint32_t t, const char *txt) override {
    markConnectionActive(c);
    phone.receive(c.id.pub_key, 0, pkt, t, txt, TXT_TYPE_CLI_DATA);
}
void onCLICommandRecv(const ContactInfo &c, mesh::Packet *pkt, uint32_t t, const char *txt,
                      char *out) override {
    out[0] = 0;
    markConnectionActive(c);
    phone.receive(c.id.pub_key, 0, pkt, t, txt, TXT_TYPE_CLI_COMMAND);
}
void onSignedMessageRecv(const ContactInfo &c, mesh::Packet *pkt, uint32_t t, const uint8_t *who,
                         const char *txt) override {
    markConnectionActive(c);
    phone.receive(c.id.pub_key, 0, pkt, t, txt, TXT_TYPE_SIGNED_PLAIN, who);
    s.message(c.name, txt, c.name, t, true);
}
void onChannelDataRecv(const mesh::GroupChannel &ch, mesh::Packet *pkt, uint16_t kind,
                       const uint8_t *data, size_t n) override {
    int idx = findChannelIdx(ch);
    if (idx < 0 || (s.customChannel[idx] && !store.cfg.channels[idx].name[0]) || n > 167 ||
        (phone.consuming && phone.inbox.count == 12))
        return;
    PhoneFrame f;
    f.start(27, 9 + n);
    f.data[1] = int8_t(pkt->getSNR() * 4);
    f.data[4] = idx;
    f.data[5] = pkt->isRouteFlood() ? pkt->path_len : 0xff;
    f.data[6] = kind;
    f.data[7] = kind >> 8;
    f.data[8] = n;
    memcpy(f.data + 9, data, n);
    phone.inbox.push(f);
    phone.tickle = true;
}
uint8_t onContactRequest(const ContactInfo &c, uint32_t stamp, const uint8_t *data, uint8_t n,
                         uint8_t *reply) override {
    if (n < 2 || data[0] != 3)
        return 0;
    int mask = 0;
    for (int i = 0; i < 3; i++) {
        int mode = (store.cfg.telemetry >> (2 * i)) & 3;
        if (mode == 2 || (mode == 1 && (c.flags & (2 << i))))
            mask |= 1 << i;
    }
    mask &= ~data[1];
    if (!(mask & 1))
        return 0;
    memcpy(reply, &stamp, 4);
    return 4 + phone.measure(s, reply + 4, mask);
}
void onContactResponse(const ContactInfo &c, const uint8_t *data, uint8_t n) override {
    if (!phone.connected || n < 4 || n > 172)
        return;
    uint32_t tag = phone.read32(data);
    bool same = !memcmp(c.id.pub_key, phone.remote, 32);
    PhoneFrame f;
    if (same && phone.waiting == 26) {
        bool old = n >= 6 && !memcmp(data + 4, "OK", 2);
        bool ok = n >= 13 && data[4] == RESP_SERVER_LOGIN_OK;
        f.start(old || ok ? 0x85 : 0x86, ok ? 14 : 8);
        memcpy(f.data + 2, c.id.pub_key, 6);
        if (ok) {
            if (data[5])
                startConnection(c, data[5] * 16u);
            f.data[1] = data[6];
            f.put(8, tag);
            f.data[12] = data[7];
            f.data[13] = data[12];
        }
    } else if (same && n > 4 && (phone.waiting == 27 || (phone.waiting == 39 && tag == phone.tag))) {
        f.start(phone.waiting == 27 ? 0x87 : 0x8b, n + 4);
        memcpy(f.data + 2, c.id.pub_key, 6);
        memcpy(f.data + 8, data + 4, n - 4);
    } else {
        f.start(0x8c, n + 2);
        memcpy(f.data + 2, data, n);
        phone.event(f);
        if (same && tag == phone.tag)
            phone.waiting = 0;
        return;
    }
    phone.waiting = 0;
    phone.event(f);
}
bool onContactPathRecv(ContactInfo &c, uint8_t *in, uint8_t ni, uint8_t *out, uint8_t no, uint8_t kind,
                       uint8_t *extra, uint8_t n) override {
    if (kind == PAYLOAD_TYPE_RESPONSE && n > 4 && phone.waiting == 52 &&
        phone.read32(extra) == phone.tag && !memcmp(phone.remote, c.id.pub_key, 32) &&
        mesh::Packet::isValidPathLen(no) && mesh::Packet::isValidPathLen(ni)) {
        PhoneFrame f;
        f.start(0x8d, 8);
        memcpy(f.data + 2, c.id.pub_key, 6);
        f.data[f.len++] = no;
        f.len += mesh::Packet::writePath(f.data + f.len, out, no);
        f.data[f.len++] = ni;
        f.len += mesh::Packet::writePath(f.data + f.len, in, ni);
        phone.waiting = 0;
        phone.event(f);
        return false;
    }
    return BaseChatMesh::onContactPathRecv(c, in, ni, out, no, kind, extra, n);
}
void dataEvent(mesh::Packet *pkt, bool ctrl) {
    if (pkt->payload_len > 172)
        return;
    PhoneFrame f;
    f.start(ctrl ? 0x8e : 0x84, 4 + pkt->payload_len);
    f.data[1] = int8_t(s.snr * 4);
    f.data[2] = s.rssi;
    f.data[3] = ctrl ? pkt->path_len : 255;
    memcpy(f.data + 4, pkt->payload, pkt->payload_len);
    phone.event(f);
}
void onControlDataRecv(mesh::Packet *p) override {
    dataEvent(p, true);
}
void onRawDataRecv(mesh::Packet *p) override {
    dataEvent(p, false);
}
void onTraceRecv(mesh::Packet *p, uint32_t tag, uint32_t auth, uint8_t flags, const uint8_t *snrs,
                 const uint8_t *hashes, uint8_t n) override {
    int count = n >> (flags & 3);
    if (13 + n + count > 176)
        return;
    PhoneFrame f;
    f.start(0x89, 13 + n + count);
    f.data[2] = n;
    f.data[3] = flags;
    f.put(4, tag);
    f.put(8, auth);
    memcpy(f.data + 12, hashes, n);
    memcpy(f.data + 12 + n, snrs, count);
    f.data[f.len - 1] = int8_t(p->getSNR() * 4);
    phone.event(f);
}
