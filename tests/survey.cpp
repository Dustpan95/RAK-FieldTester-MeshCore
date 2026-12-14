// Emit survey uplinks with the same C++ encoder used by the RUI3 device.
#include "core.h"
int main() {
    uint8_t b[11];
    uint16_t seq = 65534;
    const field::Fix fixes[] = {{410123456, -930987654, true},
                                {-900000000, 1800000000, true},
                                {123, 456, false},
                                {0, 0, true},
                                {0, -1800000001, true}};
    for (auto fix : fixes) {
        field::payload(b, seq++, fix);
        if (fwrite(b, 1, sizeof b, stdout) != sizeof b)
            return 1;
    }
}
