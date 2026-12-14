#include "startup.h"
#include "storage.h"
#include <cassert>
#include <cstdio>

using namespace field;

struct FakeFlash {
    uint8_t page[pageSize];
    bool readable = true, writable = true, corrupt = false;
    int writes = 0;
    FakeFlash() { memset(page, 0xff, sizeof page); }
    bool get(uint32_t, uint8_t *out, size_t n) {
        assert(n == pageSize);
        memcpy(out, page, n);
        return readable;
    }
    bool set(uint32_t, uint8_t *in, size_t n) {
        ++writes;
        if (!writable)
            return false;
        memcpy(page, in, n);
        if (corrupt)
            page[0] ^= 1;
        return true;
    }
};

int main() {
    Startup boot;
    const char *version = "RUI_BOOT_0.7_nRF52840";
    boot.begin(0, false, false, version);
    assert(boot.startOnce(0) && !boot.running() && !boot.startOnce(10));
    boot.ready();
    assert(boot.running() && !boot.command(true, "HOLD"));
    boot.begin(UINT32_MAX - 99, true, false, version);
    assert(!boot.startOnce(7899) && boot.startOnce(7900));
    boot.begin(0, true, false, version);
    assert(!boot.command(false, "HOLD") && !boot.command(true, "") && !boot.command(true, nullptr));
    assert(boot.command(true, "HOLD") && boot.command(true, "?"));
    assert(!strcmp(boot.status(), "HELD") && !boot.startOnce(60000));
    assert(boot.command(true, "RUN") && boot.startOnce(60001));
    boot.begin(0, true, true, version);
    assert(!strcmp(boot.status(), "WATCHDOG") && !boot.command(true, "RUN") && !boot.startOnce(9000));
    boot.begin(0, false, false, "Unknown");
    assert(!strcmp(boot.status(), "BOOT_MISMATCH") && !boot.command(true, "RUN"));
    boot.ready();
    assert(!boot.startOnce(9000) && !boot.running());

    FakeFlash flash;
    Record rec{Config{}, Home, 0};
    auto save = [&]() {
        rec.check = crc(&rec, offsetof(Record, check));
        return writePage(flash, prefsOffset, (uint8_t *)&rec, sizeof rec);
    };
    assert(!writePage(flash, 0, (uint8_t *)&rec, sizeof rec));
    flash.readable = false;
    assert(!save());
    flash.readable = true;
    flash.page[pageSize - 1] = 42;
    assert(!save() && flash.writes == 0 && flash.page[pageSize - 1] == 42);
    flash.page[pageSize - 1] = 0xff;
    assert(save() && save() && flash.writes == 1);
    rec.resume = 255;
    assert(!save() && flash.writes == 1);
    rec.resume = Chat;
    assert(save() && flash.writes == 2);
    flash.page[4] ^= 1;
    assert(!save() && flash.writes == 2);
    flash = FakeFlash{};
    flash.writable = false;
    assert(!save());
    flash.writable = true;
    flash.corrupt = true;
    assert(!save());
    Keys keys{};
    keys.check = crc(keys.bytes, sizeof keys.bytes);
    flash = FakeFlash{};
    auto create = [&]() { return writePage(flash, identityOffset, (uint8_t *)&keys, sizeof keys); };
    flash.page[700] = 0;
    assert(!create() && flash.writes == 0);
    flash.page[700] = 0xff;
    assert(create() && !create() && flash.writes == 1);
    puts("Startup USB hold, version and watchdog locks, flash conflicts and readback passed");
}
