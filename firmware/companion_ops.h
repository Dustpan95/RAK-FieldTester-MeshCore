// Companion v14 request handlers. Included in Companion.
void ok() {
    reply.start(0, 1);
}
void sent(int rc, uint32_t token, uint32_t timeout) {
    if (rc == MSG_SEND_FAILED) {
        reply.error(3);
        return;
    }
    reply.start(6, 10);
    reply.data[1] = rc == MSG_SEND_SENT_FLOOD;
    reply.put(2, token);
    reply.put(6, timeout);
}
template <class M> void remoteRequest(M &m, const uint8_t *p, size_t n) {
    uint8_t cmd = p[0];
    size_t at = cmd == 39 ? 4 : cmd == 52 ? 2 : 1;
    if (cmd == 39 && n == 4) {
        reply.start(0x8b, 8);
        memcpy(reply.data + 2, m.self_id.pub_key, 6);
        reply.len += measure(m.s, reply.data + 8, 7);
        return;
    }
    if (n < at + 32 || (cmd == 52 && p[1])) {
        reply.error(6);
        return;
    }
    auto key = p + at;
    if (cmd == 28 || cmd == 29) {
        if (cmd == 29)
            m.stopConnection(key);
        else if (!m.hasConnectionTo(key)) {
            reply.error(2);
            return;
        }
        ok();
        return;
    }
    if (!m.clock.epoch || m.s.radio.fault) {
        reply.error(4);
        return;
    }
    int count = n - at - 32;
    if (((cmd == 57 || cmd == 50) && !count) || (cmd == 57 && count > 124) ||
        (cmd == 26 && (count > 15 || memchr(key + 32, 0, count)))) {
        reply.error(6);
        return;
    }
    auto c = m.lookupContactByPubKey(key, 32);
    if (!c && cmd == 57) {
        ContactInfo temp{};
        memcpy(temp.id.pub_key, key, 32);
        temp.lastmod = m.clock.getCurrentTime();
        if (m.addContact(temp))
            c = m.lookupContactByPubKey(key, 32);
    }
    if (!c) {
        reply.error(2);
        return;
    }
    uint32_t t = 0, timeout = 0;
    int rc;
    if (cmd == 26) {
        char password[16]{};
        memcpy(password, key + 32, count);
        rc = m.sendLogin(*c, password, timeout);
        t = read32(key);
        volatile char *wipe = password;
        for (auto i = 0; i < 16; i++)
            wipe[i] = 0;
    } else if (cmd == 57)
        rc = m.sendAnonReq(*c, key + 32, count, t, timeout);
    else if (cmd == 50)
        rc = m.sendRequest(*c, key + 32, count, t, timeout);
    else if (cmd == 52) {
        uint8_t data[9] = {3, 254};
        m.getRNG()->random(data + 5, 4);
        uint8_t old = c->out_path_len;
        c->out_path_len = OUT_PATH_UNKNOWN;
        rc = m.sendRequest(*c, data, sizeof data, t, timeout);
        c->out_path_len = old;
    } else
        rc = m.sendRequest(*c, cmd == 27 ? 1 : 3, t, timeout);
    if (rc != MSG_SEND_FAILED) {
        tag = t;
        waiting = cmd;
        memcpy(remote, key, 32);
    }
    sent(rc, t, timeout);
}
template <class M> void contacts(M &m, const uint8_t *p, size_t n) {
    auto &s = m.s;
    uint8_t cmd = p[0];
    if (cmd == 18) {
        if (n < 103 || !validPacket(p + 1, n - 1) || !m.importContact(p + 1, n - 1)) {
            reply.error(6);
            return;
        }
        ok();
        return;
    }
    if (cmd == 17 && n == 1) {
        if (!m.clock.epoch) {
            reply.error(4);
            return;
        }
        auto packet = m.ownAdvert();
        if (!packet) {
            reply.error(3);
            return;
        }
        packet->header |= ROUTE_TYPE_FLOOD;
        reply.start(11, 1);
        reply.len += packet->writeTo(reply.data + 1);
        m.releasePacket(packet);
        return;
    }
    if (cmd == 42) {
        auto a = n == 34 ? m.advertFor(p + 2) : nullptr;
        if (!a || !mesh::Packet::isValidPathLen(a->route)) {
            reply.error(2);
            return;
        }
        reply.start(22, 6);
        reply.put(1, a->received);
        reply.data[5] = a->route;
        reply.len += mesh::Packet::writePath(reply.data + 6, a->path, a->route);
        return;
    }
    if (n < 33) {
        reply.error(6);
        return;
    }
    auto c = m.lookupContactByPubKey(p + 1, 32);
    if (cmd == 9) {
        if ((n != 136 && n != 144 && n != 148) || !p[33] || p[33] > 4 ||
            (p[35] != OUT_PATH_UNKNOWN && !mesh::Packet::isValidPathLen(p[35])) ||
            !memcmp(p + 1, m.self_id.pub_key, 32)) {
            reply.error(6);
            return;
        }
        if (c && !c->type) {
            *c = ContactInfo{};
            c = nullptr;
        }
        if (!c && m.getNumContacts() >= MAX_CONTACTS) {
            reply.error(3);
            return;
        }
        ContactInfo v{};
        memcpy(v.id.pub_key, p + 1, 32);
        if (v.isEmptySlot()) {
            reply.error(6);
            return;
        }
        v.type = p[33];
        v.flags = p[34];
        v.out_path_len = p[35];
        if (p[35] != OUT_PATH_UNKNOWN)
            mesh::Packet::writePath(v.out_path, p + 36, p[35]);
        memcpy(v.name, p + 100, 31);
        v.name[31] = 0;
        v.last_advert_timestamp = read32(p + 132);
        if (n >= 144) {
            v.gps_lat = read32(p + 136);
            v.gps_lon = read32(p + 140);
        }
        v.lastmod = n >= 148 ? read32(p + 144) : m.clock.getCurrentTime();
        if (c)
            v.sync_since = c->sync_since;
        auto saved = m.store.beginEdit().find(p + 1, true);
        if (!saved) {
            reply.error(3);
            return;
        }
        saved->capture(v);
        if (!m.store.commit()) {
            reply.error(5);
            return;
        }
        if (c)
            *c = v;
        else if (!m.addContact(v)) {
            reply.error(3);
            return;
        }
        ok();
        return;
    }
    if (!c || !c->type) {
        reply.error(2);
        return;
    }
    if (cmd == 15) {
        if (s.draft[0] || m.pending || iter >= 0) {
            reply.error(4);
            return;
        }
        int pin = m.profile.find(p + 1);
        if (pin >= 0) {
            auto next = m.profile;
            next.peers[pin] = SavedPeer{};
            if (!m.saveProfile(next)) {
                reply.error(5);
                return;
            }
        }
        if (auto saved = m.store.beginEdit().find(p + 1)) {
            *saved = StoredContact{};
            if (!m.store.commit()) {
                reply.error(5);
                return;
            }
        }
        m.stopConnection(p + 1);
        if (!m.removeContact(*c)) {
            reply.error(2);
            return;
        }
        if (auto a = m.advertFor(p + 1))
            *a = typename M::Advert{};
        if (s.recipient >= 2)
            s.recipient = 0;
        s.cursor = 0;
        s.rangePeer = -1;
        ok();
        return;
    }
    if (cmd == 16) {
        if (!m.shareContactZeroHop(*c)) {
            reply.error(2);
            return;
        }
        ok();
        return;
    }
    auto a = m.advertFor(p + 1);
    if (!a || !a->len || a->len > 175) {
        reply.error(2);
        return;
    }
    reply.start(11, 1 + a->len);
    memcpy(reply.data + 1, a->bytes, a->len);
}
static bool validPacket(const uint8_t *p, size_t n) {
    if (n < 2)
        return false;
    unsigned i = (p[0] & 3) == 0 || (p[0] & 3) == 3 ? 5 : 1;
    if (n <= i || !mesh::Packet::isValidPathLen(p[i]))
        return false;
    return n > i + ((p[i] >> 6) + 1) * (p[i] & 63) + 1;
}
template <class M> void packets(M &m, const uint8_t *p, size_t n) {
    if (m.s.radio.fault) {
        reply.error(4);
        return;
    }
    switch (p[0]) {
    case 25:
    case 62: {
        bool channel = p[0] == 62;
        unsigned i = channel ? 3 : 2;
        if (n < i)
            break;
        uint8_t route = p[i - 1];
        unsigned bytes = 0;
        if (mesh::Packet::isValidPathLen(route))
            bytes = ((route >> 6) + 1) * (route & 63);
        else if (!channel || route != OUT_PATH_UNKNOWN)
            break;
        if (n < i + bytes + (channel ? 2 : 4))
            break;
        uint8_t path[64]{};
        memcpy(path, p + i, bytes);
        i += bytes;
        if (channel) {
            ChannelDetails ch{};
            if (!m.getChannel(p[1], ch) || !ch.name[0]) {
                reply.error(2);
                return;
            }
            uint16_t kind = p[i] | (p[i + 1] << 8);
            i += 2;
            if (!kind || n - i > MAX_GROUP_DATA_LENGTH)
                break;
            if (!m.sendGroupData(ch.channel, path, route, kind, p + i, n - i)) {
                reply.error(3);
                return;
            }
        } else {
            auto pkt = m.createRawData(p + i, n - i);
            if (!pkt) {
                reply.error(3);
                return;
            }
            m.sendDirect(pkt, path, route);
        }
        ok();
        return;
    }
    case 36: {
        if (n <= 10)
            break;
        unsigned len = n - 10, stride = 1u << (p[9] & 3);
        if (len % stride || len / stride > MAX_PATH_SIZE || len + 9 > MAX_PACKET_PAYLOAD)
            break;
        auto pkt = m.createTrace(read32(p + 1), read32(p + 5), p[9]);
        if (!pkt) {
            reply.error(3);
            return;
        }
        m.sendDirect(pkt, p + 10, len);
        sent(MSG_SEND_SENT_DIRECT, read32(p + 1),
             m.calcDirectTimeoutMillisFor(m.link.getEstAirtimeFor(len + 11), len / stride));
        return;
    }
    case 55: {
        if (n < 2 || !(p[1] & 128))
            break;
        auto pkt = m.createControlData(p + 1, n - 1);
        if (!pkt) {
            reply.error(3);
            return;
        }
        m.sendZeroHop(pkt);
        ok();
        return;
    }
    case 65: {
        if (n < 5 || !validPacket(p + 2, n - 2))
            break;
        auto pkt = m.obtainNewPacket();
        if (!pkt) {
            reply.error(3);
            return;
        }
        if (!m.tryParsePacket(pkt, p + 2, n - 2)) {
            m.releasePacket(pkt);
            break;
        }
        m.sendPacket(pkt, p[1]);
        ok();
        return;
    }
    }
    reply.error(6);
}
template <class M> void stats(M &m, uint8_t type) {
    auto &s = m.s;
    if (type == 0) {
        reply.start(24, 11);
        reply.put(2, s.batteryMv);
        reply.put(4, millis() / 1000);
        reply.data[8] = m._err_flags;
        reply.data[9] = m._err_flags >> 8;
        reply.data[10] = m._mgr->getOutboundTotal();
    } else if (type == 1) {
        reply.start(24, 14);
        int16_t floor = m.link.getNoiseFloor();
        memcpy(reply.data + 2, &floor, 2);
        reply.data[4] = s.rssi;
        reply.data[5] = int8_t(s.snr * 4);
        reply.put(6, m.getTotalAirTime() / 1000);
        reply.put(10, m.getReceiveAirTime() / 1000);
    } else if (type == 2) {
        reply.start(24, 30);
        reply.put(2, s.meshRx);
        reply.put(6, s.meshTx);
        reply.put(10, m.getNumSentFlood());
        reply.put(14, m.getNumSentDirect());
        reply.put(18, m.getNumRecvFlood());
        reply.put(22, m.getNumRecvDirect());
        reply.put(26, s.meshErrors);
    } else {
        reply.error(6);
        return;
    }
    reply.data[1] = type;
}
template <class M> void identity(M &m, const uint8_t *p, size_t n) {
    auto &s = m.s;
    if (s.asleep || s.keyAction != p[0] || int32_t(s.keyUntil - millis()) <= 0) {
        reply.error(4);
        return;
    }
    s.keyAction = 0;
    if (p[0] == 23 && n == 1) {
        reply.start(14, 65);
        m.self_id.writeTo(reply.data + 1, 64);
        return;
    }
    if (m.radioBusy() || s.draft[0]) {
        reply.error(4);
        return;
    }
    bool reset = p[0] == 51;
    mesh::LocalIdentity id;
    if (reset && n == 6 && !memcmp(p + 1, "reset", 5)) {
        do {
            id = mesh::LocalIdentity(m.getRNG());
        } while (!id.pub_key[0] || id.pub_key[0] == 255);
        m.store.beginEdit() = PhoneConfig{};
        Profile defaults{};
        if (!m.store.commit() || !m.saveProfile(defaults)) {
            reply.error(5);
            return;
        }
    } else if (p[0] == 24 && n == 65 && mesh::LocalIdentity::validatePrivateKey(p + 1)) {
        id.readFrom(p + 1, 64);
    } else {
        reply.error(6);
        return;
    }
    Keys keys{};
    id.writeTo(keys.bytes, 96);
    keys.check = crc(keys.bytes, 96);
    bool done = writePage(api.system.flash, identityOffset, (uint8_t *)&keys, sizeof keys, true);
    volatile uint8_t *wipe = keys.bytes;
    for (int i = 0; i < 96; i++)
        wipe[i] = 0;
    if (!done) {
        reply.error(5);
        return;
    }
    s.rebootPhone = true;
    ok();
}
template <class M> void extended(M &m, const uint8_t *p, size_t n) {
    auto &s = m.s;
    auto &store = m.store;
    auto &cfg = store.cfg;
    uint8_t cmd = *p;
    switch (cmd) {
    case 9:
    case 15:
    case 16:
    case 17:
    case 18:
    case 42:
        contacts(m, p, n);
        return;
    case 26:
    case 27:
    case 28:
    case 29:
    case 39:
    case 50:
    case 52:
    case 57:
        remoteRequest(m, p, n);
        return;
    case 25:
    case 36:
    case 55:
    case 62:
    case 65:
        packets(m, p, n);
        return;
    case 23:
    case 24:
    case 51:
        identity(m, p, n);
        return;
    case 8: {
        if (n < 2 || n > sizeof s.node || memchr(p + 1, 0, n - 1))
            break;
        auto v = m.profile;
        memset(v.name, 0, sizeof v.name);
        memcpy(v.name, p + 1, n - 1);
        if (!m.saveProfile(v)) {
            reply.error(5);
            return;
        }
        ok();
        return;
    }
    case 11:
    case 12: {
        if (m.radioBusy()) {
            reply.error(4);
            return;
        }
        auto &c = store.beginEdit();
        if (cmd == 11) {
            if (n != 11 && n != 12)
                break;
            c.freq = read32(p + 1);
            c.width = read32(p + 5);
            c.sf = p[9];
            c.cr = p[10];
            c.repeat = n == 12 && p[11];
            if (c.freq < 902000 || c.freq > 928000 || bwIndex(c.width) < 0 || c.sf < 5 || c.sf > 12 ||
                c.cr < 5 || c.cr > 8 || (c.repeat && c.freq != 918000))
                break;
        } else {
            if (n != 2 || int8_t(p[1]) < -9 || int8_t(p[1]) > 22)
                break;
            c.power = int8_t(p[1]);
        }
        if (!store.commit()) {
            reply.error(5);
            return;
        }
        m.loadRadio();
        s.radio.pendingTune = true;
        ok();
        return;
    }
    case 14: {
        if (n != 9 && n != 13)
            break;
        int32_t x = read32(p + 1), y = read32(p + 5);
        if (x < -90000000 || x > 90000000 || y < -180000000 || y > 180000000)
            break;
        lat = x;
        lon = y;
        phoneFix = x || y;
        ok();
        return;
    }
    case 19:
        if (n != 7 || memcmp(p + 1, "reboot", 6))
            break;
        if (m.radioBusy() || s.draft[0]) {
            reply.error(4);
            return;
        }
        s.rebootPhone = true;
        ok();
        return;
    case 21:
        if (n != 9 || read32(p + 1) > 20000 || read32(p + 5) > 1000000)
            break;
        store.beginEdit().rx = read32(p + 1);
        store.edit.air = read32(p + 5);
        return save(store);
    case 32: {
        if (n != 50 || p[1] > 1)
            break;
        if (s.draft[0] && s.recipient == p[1]) {
            reply.error(4);
            return;
        }
        auto &ch = store.beginEdit().channels[p[1]];
        ch = StoredChannel{};
        ch.set = 1;
        memcpy(ch.name, p + 2, strnlen((const char *)p + 2, 31));
        memcpy(ch.secret, p + 34, 16);
        if (!memcmp(&ch, &cfg.channels[p[1]], sizeof ch)) {
            ok();
            return;
        }
        if (!store.commit()) {
            reply.error(5);
            return;
        }
        m.applyChannels();
        clearChannel(p[1]);
        ok();
        return;
    }
    case 33:
        memset(signing, 0, sizeof signing);
        signLen = 0;
        reply.start(19, 6);
        reply.put(2, sizeof signing);
        return;
    case 34:
        if (n <= 1)
            break;
        if (signLen < 0 || signLen + n - 1 > sizeof signing) {
            reply.error(signLen < 0 ? 4 : 3);
            return;
        }
        memcpy(signing + signLen, p + 1, n - 1);
        signLen += n - 1;
        ok();
        return;
    case 35:
        if (signLen < 0) {
            reply.error(4);
            return;
        }
        reply.start(20, 65);
        m.self_id.sign(reply.data + 1, signing, signLen);
        memset(signing, 0, sizeof signing);
        signLen = -1;
        return;
    case 37: {
        if (n != 5)
            break;
        uint32_t pin = read32(p + 1);
        if (pin && (pin < 100000 || pin > 999999))
            break;
        store.beginEdit().pin = pin;
        return save(store);
    }
    case 38: {
        if (n < 2 || n > 5 || (n >= 4 && p[3] > 1) || (n == 5 && p[4] > 4))
            break;
        auto &c = store.beginEdit();
        c.manual = p[1];
        if (n >= 3)
            c.telemetry = p[2] & 63;
        if (n >= 5)
            c.multi = p[4];
        if (!store.commit()) {
            reply.error(5);
            return;
        }
        if (n >= 4)
            s.sharing = p[3];
        ok();
        return;
    }
    case 40: {
        reply.start(21, 1);
        reply.len += snprintf((char *)reply.data + 1, 175, "gps:%d", s.phoneGps);
        return;
    }
    case 41:
        if (n != 6 || memcmp(p + 1, "gps:", 4) || (p[5] != '0' && p[5] != '1'))
            break;
        s.phoneGps = p[5] == '1';
        ok();
        return;
    case 43:
        reply.start(23, 9);
        reply.put(1, cfg.rx);
        reply.put(5, cfg.air);
        return;
    case 54:
        if ((n != 2 && n != 18) || p[1] > 1)
            break;
        memset(scope, 0, 16);
        if (n == 18)
            memcpy(scope, p + 2, 16);
        scopeMode = p[1] ? 2 : n == 18 ? 1 : 0;
        ok();
        return;
    case 56:
        if (n != 2)
            break;
        stats(m, p[1]);
        return;
    case 58:
        if (n < 2 || n > 3 || (n == 3 && p[2] > 64))
            break;
        store.beginEdit().autoAdd = p[1];
        if (n == 3)
            store.edit.hops = p[2];
        return save(store);
    case 59:
        reply.start(25, 3);
        reply.data[1] = cfg.autoAdd;
        reply.data[2] = cfg.hops;
        return;
    case 60:
        reply.start(26, 9);
        reply.put(1, 918000);
        reply.put(5, 918000);
        return;
    case 61:
        if (n != 3 || p[1] || p[2] > 2)
            break;
        store.beginEdit().hash = p[2];
        return save(store);
    case 63: {
        if (n != 1 && (n != 48 || !p[1] || !memchr(p + 1, 0, 31)))
            break;
        auto &c = store.beginEdit();
        memset(c.scopeName, 0, 31);
        memset(c.scopeKey, 0, 16);
        if (n == 48) {
            memcpy(c.scopeName, p + 1, 31);
            memcpy(c.scopeKey, p + 32, 16);
        }
        return save(store);
    }
    case 64:
        reply.start(28, cfg.scopeName[0] ? 48 : 1);
        if (cfg.scopeName[0]) {
            memcpy(reply.data + 1, cfg.scopeName, 31);
            memcpy(reply.data + 32, cfg.scopeKey, 16);
        }
        return;
    case 66:
        if (n < 3)
            break;
        cli(m, p + 2, n - 2);
        return;
    default:
        reply.error(1);
        return;
    }
    reply.error(6);
}
void save(PhoneStore &store) {
    if (store.commit())
        ok();
    else
        reply.error(5);
}
void clearChannel(int idx) {
    int count = inbox.count;
    for (int i = count; i > 0; --i) {
        PhoneFrame f = inbox.at(count - 1);
        if ((f.data[0] != 17 && f.data[0] != 27) || f.data[4] != idx)
            inbox.push(f);
        else
            --count;
    }
    inbox.count = count;
}
// Only the local BLE command endpoint reaches this parser. Never pass app text
// to RUI's USB AT interpreter. Decimal settings use at most three decimal places.
static bool decimal(const char *value, int &milli) {
    bool neg = *value == '-';
    if (neg)
        ++value;
    if (*value < '0' || *value > '9')
        return false;
    int val = 0;
    while (*value >= '0' && *value <= '9') {
        if (val > 100000)
            return false;
        val = val * 10 + *value++ - '0';
    }
    val *= 1000;
    if (*value == '.') {
        ++value;
        int scale = 100;
        while (*value >= '0' && *value <= '9' && scale) {
            val += scale * (*value++ - '0');
            scale /= 10;
        }
    }
    milli = neg ? -val : val;
    return !*value;
}
template <class M> bool radioCli(M &m, char *args) {
    int values[4];
    for (int i = 0; i < 4; i++) {
        char *end = strchr(args, ',');
        if (bool(end) != (i != 3))
            return false;
        if (end)
            *end = 0;
        if (!decimal(args, values[i]))
            return false;
        if (end)
            args = end + 1;
    }
    if (values[2] < 5000 || values[2] > 12000 || values[3] < 5000 || values[3] > 8000 ||
        values[2] % 1000 || values[3] % 1000)
        return false;
    uint8_t cmd[11] = {11};
    memcpy(cmd + 1, values, 8);
    cmd[9] = values[2] / 1000;
    cmd[10] = values[3] / 1000;
    extended(m, cmd, sizeof cmd);
    return reply.data[0] == 0;
}
template <class M> void cli(M &m, const uint8_t *bytes, size_t n) {
    char line[176]{};
    memcpy(line, bytes, n);
    auto &s = m.s;
    auto t = s.radio.chatTune();
    auto &c = m.store.cfg;
    unsigned long bw = c.freq ? c.width : s.radio.cfg.preset ? 125000 : 62500;
    char out[172]{};
    char *command = line;
    if (n > 4 && line[2] == '|')
        command += 3;
    int num = 0;
    bool edit = false, valid = false;
    if (!strcmp(command, "board"))
        strcpy(out, "RAK10701 Plus VC");
    else if (!strcmp(command, "ver"))
        strcpy(out, "Field 0.4 / MeshCore v1.19.0");
    else if (!strcmp(command, "get name"))
        snprintf(out, sizeof out, "> %s", s.node);
    else if (!strcmp(command, "get tx"))
        snprintf(out, sizeof out, "> %d", c.power);
    else if (!strcmp(command, "get freq"))
        snprintf(out, sizeof out, "> %lu.%03lu", (unsigned long)t.khz / 1000,
                 (unsigned long)t.khz % 1000);
    else if (!strcmp(command, "get radio"))
        snprintf(out, sizeof out, "> %lu.%03lu,%lu.%03lu,%d,%d", (unsigned long)t.khz / 1000,
                 (unsigned long)t.khz % 1000, bw / 1000, bw % 1000, t.sf, t.cr);
    else if (!strcmp(command, "get gps") || !strcmp(command, "gps"))
        snprintf(out, sizeof out, "> %s", s.phoneGps ? "on" : "off");
    else if (!strcmp(command, "gps on") || !strcmp(command, "gps off")) {
        s.phoneGps = command[5] == 'n';
        strcpy(out, "OK");
    } else if (!strcmp(command, "gps fix"))
        strcpy(out, s.phoneGps && s.gps.ok ? "> GPS fix" : "> No fix");
    else if (!strcmp(command, "get ble.name"))
        snprintf(out, sizeof out, "> MeshCore-%.15s", s.node);
    else if (!strcmp(command, "get path.hash.mode"))
        snprintf(out, sizeof out, "> %u", unsigned(c.hash));
    else if (!strcmp(command, "get multi.acks"))
        snprintf(out, sizeof out, "> %u", unsigned(c.multi));
    else if (!strcmp(command, "get af") || !strcmp(command, "get rxdelay")) {
        unsigned long v = command[4] == 'a' ? c.air : c.rx;
        snprintf(out, sizeof out, "> %lu.%03lu", v / 1000, v % 1000);
    } else if (!strncmp(command, "set name ", 9) && command[9] && strlen(command + 9) < sizeof s.node) {
        auto profile = m.profile;
        strcpy(profile.name, command + 9);
        strcpy(out, m.saveProfile(profile) ? "OK" : "Error");
    } else if (!strncmp(command, "set radio ", 10)) {
        strcpy(out, radioCli(m, command + 10) ? "OK" : "Error, invalid or busy radio");
    } else if (!strncmp(command, "set ", 4)) {
        edit = true;
        auto &v = m.store.beginEdit();
        if (!strncmp(command, "set tx ", 7) && decimal(command + 7, num) && num % 1000 == 0 &&
            num >= -9000 && num <= 22000 && !m.radioBusy()) {
            v.power = num / 1000;
            valid = true;
        } else if (!strncmp(command, "set af ", 7) && decimal(command + 7, num) && num >= 0 &&
                   num <= 1000000) {
            v.air = num;
            valid = true;
        } else if (!strncmp(command, "set rxdelay ", 12) && decimal(command + 12, num) && num >= 0 &&
                   num <= 20000) {
            v.rx = num;
            valid = true;
        } else if (!strncmp(command, "set path.hash.mode ", 19) && decimal(command + 19, num) &&
                   num >= 0 && num <= 2000 && !(num % 1000)) {
            v.hash = num / 1000;
            valid = true;
        } else if (!strncmp(command, "set multi.acks ", 15) && decimal(command + 15, num) && num >= 0 &&
                   num <= 4000 && !(num % 1000)) {
            v.multi = num / 1000;
            valid = true;
        } else if (!strncmp(command, "set pin ", 8) && decimal(command + 8, num) && !(num % 1000) &&
                   (num == 0 || (num >= 100000000 && num <= 999999000))) {
            v.pin = num / 1000;
            valid = true;
        }
    } else
        strcpy(out, "Unknown command");
    if (edit) {
        bool retune = c.power != m.store.edit.power;
        if (valid && m.store.commit()) {
            if (retune) {
                m.loadRadio();
                s.radio.pendingTune = true;
            }
            strcpy(out, "OK");
        } else
            strcpy(out, "Error, unsupported or invalid setting");
    }
    reply.start(29, 1);
    if (command != line) {
        memcpy(reply.data + 1, line, 3);
        reply.len += 3;
    }
    memcpy(reply.data + reply.len, out, strlen(out));
    reply.len += strlen(out);
}
