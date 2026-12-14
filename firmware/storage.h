#pragma once
#include <stddef.h>
#include "core.h"

namespace field {
// RUI rewrites a whole nRF52840 erase page for even a small record. Reserve
// one page per record and never claim space that contains unrelated data.
constexpr uint32_t prefsOffset = 0x10000, identityOffset = 0x11000;
constexpr size_t pageSize = 4096;
static_assert(prefsOffset % pageSize == 0 && identityOffset == prefsOffset + pageSize &&
                  identityOffset + pageSize <= 0x20000,
              "records must stay inside the RUI3 user partition");
struct Record {
    Config cfg;
    uint32_t resume, check;
    bool valid() const {
        return cfg.valid() && resume <= Survey && check == crc(this, offsetof(Record, check));
    }
};

struct Keys {
    uint8_t bytes[96];
    uint32_t check;
};
static_assert(sizeof(Record) == 28 && sizeof(Keys) == 100, "preserve stored record formats");

inline bool erased(const uint8_t *p, size_t size) {
    for (size_t i = 0; i < size; ++i)
        if (p[i] != 0xff)
            return false;
    return true;
}

// Called only by the foreground application. Use static scratch to keep a
// page off the MCU stack, and clear the scratch after reading key material.
template <typename Flash> bool writePage(Flash &flash, uint32_t offset, uint8_t *bytes, size_t n) {
    const bool settings = offset == prefsOffset && n == sizeof(Record);
    if (!bytes || (!settings && (offset != identityOffset || n != sizeof(Keys))))
        return false;
    if (settings) {
        Record next{};
        memcpy(&next, bytes, sizeof next);
        if (!next.valid())
            return false;
    } else {
        uint32_t check;
        memcpy(&check, bytes + offsetof(Keys, check), sizeof check);
        if (check != crc(bytes, offsetof(Keys, check)))
            return false;
    }
    alignas(4) static uint8_t page[pageSize];
    bool ok = flash.get(offset, page, sizeof page) && erased(page + n, pageSize - n);
    if (ok && !erased(page, n)) {
        Record current{};
        if (settings)
            memcpy(&current, page, sizeof current);
        ok = settings && current.valid();
    }
    if (ok && memcmp(bytes, page, n) != 0) {
        ok = flash.set(offset, bytes, n) && flash.get(offset, page, sizeof page) &&
             memcmp(bytes, page, n) == 0 && erased(page + n, pageSize - n);
    }
    volatile uint8_t *wipe = page;
    for (size_t i = 0; i < sizeof page; ++i)
        wipe[i] = 0;
    return ok;
}
} // namespace field
