#pragma once
// Binary layouts follow MeshCore examples/companion_radio/MyMesh.cpp.
// Keep one complete command per GATT write and one response per notification.
namespace field {
struct PhoneFrame {
    uint8_t data[176]{};
    uint8_t len = 0;
    void start(uint8_t code, int size) {
        memset(data, 0, sizeof data);
        data[0] = code;
        len = size;
    }
    void put(unsigned pos, uint32_t n) { memcpy(data + pos, &n, 4); }
    void error(uint8_t reason) {
        start(1, 2);
        data[1] = reason;
    }
    void contact(uint8_t code, const ContactInfo &c) {
        static_assert(MAX_PATH_SIZE == 64 && PUB_KEY_SIZE == 32, "check companion contact format");
        start(code, 148);
        memcpy(data + 1, c.id.pub_key, 32);
        data[33] = c.type;
        data[34] = c.flags;
        data[35] = c.out_path_len;
        if (c.out_path_len != OUT_PATH_UNKNOWN)
            memcpy(data + 36, c.out_path,
                   ((c.out_path_len >> 6) + 1) * (c.out_path_len & 63) <= 64
                       ? ((c.out_path_len >> 6) + 1) * (c.out_path_len & 63)
                       : 0);
        memcpy(data + 100, c.name, strnlen(c.name, 31));
        put(132, c.last_advert_timestamp);
        put(136, c.gps_lat);
        put(140, c.gps_lon);
        put(144, c.lastmod);
    }
};
struct Companion {
    PhoneFrame reply, ackNotice, advertNotice;
    Ring<PhoneFrame, 12> inbox;
    int iter = -1, limit = 0;
    uint32_t since = 0, latest = 0;
    bool tickle = false, connected = false, consuming = false, phoneDM = false;
    uint8_t client = 3;
    void disconnect() {
        iter = -1;
        connected = tickle = phoneDM = consuming = false;
        reply = PhoneFrame{};
        ackNotice = PhoneFrame{};
        advertNotice = PhoneFrame{};
        client = 3;
    }
    void accepted() {
        if (consuming && inbox.count)
            --inbox.count;
        consuming = false;
        reply.len = 0;
    }
    void receive(const uint8_t *key, int channel, mesh::Packet *pkt, uint32_t stamp, const char *text) {
        // Preserve the oldest entry until its notification is accepted by the stack.
        if (consuming && inbox.count == 12)
            return;
        PhoneFrame frame;
        int start = key ? 16 : 11;
        int n = strnlen(text, sizeof frame.data - start);
        frame.start(key ? 16 : 17, start + n);
        frame.data[1] = uint8_t(int8_t(pkt->getSNR() * 4));
        if (key)
            memcpy(frame.data + 4, key, 6);
        else
            frame.data[4] = channel;
        frame.data[start - 6] = pkt->isRouteFlood() ? pkt->path_len : 0xff;
        frame.put(start - 4, stamp);
        memcpy(frame.data + start, text, n);
        inbox.push(frame);
        tickle = true;
    }
    void confirmed(uint32_t hash, uint32_t elapsed) {
        if (!phoneDM)
            return;
        phoneDM = false;
        ackNotice.start(0x82, 9);
        ackNotice.put(1, hash);
        ackNotice.put(5, elapsed);
    }
    template <class M> void next(M &m) {
        if (reply.len || !connected)
            return;
        if (ackNotice.len) {
            reply = ackNotice;
            ackNotice.len = 0;
            return;
        }
        if (iter >= 0) {
            ContactInfo c{};
            while (iter < limit) {
                if (!m.getContactByIdx(MAX_ANON_CONTACTS + iter++, c))
                    break;
                if (since && c.lastmod && c.lastmod <= since)
                    continue;
                reply.contact(3, c);
                if (c.lastmod > latest)
                    latest = c.lastmod;
                return;
            }
            iter = -1;
            reply.start(4, 5);
            reply.put(1, latest);
            return;
        }
        if (advertNotice.len) {
            reply = advertNotice;
            advertNotice.len = 0;
            return;
        }
        if (tickle && inbox.count) {
            reply.start(0x83, 1);
            tickle = false;
        }
    }
    static uint32_t read32(const uint8_t *p) {
        uint32_t v;
        memcpy(&v, p, 4);
        return v;
    }
    template <class M> void request(M &m, const uint8_t *p, size_t n) {
        if (reply.len)
            return;
        auto &s = m.s;
        auto &out = reply;
        if (!p || !n || n > 176) {
            out.error(6);
            return;
        }
        if (!m.active || s.radio.mode != Chat) {
            out.error(4);
            return;
        }
        if (p[0] == 22 && n >= 2) {
            client = p[1];
            out.start(13, 80);
            out.data[1] = 7;
            out.data[2] = MAX_CONTACTS / 2;
            out.data[3] = MAX_GROUP_CHANNELS;
            memcpy(out.data + 8, __DATE__, 11);
            memcpy(out.data + 20, "RAK10701 Plus VC", 16);
            memcpy(out.data + 60, "Field 0.3", 9);
            return;
        }
        if (p[0] == 1 && n >= 8) {
            connected = true;
            iter = -1;
            tickle = inbox.count != 0;
            out.start(5, 58 + strlen(s.node));
            out.data[1] = 1;
            out.data[2] = out.data[3] = 10;
            memcpy(out.data + 4, m.self_id.pub_key, 32);
            if (s.sharing && s.gps.ok) {
                out.put(36, s.gps.lat / 10);
                out.put(40, s.gps.lon / 10);
                out.data[45] = 1;
            }
            out.put(48, s.radio.tune().khz);
            out.put(52, s.radio.cfg.preset ? 125000 : 62500);
            out.data[56] = 7;
            out.data[57] = 5;
            memcpy(out.data + 58, s.node, strlen(s.node));
            return;
        }
        if (!connected) {
            out.error(4);
            return;
        }
        switch (p[0]) {
        case 4:
            if (iter >= 0) {
                out.error(4);
                return;
            }
            since = n >= 5 ? read32(p + 1) : 0;
            latest = since;
            iter = 0;
            limit = m.getNumContacts();
            out.start(2, 5);
            out.put(1, limit);
            return;
        case 5:
            out.start(9, 5);
            out.put(1, m.clock.getCurrentTime());
            return;
        case 6:
            if (n == 5) {
                uint32_t utc = read32(p + 1);
                if (utc >= 1704067200u && utc < 4102444800u) {
                    if (!s.gpsTime) {
                        if (utc < m.clock.getCurrentTime()) {
                            out.error(6);
                            return;
                        }
                        m.clock.setCurrentTime(utc);
                        s.phoneTime = true;
                        if (s.txError == needUtc)
                            s.txError = nullptr;
                    }
                    out.start(0, 1);
                    return;
                }
            }
            break;
        case 10:
            if (!inbox.count) {
                out.start(10, 1);
                return;
            }
            out = inbox.at(inbox.count - 1);
            consuming = true;
            tickle = false;
            if (client < 3) {
                out.data[0] = out.data[0] == 16 ? 7 : 8;
                memmove(out.data + 1, out.data + 4, out.len - 4);
                out.len -= 3;
            }
            return;
        case 20:
            out.start(12, 11);
            out.data[1] = s.batteryMv;
            out.data[2] = s.batteryMv >> 8;
            return;
        case 30:
        case 13: {
            if (n != 33)
                break;
            auto c = m.lookupContactByPubKey(p + 1, 32);
            if (!c) {
                out.error(2);
                return;
            }
            if (p[0] == 13) {
                m.resetPathTo(*c);
                out.start(0, 1);
            } else
                out.contact(3, *c);
            return;
        }
        case 31: {
            ChannelDetails ch{};
            if (n != 2 || !m.getChannel(p[1], ch)) {
                out.error(2);
                return;
            }
            out.start(18, 50);
            out.data[1] = p[1];
            memcpy(out.data + 2, ch.name, strnlen(ch.name, 31));
            memcpy(out.data + 34, ch.channel.secret, 16);
            return;
        }
        case 40:
            out.start(21, 1);
            return;
        case 7: {
            if (n > 2)
                break;
            bool old = s.localAdvert;
            s.localAdvert = n == 1 || p[1] != 1;
            bool ok = m.send(true);
            s.localAdvert = old;
            if (ok) {
                out.start(0, 1);
                s.message("Phone", "Advert queued", "Advert", m.clock.getCurrentTime());
            } else
                out.error(4);
            return;
        }
        case 2:
        case 3: {
            bool dm = p[0] == 2;
            size_t start = dm ? 13 : 7;
            if (n <= start || p[1] != 0 || n - start > MAX_TEXT_LEN - (dm ? 0 : strlen(s.node) + 2) ||
                memchr(p + start, 0, n - start))
                break;
            if (s.radio.fault || (dm && m.pending)) {
                out.error(4);
                return;
            }
            uint32_t stamp = read32(p + 3);
            if (stamp < 1704067200u || stamp >= 4102444800u)
                break;
            char body[MAX_TEXT_LEN + 1]{};
            memcpy(body, p + start, n - start);
            if (dm) {
                auto *c = m.lookupContactByPubKey(p + 7, 6);
                if (!c) {
                    out.error(2);
                    return;
                }
                m.dest = *c;
                uint32_t timeout = 0;
                int result = m.sendMessage(m.dest, stamp, p[2], body, m.ack, timeout);
                if (result == MSG_SEND_FAILED) {
                    out.error(3);
                    return;
                }
                m.beginDirect();
                phoneDM = true;
                out.start(6, 10);
                out.data[1] = result == MSG_SEND_SENT_FLOOD;
                out.put(2, m.ack);
                out.put(6, timeout);
                s.message("Phone", body, m.dest.name, stamp);
            } else {
                ChannelDetails ch{};
                if (!m.getChannel(p[2], ch)) {
                    out.error(2);
                    return;
                }
                if (!m.sendGroupMessage(stamp, ch.channel, s.node, body, n - start)) {
                    out.error(3);
                    return;
                }
                out.start(0, 1);
                s.message("Phone", body, ch.name, stamp);
            }
            return;
        }
        default:
            out.error(1);
            return;
        }
        out.error(6);
    }
};
} // namespace field
