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
    PhoneFrame reply, ackNotice, advertNotice, log;
    Ring<PhoneFrame, 6> notifications;
    uint8_t remote[32]{}, waiting = 0, scope[16]{}, scopeMode = 0;
    uint32_t tag = 0;
    int32_t lat = 0, lon = 0;
    bool phoneFix = false;
    uint8_t signing[8192]{};
    int signLen = -1;
    void event(const PhoneFrame &e) {
        if (connected)
            notifications.push(e);
    }
    void keyEvent(uint8_t code, const uint8_t *key) {
        PhoneFrame f;
        f.start(code, 33);
        memcpy(f.data + 1, key, 32);
        event(f);
    }
    bool position(const State &s, int32_t &x, int32_t &y) const {
        if (!s.sharing)
            return false;
        if (s.phoneGps && s.gps.ok) {
            x = s.gps.lat / 10;
            y = s.gps.lon / 10;
            return true;
        }
        if (phoneFix) {
            x = lat;
            y = lon;
            return true;
        }
        return false;
    }
    int measure(const State &s, uint8_t *data, int mask) const {
        // Cayenne LPP headers and numeric values are big endian.
        int n = 0;
        if (mask & 1) {
            int v = (s.batteryMv + 5) / 10;
            data[n++] = 1;
            data[n++] = 116;
            data[n++] = v >> 8;
            data[n++] = v;
        }
        if ((mask & 4) && s.chipTemp != INT16_MIN) {
            data[n++] = 1;
            data[n++] = 103;
            data[n++] = s.chipTemp >> 8;
            data[n++] = s.chipTemp;
        }
        int32_t x, y;
        if ((mask & 2) && position(s, x, y)) {
            data[n++] = 1;
            data[n++] = 136;
            int32_t vector[] = {x / 100, y / 100, 0};
            for (auto v : vector) {
                data[n++] = v >> 16;
                data[n++] = v >> 8;
                data[n++] = v;
            }
        }
        return n;
    }
#include "companion_ops.h"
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
        notifications.count = notifications.head = 0;
        log.len = waiting = scopeMode = 0;
        memset(scope, 0, sizeof scope);
        phoneFix = false;
        memset(signing, 0, sizeof signing);
        signLen = -1;
    }
    void accepted() {
        if (consuming && inbox.count)
            --inbox.count;
        consuming = false;
        reply = PhoneFrame{};
    }
    void receive(const uint8_t *key, int channel, mesh::Packet *pkt, uint32_t stamp, const char *text,
                 uint8_t type = 0, const uint8_t *prefix = nullptr) {
        // Preserve the oldest entry until its notification is accepted by the stack.
        if (consuming && inbox.count == 12)
            return;
        PhoneFrame frame;
        int start = key ? 16 : 11;
        int extra = prefix ? 4 : 0;
        int n = strnlen(text, sizeof frame.data - start - extra);
        frame.start(key ? 16 : 17, start + n + extra);
        frame.data[1] = uint8_t(int8_t(pkt->getSNR() * 4));
        if (key)
            memcpy(frame.data + 4, key, 6);
        else
            frame.data[4] = channel;
        frame.data[start - 6] = pkt->isRouteFlood() ? pkt->path_len : 0xff;
        frame.put(start - 4, stamp);
        frame.data[start - 5] = type;
        if (prefix)
            memcpy(frame.data + start, prefix, 4);
        memcpy(frame.data + start + extra, text, n);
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
        if (notifications.count) {
            reply = notifications.at(notifications.count - 1);
            --notifications.count;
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
            return;
        }
        if (log.len) {
            reply = log;
            log.len = 0;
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
        auto &cfg = m.store.cfg;
        if (p[0] == 22 && n >= 2) {
            client = p[1];
            out.start(13, 82);
            out.data[1] = 14;
            out.put(4, cfg.pin);
            out.data[80] = cfg.repeat;
            out.data[81] = cfg.hash;
            out.data[2] = MAX_CONTACTS / 2;
            out.data[3] = MAX_GROUP_CHANNELS;
            memcpy(out.data + 8, __DATE__, 11);
            memcpy(out.data + 20, "RAK10701 Plus VC", 16);
            memcpy(out.data + 60, "Field 0.4", 9);
            return;
        }
        if (p[0] == 1 && n >= 8) {
            connected = true;
            iter = -1;
            tickle = inbox.count != 0;
            out.start(5, 58 + strlen(s.node));
            out.data[1] = 1;
            out.data[2] = cfg.power;
            out.data[3] = 22;
            memcpy(out.data + 4, m.self_id.pub_key, 32);
            int32_t x, y;
            if (position(s, x, y)) {
                out.put(36, x);
                out.put(40, y);
            }
            out.data[44] = cfg.multi;
            out.data[45] = s.sharing;
            out.data[46] = cfg.telemetry;
            out.data[47] = cfg.manual;
            auto t = s.radio.chatTune();
            out.put(48, t.khz);
            out.put(52, cfg.freq ? cfg.width : (s.radio.cfg.preset ? 125000 : 62500));
            out.data[56] = t.sf;
            out.data[57] = t.cr;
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
            if (client < 3 && out.data[0] != 27) {
                out.data[0] = out.data[0] == 16 ? 7 : 8;
                memmove(out.data + 1, out.data + 4, out.len - 4);
                out.len -= 3;
            }
            return;
        case 20:
            out.start(12, 11);
            out.data[1] = s.batteryMv;
            out.data[2] = s.batteryMv >> 8;
            out.put(3, m.store.blocked ? 12 : 16);
            out.put(7, 16);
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
                if (cfg.find(c->id.pub_key)) {
                    m.store.beginEdit().find(c->id.pub_key)->route = OUT_PATH_UNKNOWN;
                    if (!m.store.commit()) {
                        out.error(5);
                        return;
                    }
                }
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
            if (n < start || (dm && n == start) || (p[1] && (!dm || (p[1] != 1 && p[1] != 3))) ||
                n - start > MAX_TEXT_LEN - (dm ? 0 : strlen(s.node) + 2) ||
                memchr(p + start, 0, n - start))
                break;
            if (s.radio.fault || (dm && m.pending)) {
                out.error(4);
                return;
            }
            uint32_t stamp = read32(p + 3);
            if (!p[1] && (stamp < 1704067200u || stamp >= 4102444800u))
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
                if (p[1]) {
                    if (!m.clock.epoch) {
                        out.error(4);
                        return;
                    }
                    int rc = m.sendCommandData(*c, m.clock.getCurrentTimeUnique(), p[2], p[1], body,
                                               timeout);
                    sent(rc, 0, timeout);
                    return;
                }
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
                if (!m.getChannel(p[2], ch) || !ch.name[0]) {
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
            extended(m, p, n);
            return;
        }
        out.error(6);
    }
};
} // namespace field
