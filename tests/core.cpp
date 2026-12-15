#include "core.h"
#include <cassert>
#include <iostream>
using namespace field;
int main() {
    Config c;
    assert(c.valid());
    c.step = 0;
    assert(!c.valid());
    c = Config{};
    c.bank = 9;
    assert(!c.valid());
    c = Config{};
    c.high = c.low;
    assert(!c.valid());
    assert(crc("123456789", 9) == 0xcbf43926);
    RadioManager r;
    r.enter(Monitor, 0);
    for (int b = 1; b <= 8; b++) {
        r.cfg.bank = b;
        for (int i = 0; i < 33; i++) {
            r.bin = i;
            Tune t = r.tune();
            if (i < 32) {
                assert(t.khz == 902300 + (b - 1) * 1600u + i % 8 * 200u);
                assert(t.sf == 10 - i / 8 && t.bw == 0);
            } else
                assert(t.khz == 903000 + (b - 1) * 1600u && t.sf == 8 && t.bw == 2);
        }
    }
    r.enter(Scan, UINT32_MAX - 10);
    r.schedule(UINT32_MAX - 10);
    assert(!r.ready(20) && r.ready(29));
    assert(r.bins() == 131);
    r.cfg.step = 1;
    assert(r.bins() == 261);
    r.bin = 260;
    assert(r.tune().khz == 928000);
    r.fault = true;
    r.schedule(0);
    assert(!r.ready(1499) && r.ready(1500));
    r.enter(Chat, 0);
    assert(r.tune().khz == 910525 && r.tune().bw == 9 && !r.fault);
    uint8_t p[256] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
    Frame f{};
    for (int i = 0; i <= 256; i++)
        assert(parse(f, p, i) == (i == 23));
    assert(!strcmp(f.id, "100F0E0D0C0B0A09") && !strcmp(f.join, "0807060504030201"));
    p[0] = 0x40;
    assert(!parse(f, p, 16) && parse(f, p, 17));
    assert(!strcmp(f.id, "04030201") && !f.join[0]);
    for (int i = 0; i < 256; i++) {
        p[0] = i;
        for (int n = 0; n < 256; n++)
            assert(parse(f, p, n) == ((i == 0 && n == 23) || ((i == 64 || i == 128) && n >= 17)));
    }
    State s;
    p[0] = 0;
    s.radio.enter(Monitor, 0);
    s.monitor(p, 23, 100, -102, -3);
    strcpy(s.filter, s.frames.at(0).id);
    p[9] = 19;
    s.monitor(p, 23, 120, -112, -4);
    assert(s.frames.count == 1 && s.packets == 2 && s.frames.at(0).khz == 903900);
    assert(s.book.used == 2 && s.book.nodes[0].join);
    ActivityBook book;
    Frame data{};
    data.type = 2;
    strcpy(data.id, "12345678");
    data.counter = 65535;
    data.ms = UINT32_MAX - 499;
    book.receive(data);
    auto &h = book.nodes[0];
    h.expected = 10;
    data.counter = 0;
    data.ms = 500;
    book.receive(data);
    assert(!h.gaps && h.interval == 1000 && h.dueIn(500) == 10);
    data.counter = 4;
    book.receive(data);
    book.receive(data);
    data.counter = 1;
    book.receive(data);
    assert(h.gaps == 3 && h.repeats == 1 && h.discontinuities == 1);
    assert(!book.alarms(15499) && h.status(15500) == 2 && h.status(30500) == 3);
    book.resume(32000);
    assert(!book.alarms(32000));
    for (int i = 1; i <= 28; i++) {
        snprintf(data.id, sizeof data.id, "%08x", i);
        book.receive(data);
        strcpy(book.nodes[book.newest()].label, "A");
    }
    assert(book.used == 24 && book.skipped == 5 && !strcmp(h.id, "12345678"));
    Levels stats;
    assert(stats.extreme(2, false) == -1);
    stats.sample(-100, 1);
    stats.sample(-98, 1);
    stats.sample(-110, 0);
    assert(stats.occupancy(1) == 50 && stats.extreme(2, true) == 1 && stats.extreme(2, false) == 0);
    Levels levels;
    for (int i = 0; i < 261; i++)
        levels.sample(i == 260 ? -68 : -113, i);
    levels.sweep(261);
    levels.sample(-112, 260);
    assert(levels.floor == -113 && levels.peak[260] == -68 && levels.lo == -113 && levels.hi == -68);
    assert(levels.trace.count == 120 && levels.trace.at(0) == -112 && levels.trace.at(1) == -68);
    assert(levels.sum == -113 * 260 - 68 - 112);
    uint8_t b[11];
    payload(b, 0x1234, {-1, 256, true});
    const uint8_t want[] = {18, 52, 1, 255, 255, 255, 255, 0, 0, 1, 0};
    assert(!memcmp(b, want, 11));
    payload(b, 0x1234, {-1, 256, false});
    for (int i = 2; i < 11; i++)
        assert(b[i] == 0);
    std::cout << "US915 plans, rollover, recovery, 65536 frame cases, filters, graphs and location "
                 "privacy passed\n";
}
