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
            uint8_t page[4096]{}, profile[4096]{};
            bool get(int addr, uint8_t *p, int n) {
                assert(addr == 0x11000 || addr == 0x12000);
                assert(n <= int(sizeof page));
                memcpy(p, addr == 0x11000 ? page : profile, n);
                return true;
            }
            bool set(int addr, uint8_t *p, int n) {
                assert(addr == 0x11000 || addr == 0x12000);
                assert(n <= int(sizeof page));
                memcpy(addr == 0x11000 ? page : profile, p, n);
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
    puts("Saved public peer, zero-hop advert, node name and custom hashtag passed");
    puts("MeshCore discovery, location opt-in, two groups, direct message and ACK passed");
}
