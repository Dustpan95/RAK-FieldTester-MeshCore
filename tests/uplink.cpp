#include <cassert>
#include "uplink.h"
using namespace field;
int main() {
    uint8_t p[255];
    Inspector d;
    int count = 0;
    for (int n; (n = getchar()) != EOF;) {
        assert(fread(p, 1, n, stdin) == size_t(n));
        Frame f{};
        assert(parse(f, p, n) && f.counter == 0x3412 && f.port == 10 && f.size == n - 15);
        d.load(f);
        assert(!d.valid);
        // Deterministic fixtures generated in tests/uplink.py
        strcpy(d.input, "000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F0001");
        d.commit();
        assert(d.valid && !d.input[0]);
        for (int i = 0; i < f.size; i++)
            assert(d.plain[i] == i);
        d.session.upper = 0;
        d.load(f);
        assert(!d.valid && !d.plain[2]);
        d.session.upper = 1;
        f.raw[n - 1] ^= 1;
        d.load(f);
        assert(!d.valid);
        d.session.clear();
        assert(!d.session.address[0] && !d.session.application[5]);
        count++;
    }
    assert(count == 240);
    puts("LoRaWAN 1.0.x MIC, counter high bits, FOpts, 240 sizes, modified MIC and key erasure passed");
}
