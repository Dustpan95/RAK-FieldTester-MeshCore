// Two independent official MeshCore instances connected by an in-memory radio.
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <Arduino.h>

constexpr int MODEM_LORA = 1, RF_RX_RUNNING = 2;
struct {
    int length = 0;
    uint8_t bytes[255]{};
    void Standby() {}
    void Rx(int) {}
    int GetStatus() { return RF_RX_RUNNING; }
    int TimeOnAir(int, int, int, int, int, bool, int n, bool) { return 20 + n; }
    void Send(uint8_t *data, int n) {
        assert(!length && n > 0 && n <= 255);
        memcpy(bytes, data, n);
        length = n;
    }
} Radio;
struct {
    struct {
        struct {
            uint8_t page[4096]{}, profile[4096]{}, companion[4096]{};
            bool fail = false;
            bool get(int addr, uint8_t *p, int n) {
                assert(addr == 0x11000 || addr == 0x12000 || addr == 0x13000);
                if (fail)
                    return false;
                assert(n <= int(sizeof page));
                memcpy(p, addr == 0x11000 ? page : addr == 0x13000 ? companion : profile, n);
                return true;
            }
            bool set(int addr, uint8_t *p, int n) {
                assert(addr == 0x11000 || addr == 0x12000 || addr == 0x13000);
                if (fail)
                    return false;
                assert(n <= int(sizeof page));
                memcpy(addr == 0x11000 ? page : addr == 0x13000 ? companion : profile, p, n);
                return true;
            }
        } flash;
        void reboot() { abort(); }
    } system;
} api;
int nrf_crypto_rng_vector_generate(uint8_t *data, size_t size) {
    static std::mt19937 random(73); // Reproducible fixture, never used in firmware
    while (size--)
        *data++ = random();
    return 0;
}

#include "mesh_port.h"
struct Node {
    field::State app;
    field::Clock rtc;
    field::Link link{app};
    field::Entropy rng;
    StaticPoolPacketManager pool{8};
    SimpleMeshTables tables;
    field::Messenger chat{app, link, rtc, rng, pool, tables};
    void start() {
        memset(api.system.flash.companion, 255, 4096);
        memset(api.system.flash.page, 255, sizeof api.system.flash.page);
        app.radio.enter(field::Chat, millis());
        assert(chat.init());
        assert(!chat.send(true) && app.txError == field::needUtc);
        assert(!rtc.getCurrentTime());
        app.synced();
        assert(!app.txError);
        rtc.setCurrentTime(1800000000);
        app.radio.fault = true;
        assert(!chat.send(true) && strstr(app.txError, "Radio fault"));
        app.radio.fault = false;
        app.recipient = 2;
        assert(!chat.send(false) && strstr(app.txError, "Contact missing"));
        app.recipient = 0;
    }
    void poll(Node &peer) {
        chat.loop();
        if (Radio.length) {
            assert(link.sending && !peer.link.len);
            memcpy(peer.link.data, Radio.bytes, Radio.length);
            peer.link.len = Radio.length;
            Radio.length = 0;
            link.sending = false;
        }
    }
};
static Node a, b;
void exchange() {
    for (int i = 0; i < 1000; i++) {
        a.poll(b);
        b.poll(a);
        delay(5);
    }
}
#include "companion_test.h"
int main() {
    a.start();
    b.start();
    static Node restored, bad;
    assert(restored.chat.init());
    assert(restored.chat.self_id.matches(b.chat.self_id));
    api.system.flash.page[15] ^= 1;
    assert(!bad.chat.init());
    assert(!a.chat.self_id.matches(b.chat.self_id));
    a.app.gps = {410000000, -930000000, true};
    assert(a.chat.send(true));
    exchange();
    assert(b.chat.getNumContacts() == 1);
    ContactInfo info{};
    assert(b.chat.getContactByIdx(MAX_ANON_CONTACTS, info));
    assert(!info.gps_lat && !info.gps_lon);
    assert(b.chat.send(true));
    exchange();
    assert(a.chat.getNumContacts() == 1);
    a.app.sharing = true;
    assert(a.chat.send(true));
    exchange();
    assert(b.chat.getContactByIdx(MAX_ANON_CONTACTS, info));
    assert(info.gps_lat == 41000000 && info.gps_lon == -93000000);
    for (int i = 0; i < 3; i++) {
        a.app.recipient = i;
        snprintf(a.app.draft, sizeof a.app.draft, "TEST %d", i);
        assert(a.chat.send(false) && !a.app.txError);
        if (i == 2)
            assert(!a.chat.send(false) && strstr(a.app.txError, "previous direct ACK"));
        exchange();
        printf("Peer received %s\n", b.app.messages.at(0).s);
        assert(strstr(b.app.messages.at(0).s, a.app.draft));
    }
    assert(!a.chat.pending && strstr(a.app.messages.at(0).s, "Acknowledged"));
    memset(api.system.flash.profile, 255, 4096);
    assert(!a.chat.pinned(2) && a.chat.pinned(2, true) && a.chat.pinned(2));
    memcpy(&restored.chat.profile, api.system.flash.profile, sizeof(field::Profile));
    assert(restored.chat.profile.valid());
    restored.chat.restorePeers();
    assert(restored.chat.getContactByIdx(MAX_ANON_CONTACTS, info));
    assert(info.id.matches(b.chat.self_id) && !info.gps_lat && !info.gps_lon);
    assert(a.chat.pinned(2, true) && !a.chat.pinned(2));
    field::Profile next{};
    strcpy(next.tag, "#ridge");
    strcpy(next.name, "Rover");
    assert(a.chat.saveProfile(next));
    strcpy(b.app.hashtag, "#ridge");
    assert(b.chat.updateTag());
    a.app.localAdvert = true;
    assert(a.chat.send(true));
    exchange();
    assert(b.chat.getContactByIdx(MAX_ANON_CONTACTS, info) && !strcmp(info.name, "Rover"));
    a.app.recipient = 1;
    strcpy(a.app.draft, "custom group");
    assert(a.chat.send(false));
    exchange();
    assert(strstr(b.app.messages.at(0).s, "#ridge > Rover: custom group"));
    auto &p = a.chat.phone;
    auto &q = b.chat.phone;
    q.inbox.count = 0;
    uint8_t hello[] = {1, 0, 0, 0, 0, 0, 0, 0};
    uint8_t query[] = {22, 7}, channel[] = {31, 1}, contacts[] = {4}, get[] = {10}, key[] = {23};
    uint8_t time[] = {6, 0, 0, 0, 0};
    p.request(a.chat, channel, 2);
    assert(p.reply.data[0] == 1);
    p.accepted();
    p.request(a.chat, query, 2);
    assert(p.reply.len == 82 && p.reply.data[0] == 13 && p.reply.data[3] == 2);
    p.accepted();
    p.request(a.chat, hello, 8);
    assert(p.reply.data[0] == 5 && p.reply.len == 63 && !memcmp(p.reply.data + 58, "Rover", 5));
    p.accepted();
    p.request(a.chat, channel, 2);
    assert(p.reply.data[0] == 18 && !strcmp((char *)p.reply.data + 2, "#ridge"));
    p.accepted();
    p.request(a.chat, contacts, 1);
    assert(p.reply.data[0] == 2 && p.reply.data[1] == 1);
    p.accepted();
    p.next(a.chat);
    assert(p.reply.data[0] == 3 && p.reply.len == 148 &&
           !memcmp(p.reply.data + 1, b.chat.self_id.pub_key, 32));
    p.accepted();
    p.next(a.chat);
    assert(p.reply.data[0] == 4);
    p.accepted();
    p.request(a.chat, key, 1);
    assert(p.reply.data[0] == 1);
    p.accepted();
    p.request(a.chat, time, 5);
    assert(p.reply.data[0] == 1);
    p.accepted();
    uint32_t utc = 1810000000;
    memcpy(time + 1, &utc, 4);
    p.request(a.chat, time, 5);
    assert(!a.app.phoneTime && a.rtc.getCurrentTime() != utc);
    p.accepted();
    a.app.gpsTime = false;
    p.request(a.chat, time, 5);
    assert(a.app.phoneTime && a.rtc.getCurrentTime() == utc);
    p.accepted();
    uint8_t group[12] = {3, 0, 1};
    memcpy(group + 3, &utc, 4);
    memcpy(group + 7, "Hello", 5);
    p.request(a.chat, group, sizeof group);
    assert(p.reply.data[0] == 0);
    p.accepted();
    exchange();
    assert(q.inbox.count == 1 && strstr(b.app.messages.at(0).s, "Rover: Hello"));
    q.request(b.chat, hello, 8);
    q.accepted();
    q.next(b.chat);
    assert(q.reply.data[0] == 0x83);
    q.accepted();
    q.request(b.chat, get, 1);
    assert(q.reply.data[0] == 17 && q.reply.data[4] == 1 &&
           !memcmp(q.reply.data + 11, "Rover: Hello", 12));
    q.disconnect();
    assert(q.inbox.count == 1);
    q.request(b.chat, hello, 8);
    q.accepted();
    q.request(b.chat, get, 1);
    q.accepted();
    assert(q.inbox.count == 0);
    uint8_t dm[17] = {2};
    memcpy(dm + 3, &utc, 4);
    memcpy(dm + 7, b.chat.self_id.pub_key, 6);
    memcpy(dm + 13, "Test", 4);
    p.request(a.chat, dm, sizeof dm);
    assert(p.reply.data[0] == 6 && p.reply.len == 10);
    uint32_t ack = p.read32(p.reply.data + 2);
    p.accepted();
    exchange();
    p.next(a.chat);
    assert(p.reply.data[0] == 0x82 && p.read32(p.reply.data + 1) == ack && !a.chat.pending);
    assert(q.inbox.count == 1 && q.inbox.at(0).data[0] == 16 &&
           !memcmp(q.inbox.at(0).data + 16, "Test", 4));
    assert(!strcmp(a.app.draft, "custom group") && a.app.recipient == 1);
    assert(a.chat.rangeTest(2) && !a.chat.rangeTest(2));
    exchange();
    assert(a.app.rangeSent == 1 && a.app.rangeAck == 1 && !a.app.directPending);
    companionTests();
    puts("Companion handshake, clock, contacts, groups, offline queue, DM ACK and range passed");
    puts("Saved public peer, zero-hop advert, node name and custom hashtag passed");
    puts("MeshCore discovery, location opt-in, two groups, direct message and ACK passed");
}
