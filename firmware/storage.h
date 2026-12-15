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

constexpr uint32_t profileOffset = 0x12000;
static_assert(profileOffset == identityOffset + pageSize && profileOffset + pageSize <= 0x20000,
              "profile page");
struct SavedPeer {
    uint8_t key[32]{}, type = 0;
    char name[32]{};
};
struct Profile {
    uint32_t magic = 0x4d534831;
    char name[16] = "Field", tag[16] = "#field";
    SavedPeer peers[8]{};
    int find(const uint8_t *key) const {
        for (int i = 0; i < 8; i++)
            if (peers[i].type && !memcmp(peers[i].key, key, 32))
                return i;
        return -1;
    }
    uint32_t check = 0;
    bool valid() const {
        for (const auto &peer : peers)
            if (peer.name[31])
                return false;
        return magic == 0x4d534831 && name[0] && !name[15] && tag[0] == '#' && tag[1] && !tag[15] &&
               check == crc(this, offsetof(Profile, check));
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

// Shared by foreground-only, non-nested flash transactions. Wipe all exit paths.
struct FlashScratch {
    static uint8_t *buffer() {
        alignas(4) static uint8_t data[pageSize];
        return data;
    }
    ~FlashScratch() {
        volatile uint8_t *p = buffer();
        for (size_t i = 0; i < pageSize; ++i)
            p[i] = 0;
    }
};
// Called only by the foreground application. Use static scratch to keep a
// page off the MCU stack, and clear the scratch after reading key material.
template <typename Flash>
bool writePage(Flash &flash, uint32_t offset, uint8_t *bytes, size_t n, bool replaceIdentity = false) {
    const bool settings = offset == prefsOffset && n == sizeof(Record);
    const bool profile = offset == profileOffset && n == sizeof(Profile);
    if (!bytes || (!profile && !settings && (offset != identityOffset || n != sizeof(Keys))))
        return false;
    if (profile) {
        Profile next{};
        memcpy(&next, bytes, n);
        if (!next.valid())
            return false;
    } else if (settings) {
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
    FlashScratch scratch;
    auto page = scratch.buffer();
    bool ok = flash.get(offset, page, pageSize) && erased(page + n, pageSize - n);
    if (ok && !erased(page, n)) {
        Record current{};
        if (settings)
            memcpy(&current, page, sizeof current);
        ok = settings && current.valid();
        if (offset == identityOffset && replaceIdentity) {
            uint32_t previous;
            memcpy(&previous, page + offsetof(Keys, check), 4);
            ok = previous == crc(page, offsetof(Keys, check));
        }
        if (profile) {
            Profile previous{};
            memcpy(&previous, page, n);
            ok = previous.valid();
        }
    }
    if (ok && memcmp(bytes, page, n) != 0) {
        ok = flash.set(offset, bytes, n) && flash.get(offset, page, pageSize) &&
             memcmp(bytes, page, n) == 0 && erased(page + n, pageSize - n);
    }
    return ok;
}
} // namespace field
