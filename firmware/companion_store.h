#pragma once
// Public peer records deliberately exclude the derived shared secrets in ContactInfo.
namespace field {
constexpr uint32_t companionOffset = profileOffset + pageSize;
struct StoredContact {
    uint8_t key[32]{}, type = 0, flags = 0, route = OUT_PATH_UNKNOWN, path[64]{};
    char name[32]{};
    uint32_t advert = 0, modified = 0, sync = 0;
    int32_t lat = 0, lon = 0;
    void capture(const ContactInfo &c) {
        memset(path, 0, sizeof path);
        memcpy(key, c.id.pub_key, 32);
        type = c.type;
        flags = c.flags;
        route = c.out_path_len;
        if (mesh::Packet::isValidPathLen(route))
            mesh::Packet::writePath(path, c.out_path, route);
        memcpy(name, c.name, 32);
        name[31] = 0;
        advert = c.last_advert_timestamp;
        modified = c.lastmod;
        sync = c.sync_since;
        lat = c.gps_lat;
        lon = c.gps_lon;
    }
    void restore(ContactInfo &c) const {
        c = ContactInfo{};
        memcpy(c.id.pub_key, key, 32);
        c.type = type;
        c.flags = flags;
        c.out_path_len = route;
        memcpy(c.out_path, path, 64);
        memcpy(c.name, name, 32);
        c.last_advert_timestamp = advert;
        c.lastmod = modified;
        c.sync_since = sync;
        c.gps_lat = lat;
        c.gps_lon = lon;
    }
};
struct StoredChannel {
    uint8_t set = 0;
    char name[32]{};
    uint8_t secret[16]{};
};
inline int bwIndex(uint32_t hz) {
    const uint32_t widths[] = {125000, 250000, 500000, 7800, 10400, 15600, 20800, 31250, 41700, 62500};
    for (int i = 0; i < 10; i++)
        if (hz == widths[i])
            return i;
    return -1;
}
struct PhoneConfig {
    uint32_t magic = 0x34434d46;
    uint32_t freq = 0, width = 62500, rx = 0, air = 1000, pin = 0;
    uint8_t sf = 7, cr = 5, repeat = 0, manual = 0, telemetry = 0, multi = 0, hash = 0, autoAdd = 0,
            hops = 0;
    int8_t power = 10;
    char scopeName[31]{};
    uint8_t scopeKey[16]{};
    StoredChannel channels[2];
    StoredContact peers[MAX_CONTACTS];
    uint32_t check = 0;
    bool valid() const {
        if (magic != 0x34434d46 || check != crc(this, offsetof(PhoneConfig, check)) ||
            (freq && (freq < 902000 || freq > 928000)) || bwIndex(width) < 0 || sf < 5 || sf > 12 ||
            cr < 5 || cr > 8 || power < -9 || power > 22 || hash > 2 || scopeName[30] ||
            (repeat && freq != 918000) || (pin && (pin < 100000 || pin > 999999)))
            return false;
        for (auto &c : channels)
            if (c.name[31])
                return false;
        for (auto &c : peers)
            if (c.name[31] || (c.route != OUT_PATH_UNKNOWN && !mesh::Packet::isValidPathLen(c.route)))
                return false;
        return true;
    }
    StoredContact *find(const uint8_t *key, bool create = false) {
        StoredContact *empty = nullptr;
        for (auto &c : peers) {
            if (c.type && !memcmp(c.key, key, 32))
                return &c;
            if (!c.type && !empty)
                empty = &c;
        }
        return create ? empty : nullptr;
    }
};
static_assert(sizeof(PhoneConfig) < pageSize && companionOffset + pageSize <= 0x20000,
              "companion page");
struct PhoneStore {
    PhoneConfig cfg, edit;
    bool blocked = false;
    bool load() {
        FlashScratch scratch;
        auto page = scratch.buffer();
        blocked = true;
        if (!api.system.flash.get(companionOffset, page, pageSize))
            return false;
        if (!erased(page, pageSize)) {
            memcpy(&edit, page, sizeof edit);
            if (!erased(page + sizeof edit, pageSize - sizeof edit) || !edit.valid())
                return false;
            cfg = edit;
        }
        blocked = false;
        return true;
    }
    PhoneConfig &beginEdit() {
        edit = cfg;
        return edit;
    }
    bool commit() {
        edit.check = crc(&edit, offsetof(PhoneConfig, check));
        if (blocked || !edit.valid())
            return false;
        FlashScratch scratch;
        auto page = scratch.buffer();
        if (!api.system.flash.get(companionOffset, page, pageSize) ||
            !erased(page + sizeof cfg, pageSize - sizeof cfg))
            return false;
        if (!erased(page, sizeof cfg) && memcmp(page, &cfg, sizeof cfg))
            return false;
        if (memcmp(page, &edit, sizeof edit) &&
            (!api.system.flash.set(companionOffset, (uint8_t *)&edit, sizeof edit) ||
             !api.system.flash.get(companionOffset, page, pageSize) ||
             memcmp(page, &edit, sizeof edit) || !erased(page + sizeof edit, pageSize - sizeof edit)))
            return false;
        cfg = edit;
        return true;
    }
};
} // namespace field
