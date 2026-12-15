#pragma once
#include <helpers/BaseChatMesh.h>
#include <helpers/StaticPoolPacketManager.h>
#include <helpers/SimpleMeshTables.h>
#include <udrv_trng.h>
#include "storage.h"
#include "companion.h"

namespace field {
struct Clock : mesh::RTCClock, mesh::MillisecondClock {
    uint32_t epoch = 0, base = 0;
    unsigned long getMillis() override { return millis(); }
    uint32_t getCurrentTime() override {
        if (!epoch)
            return 0;
        const uint32_t elapsed = uint32_t(millis() - base) / 1000;
        epoch += elapsed;
        base += elapsed * 1000;
        return epoch;
    }
    void setCurrentTime(uint32_t t) override {
        epoch = t;
        base = millis();
    }
};
struct Entropy : mesh::RNG {
    void random(uint8_t *dest, size_t n) override {
        // Require a successful hardware RNG call before generating an identity.
        if (nrf_crypto_rng_vector_generate(dest, n) != 0)
            api.system.reboot();
    }
};
struct Link : mesh::Radio {
    State &s;
    uint8_t data[255]{};
    int len = 0;
    bool sending = false;
    explicit Link(State &state) : s(state) {}
    int recvRaw(uint8_t *out, int cap) override {
        int n = len;
        len = 0;
        if (n > cap)
            return 0;
        memcpy(out, data, n);
        return n;
    }
    uint32_t getEstAirtimeFor(int n) override {
        return ::Radio.TimeOnAir(MODEM_LORA, s.radio.tune().bw, 7, 1, 16, false, n, true);
    }
    float packetScore(float snr, int) override {
        return snr < -10 ? 0 : snr > 10 ? 1 : (snr + 10) / 20;
    }
    bool startSendRaw(const uint8_t *p, int n) override {
        if (s.radio.mode != Chat || s.radio.fault || n < 1 || n > 255 || sending)
            return false;
        ::Radio.Standby();
        sending = true;
        ::Radio.Send(const_cast<uint8_t *>(p), n);
        return true;
    }
    bool isSendComplete() override { return !sending; }
    void onSendFinished() override {
        sending = false;
        ::Radio.Standby();
        ::Radio.Rx(0);
    }
    bool isInRecvMode() const override { return ::Radio.GetStatus() == RF_RX_RUNNING; }
    float getLastRSSI() const override { return s.rssi; }
    float getLastSNR() const override { return s.snr; }
};
struct Messenger : BaseChatMesh {
    State &s;
    Clock &clock;
    Profile profile;
    Companion phone;
    uint32_t startedDM = 0;
    bool rangeDM = false;
    void beginDirect() {
        startedDM = millis();
        s.directSent++;
        s.directPending = pending = true;
    }
    bool rangeTest(int id) {
        if (id < 2 || !active || pending || s.radio.mode != Chat || s.radio.fault || !clock.epoch ||
            !getContactByIdx(MAX_ANON_CONTACTS + id - 2, dest) || dest.type != 1)
            return false;
        if (s.rangePeer != id) {
            s.rangePeer = id;
            s.rangeSent = s.rangeAck = 0;
        }
        char body[40];
        snprintf(body, sizeof body, "Range check %lu", (unsigned long)s.rangeSent + 1);
        uint32_t timeout = 0;
        if (sendMessage(dest, clock.getCurrentTimeUnique(), 0, body, ack, timeout) == MSG_SEND_FAILED)
            return false;
        beginDirect();
        rangeDM = true;
        s.rangeSent++;
        s.message("Queued", body, dest.name, clock.getCurrentTime());
        return true;
    }
    ChannelDetails *group = nullptr;
    ContactInfo dest{};
    uint32_t ack = 0;
    bool pending = false, active = false;
    Messenger(State &state, Link &link, Clock &clk, Entropy &rng, StaticPoolPacketManager &pool,
              SimpleMeshTables &tables)
        : BaseChatMesh(link, clk, rng, clk, pool, tables), s(state), clock(clk) {}
    bool init() {
        if (active)
            return true;
        Keys keys{};
        if (!api.system.flash.get(identityOffset, (uint8_t *)&keys, sizeof keys))
            return false;
        if (keys.check == crc(keys.bytes, 96) && mesh::LocalIdentity::validatePrivateKey(keys.bytes)) {
            self_id.readFrom(keys.bytes, 96);
        } else {
            if (!erased(reinterpret_cast<const uint8_t *>(&keys), sizeof keys))
                return false;
            do {
                self_id = mesh::LocalIdentity(getRNG());
            } while (!self_id.pub_key[0] || self_id.pub_key[0] == 255);
            if (self_id.writeTo(keys.bytes, 96) != 96)
                return false;
            keys.check = crc(keys.bytes, 96);
            if (!writePage(api.system.flash, identityOffset, (uint8_t *)&keys, sizeof keys))
                return false;
        }
        BaseChatMesh::begin();
        restorePeers();
        // MeshCore's published, non-confidential Public channel parameter.
        group = addChannel("Public", "izOH6cXN6mrJ5e26oRXNcg==");
        active = group && updateTag();
        return active;
    }
    void restorePeers() {
        for (const auto &item : profile.peers) {
            if (!item.type || lookupContactByPubKey(item.key, 32))
                continue;
            ContactInfo c{};
            memcpy(c.id.pub_key, item.key, 32);
            memcpy(c.name, item.name, sizeof c.name);
            c.type = item.type;
            c.flags = 1;
            c.out_path_len = OUT_PATH_UNKNOWN;
            addContact(c);
        }
    }
    bool saveProfile(Profile &next) {
        next.check = crc(&next, offsetof(Profile, check));
        if (!writePage(api.system.flash, profileOffset, (uint8_t *)&next, sizeof next))
            return false;
        // Channel indexes in queued frames refer to the previous profile.
        if (strcmp(s.hashtag, next.tag)) {
            phone.inbox.head = phone.inbox.count = 0;
            phone.tickle = false;
        }
        profile = next;
        strcpy(s.node, profile.name);
        strcpy(s.hashtag, profile.tag);
        return updateTag();
    }
    bool pinned(int recipient, bool toggle = false) {
        static ContactInfo c;
        if (recipient < 2 || !getContactByIdx(MAX_ANON_CONTACTS + recipient - 2, c))
            return false;
        int index = profile.find(c.id.pub_key);
        if (!toggle)
            return index >= 0;
        static Profile next;
        next = profile;
        if (index >= 0)
            next.peers[index] = SavedPeer{};
        else {
            int slot = 0;
            while (slot < 8 && next.peers[slot].type)
                slot++;
            if (slot == 8 || !c.type)
                return false;
            auto &item = next.peers[slot];
            memcpy(item.key, c.id.pub_key, 32);
            item.type = c.type;
            memcpy(item.name, c.name, 31);
        }
        return saveProfile(next);
    }
    bool updateTag() {
        ChannelDetails other{};
        strcpy(other.name, s.hashtag);
        mesh::Utils::sha256(other.channel.secret, 16, (const uint8_t *)other.name, strlen(other.name));
        return setChannel(1, other);
    }
    bool allowPacketForward(const mesh::Packet *) override { return false; }
    void onDiscoveredContact(ContactInfo &c, bool fresh, uint8_t, const uint8_t *) override {
        if (phone.connected)
            phone.advertNotice.contact(0x8a, c);
        if (fresh)
            s.message("Found", c.name, c.name, clock.getCurrentTime(), true);
    }
    void onContactsFull() override {
        s.message("System", "Contact list full / restart to keep only saved peers");
    }
    void onContactPathUpdated(const ContactInfo &) override {}
    ContactInfo *processAck(const uint8_t *data) override {
        if (!pending || memcmp(data, &ack, 4))
            return nullptr;
        s.directPending = pending = false;
        s.directAck++;
        s.lastAckMs = uint32_t(millis() - startedDM);
        if (rangeDM)
            s.rangeAck++;
        rangeDM = false;
        phone.confirmed(ack, s.lastAckMs);
        s.message("System", "Acknowledged", dest.name, clock.getCurrentTime());
        return &dest;
    }
    void onMessageRecv(const ContactInfo &c, mesh::Packet *pkt, uint32_t stamp,
                       const char *txt) override {
        phone.receive(c.id.pub_key, 0, pkt, stamp, txt);
        s.lastHops = pkt->isRouteFlood() ? pkt->getPathHashCount() : -1;
        s.message(c.name, txt, c.name, stamp, true);
    }
    void onChannelMessageRecv(const mesh::GroupChannel &ch, mesh::Packet *pkt, uint32_t stamp,
                              const char *txt) override {
        phone.receive(nullptr, findChannelIdx(ch), pkt, stamp, txt);
        s.lastHops = pkt->isRouteFlood() ? pkt->getPathHashCount() : -1;
        const char *channel = findChannelIdx(ch) == 1 ? s.hashtag : "Public";
        s.message(channel, txt, channel, stamp, true);
    }
    void onCommandDataRecv(const ContactInfo &, mesh::Packet *, uint32_t, const char *) override {}
    void onCLICommandRecv(const ContactInfo &, mesh::Packet *, uint32_t, const char *,
                          char *out) override {
        out[0] = 0;
    }
    void onSignedMessageRecv(const ContactInfo &, mesh::Packet *, uint32_t, const uint8_t *,
                             const char *) override {}
    uint8_t onContactRequest(const ContactInfo &, uint32_t, const uint8_t *, uint8_t,
                             uint8_t *) override {
        return 0;
    }
    void onContactResponse(const ContactInfo &, const uint8_t *, uint8_t) override {}
    uint32_t calcFloodTimeoutMillisFor(uint32_t air) const override { return 1000 + 16 * air; }
    uint32_t calcDirectTimeoutMillisFor(uint32_t air, uint8_t hops) const override {
        return 1000 + 6 * air * (hops + 1);
    }
    void onSendTimeout() override {
        rangeDM = phone.phoneDM = s.directPending = pending = false;
        s.message("System", "No acknowledgement", dest.name, clock.getCurrentTime());
    }
    bool send(bool advert) {
        s.txError = nullptr;
        if (!active || s.radio.mode != Chat)
            return s.reject("Mesh inactive / reopen MeshCore");
        if (s.radio.fault)
            return s.reject("Radio fault / wait for retry");
        if (!clock.epoch)
            return s.reject(needUtc);
        if (advert) {
            auto p = s.sharing && s.gps.ok ? createSelfAdvert(s.node, s.gps.lat / 1e7, s.gps.lon / 1e7)
                                           : createSelfAdvert(s.node);
            if (!p)
                return s.reject("Advert unavailable / retry");
            if (s.localAdvert)
                sendZeroHop(p);
            else
                sendFlood(p);
            return true;
        }
        if (s.recipient < 2) {
            ChannelDetails channel{};
            if (!getChannel(s.recipient, channel))
                return s.reject("Channel unavailable / change To");
            return sendGroupMessage(clock.getCurrentTimeUnique(), channel.channel, s.node, s.draft,
                                    strlen(s.draft)) ||
                   s.reject("Group send failed / retry");
        }
        if (pending)
            return s.reject("Waiting for previous direct ACK");
        if (!getContactByIdx(MAX_ANON_CONTACTS + s.recipient - 2, dest))
            return s.reject("Contact missing / change To");
        uint32_t timeout;
        pending = sendMessage(dest, clock.getCurrentTimeUnique(), 0, s.draft, ack, timeout) !=
                  MSG_SEND_FAILED;
        if (pending)
            beginDirect();
        return pending || s.reject("Direct send failed / retry");
    }
};
} // namespace field
