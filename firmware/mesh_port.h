#pragma once
#include <helpers/BaseChatMesh.h>
#include <helpers/StaticPoolPacketManager.h>
#include <helpers/SimpleMeshTables.h>
#include <udrv_trng.h>
#include "core.h"

namespace field {
struct Clock : mesh::RTCClock, mesh::MillisecondClock {
    uint32_t epoch = 0, base = 0;
    unsigned long getMillis() override { return millis(); }
    uint32_t getCurrentTime() override { return epoch + (millis() - base) / 1000; }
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
        struct Keys {
            uint8_t bytes[96];
            uint32_t check;
        } keys{};
        if (!api.system.flash.get(0x11000, (uint8_t *)&keys, sizeof keys))
            return false;
        if (keys.check == crc(keys.bytes, 96) && mesh::LocalIdentity::validatePrivateKey(keys.bytes)) {
            self_id.readFrom(keys.bytes, 96);
        } else {
            for (auto b : keys.bytes)
                if (b != 0xff && b != 0)
                    return false;
            do {
                self_id = mesh::LocalIdentity(getRNG());
            } while (!self_id.pub_key[0] || self_id.pub_key[0] == 255);
            if (self_id.writeTo(keys.bytes, 96) != 96)
                return false;
            keys.check = crc(keys.bytes, 96);
            if (!api.system.flash.set(0x11000, (uint8_t *)&keys, sizeof keys))
                return false;
        }
        BaseChatMesh::begin();
        // MeshCore's published, non-confidential Public channel parameter.
        group = addChannel("Public", "izOH6cXN6mrJ5e26oRXNcg==");
        ChannelDetails other{};
        strcpy(other.name, "#field");
        mesh::Utils::sha256(other.channel.secret, 16, (const uint8_t *)other.name, 6);
        active = group && setChannel(1, other);
        return active;
    }
    bool allowPacketForward(const mesh::Packet *) override { return false; }
    void onDiscoveredContact(ContactInfo &c, bool fresh, uint8_t, const uint8_t *) override {
        if (fresh)
            s.message("Found", c.name);
    }
    void onContactPathUpdated(const ContactInfo &) override {}
    ContactInfo *processAck(const uint8_t *data) override {
        if (!pending || memcmp(data, &ack, 4))
            return nullptr;
        pending = false;
        s.message("System", "Acknowledged");
        return &dest;
    }
    void onMessageRecv(const ContactInfo &c, mesh::Packet *, uint32_t, const char *txt) override {
        s.message(c.name, txt);
    }
    void onChannelMessageRecv(const mesh::GroupChannel &ch, mesh::Packet *, uint32_t,
                              const char *txt) override {
        s.message(findChannelIdx(ch) == 1 ? "#field" : "Public", txt);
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
        pending = false;
        s.message("System", "No acknowledgement");
    }
    bool send(bool advert) {
        if (!active || !clock.epoch || s.radio.fault || s.radio.mode != Chat)
            return false;
        if (advert) {
            auto p = s.sharing && s.gps.ok ? createSelfAdvert("Field", s.gps.lat / 1e7, s.gps.lon / 1e7)
                                           : createSelfAdvert("Field");
            if (!p)
                return false;
            sendFlood(p);
            return true;
        }
        if (s.recipient < 2) {
            ChannelDetails channel{};
            return getChannel(s.recipient, channel) &&
                   sendGroupMessage(clock.getCurrentTimeUnique(), channel.channel, "Field", s.draft,
                                    strlen(s.draft));
        }
        if (pending || !getContactByIdx(MAX_ANON_CONTACTS + s.recipient - 2, dest))
            return false;
        uint32_t timeout;
        pending = sendMessage(dest, clock.getCurrentTimeUnique(), 0, s.draft, ack, timeout) !=
                  MSG_SEND_FAILED;
        return pending;
    }
};
} // namespace field
