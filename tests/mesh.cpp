#include <Packet.h>
#include <cassert>
#include <cstdio>
#include <cstring>
int main() {
    mesh::Packet out, in;
    out.header = (PAYLOAD_TYPE_GRP_TXT << PH_TYPE_SHIFT) | ROUTE_TYPE_FLOOD;
    out.setPathHashSizeAndCount(2, 1);
    out.path[0] = 5;
    out.path[1] = 8;
    out.payload_len = 4;
    memcpy(out.payload, "data", 4);
    uint8_t buf[MAX_TRANS_UNIT] = {}, a[MAX_HASH_SIZE], b[MAX_HASH_SIZE];
    auto n = out.writeTo(buf);
    const uint8_t want[] = {0x15, 0x41, 5, 8, 'd', 'a', 't', 'a'};
    assert(n == sizeof want && !memcmp(buf, want, n));
    assert(in.readFrom(buf, n));
    assert(in.payload_len == 4 && !memcmp(in.payload, "data", 4));
    out.calculatePacketHash(a);
    in.calculatePacketHash(b);
    assert(!memcmp(a, b, sizeof a));
    in.payload[2] ^= 1;
    in.calculatePacketHash(b);
    assert(memcmp(a, b, sizeof a));
    assert(!mesh::Packet::isValidPathLen(0xc1));
    puts("Official MeshCore packet round trip and hash checks passed");
}
