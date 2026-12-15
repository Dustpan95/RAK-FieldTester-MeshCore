#pragma once
#include "core.h"
#ifndef __wasm__
#include <AES.h>
#include <OMAC.h>
#include <Crypto.h>
#endif
namespace field {
inline void wipe(void *p, size_t n) {
    volatile uint8_t *b = static_cast<volatile uint8_t *>(p);
    while (n--)
        *b++ = 0;
}
// One user-provided LoRaWAN 1.0.x session. No persistence or serial key input.
struct Session {
    char address[9]{};
    uint8_t network[16]{}, application[16]{};
    uint16_t upper = 0;
    void clear() { wipe(this, sizeof *this); }
    bool matches(const Frame &f) const { return address[0] && f.type && !strcmp(address, f.id); }
    bool decode(const Frame &f, uint8_t *out) const {
        if (!matches(f) || f.port < 1 || f.port > 223 || !f.size || f.size + f.start + 4 != f.length)
            return false;
#ifdef __wasm__
        (void)out;
        return false;
#else
        uint8_t block[16] = {0x49}, tag[16], stream[16];
        memcpy(block + 6, f.raw + 1, 4);
        memcpy(block + 10, f.raw + 6, 2);
        block[12] = upper;
        block[13] = upper >> 8;
        block[15] = f.length - 4;
        AES128 aes;
        aes.setKey(network, 16);
        OMAC mac;
        mac.setBlockCipher(&aes);
        mac.initFirst(tag);
        // OMAC's EAX initialization preloads E(K,0). Plain CMAC starts at zero.
        memset(tag, 0, sizeof tag);
        mac.update(tag, block, 16);
        mac.update(tag, f.raw, f.length - 4);
        mac.finalize(tag);
        if (!secure_compare(tag, f.raw + f.length - 4, 4))
            return false;
        aes.setKey(application, 16);
        block[0] = 1;
        for (unsigned i = 0; i < f.size; i++) {
            if (!(i % 16)) {
                block[15] = 1 + i / 16;
                aes.encryptBlock(stream, block);
            }
            out[i] = stream[i % 16] ^ f.raw[f.start + i];
        }
        wipe(stream, sizeof stream);
        return true;
#endif
    }
};
struct Inspector {
    Frame frame{};
    Session session;
    uint8_t plain[255]{};
    char input[69]{};
    int page = 0;
    bool valid = false;
    void close() {
        wipe(plain, sizeof plain);
        wipe(input, sizeof input);
        valid = false;
        page = 0;
    }
    void load(const Frame &f) {
        close();
        frame = f;
        valid = session.decode(frame, plain);
    }
    void commit() {
        if (strlen(input) != 68 || !frame.type)
            return;
        uint8_t buf[34]{};
        for (int i = 0; i < 68; i++) {
            char ch = input[i];
            buf[i / 2] = buf[i / 2] * 16 + (ch <= '9' ? ch - '0' : ch - 'A' + 10);
        }
        memcpy(session.address, frame.id, 9);
        memcpy(session.network, buf, 16);
        memcpy(session.application, buf + 16, 16);
        session.upper = (buf[32] << 8) | buf[33];
        wipe(buf, sizeof buf);
        load(frame);
    }
};
} // namespace field
