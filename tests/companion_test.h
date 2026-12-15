// The mobile protocol is binary. Drive it against the same two upstream
// BaseChatMesh instances as the standalone tests, including simulated radio replies.
#include <vector>
using Bytes = std::vector<uint8_t>;
static bool covered[256]{};
field::PhoneFrame request(Node &node, Bytes bytes, int expected) {
    auto &p = node.chat.phone;
    assert(!p.reply.len);
    p.request(node.chat, bytes.data(), bytes.size());
    auto result = p.reply;
    if (!result.len || result.data[0] != expected) {
        fprintf(stderr, "cmd %d wanted %d got %d (%d)\n", bytes[0], expected, result.data[0],
                result.data[1]);
        abort();
    }
    if (expected != 1)
        covered[bytes[0]] = true;
    p.accepted();
    return result;
}
Bytes peerCmd(int cmd, int start = 1) {
    Bytes bytes(start + 32);
    bytes[0] = cmd;
    memcpy(bytes.data() + start, b.chat.self_id.pub_key, 32);
    return bytes;
}
void put32(Bytes &b, unsigned i, uint32_t v) {
    memcpy(b.data() + i, &v, 4);
}
field::PhoneFrame pushed(Node &node, int code) {
    auto &p = node.chat.phone;
    for (int i = 0; i < 16; ++i) {
        p.next(node.chat);
        auto f = p.reply;
        p.accepted();
        if (f.len && f.data[0] == code)
            return f;
    }
    fprintf(stderr, "Missing push %d\n", code);
    abort();
}
void companionTests() {
    auto &p = a.chat.phone;
    p.accepted();
    auto device = request(a, {22, 14}, 13);
    assert(device.len == 82 && device.data[1] == 14 && device.data[2] == 6 && device.data[3] == 2);
    Bytes hello(8);
    hello[0] = 1;
    request(a, hello, 5);
    a.app.batteryMv = 3980;
    assert(request(a, {20}, 12).len == 11);
    assert(request(a, {56, 0}, 24).len == 11);
    assert(request(a, {56, 1}, 24).len == 14);
    assert(request(a, {56, 2}, 24).len == 30);
    request(a, {56, 3}, 1);
    request(a, {40}, 21);
    request(a, {41, 'g', 'p', 's', ':', '0'}, 0);
    request(a, {41, 'g', 'p', 's', ':', '1'}, 0);
    auto cliCommand = [](const char *cmd) {
        Bytes data{66, 0};
        data.insert(data.end(), cmd, cmd + strlen(cmd));
        return request(a, data, 29);
    };
    assert(!strcmp((const char *)cliCommand("board").data + 1, "RAK10701 Plus VC"));
    assert(!strcmp((const char *)cliCommand("set radio 910.525,62.5,7,5").data + 1, "OK"));
    assert(!strncmp((const char *)cliCommand("set radio 910.525,62.5,7,5,2").data + 1, "Error", 5));
    assert(!strncmp((const char *)cliCommand("ab|get radio").data + 1, "ab|> 910.525,62.500,7,5", 23));
    request(a, {5}, 9);
    Bytes time(5);
    time[0] = 6;
    put32(time, 1, a.rtc.getCurrentTime() + 1);
    request(a, time, 0);
    request(a, {7, 0}, 0);
    exchange();
    request(a, {4}, 2);
    pushed(a, 4);
    request(a, {10}, 10);
    request(a, {23}, 1);
    request(a, {51, 'r', 'e', 's', 'e', 't'}, 1);
    request(a, {24}, 1);
    request(a, {19, 'b'}, 1);
    // A valid signature must verify against the same key used for messages.
    request(a, {35}, 1);
    auto sign = request(a, {33}, 19);
    assert(p.read32(sign.data + 2) == 8192);
    request(a, {34, 'a', 'b'}, 0);
    request(a, {34, 'c'}, 0);
    auto signature = request(a, {35}, 20);
    assert(a.chat.self_id.verify(signature.data + 1, (const uint8_t *)"abc", 3));
    request(a, {35}, 1);
    request(a, {33}, 19);
    request(a, {34, 42}, 0);
    p.disconnect();
    request(a, hello, 5);
    request(a, {35}, 1);
    Bytes channel(50);
    channel[0] = 32;
    channel[1] = 1;
    memcpy(channel.data() + 2, "Office", 6);
    for (int i = 34; i < 50; i++)
        channel[i] = i;
    assert(request(a, channel, 1).data[1] == 4);
    assert(!strcmp(a.app.draft, "custom group"));
    a.app.draft[0] = 0;
    api.system.flash.fail = true;
    assert(request(a, channel, 1).data[1] == 5);
    api.system.flash.fail = false;
    assert(!a.app.customChannel[1]);
    request(a, channel, 0);
    assert(!strcmp(a.app.groupName[1], "Office"));
    auto group = request(a, {31, 1}, 18);
    assert(!memcmp(group.data + 1, channel.data() + 1, 49));
    ChannelDetails match{};
    assert(a.chat.getChannel(1, match) && b.chat.setChannel(1, match));
    Bytes text = {3, 0, 1, 0, 0, 0, 0, 'H', 'i'};
    put32(text, 3, a.rtc.getCurrentTime());
    request(a, text, 0);
    exchange();
    request(a, {62, 1, 255, 9, 0, 11, 12}, 0);
    exchange();
    auto data = b.chat.phone.inbox.at(0);
    assert(data.data[0] == 27 && data.data[6] == 9 && data.data[8] == 2 && data.data[10] == 12);
    strcpy(a.app.draft, "desk");
    assert(a.chat.send(false));
    exchange();
    assert(strstr(b.app.messages.at(0).s, "desk"));
    a.app.draft[0] = 0;
    auto getKey = peerCmd(30);
    auto contact = request(a, getKey, 3);
    assert(contact.len == 148);
    Bytes edit(contact.data, contact.data + 148);
    edit[0] = 9;
    edit[34] = 1;
    memset(edit.data() + 100, 0, 32);
    memcpy(edit.data() + 100, "Bench", 5);
    request(a, edit, 0);
    assert(!strcmp((char *)request(a, getKey, 3).data + 100, "Bench"));
    edit[35] = 0xfe;
    request(a, edit, 1);
    edit[35] = 255;
    request(a, peerCmd(13), 0);
    request(a, peerCmd(42, 2), 22);
    auto ad = request(a, peerCmd(17), 11);
    assert(ad.len > 100);
    request(a, {17}, 11);
    request(a, peerCmd(16), 0);
    exchange();
    request(a, {8, 'D', 'e', 's', 'k'}, 0);
    assert(!strcmp(a.app.node, "Desk"));
    // Remote telemetry is opt-in. Exercise hardware-independent Cayenne LPP fields.
    b.app.batteryMv = 4010;
    b.app.chipTemp = 223;
    b.chat.store.cfg.telemetry = 2;
    request(a, peerCmd(39, 4), 6);
    exchange();
    auto tele = pushed(a, 0x8b);
    assert(tele.data[8] == 1 && tele.data[9] == 116 && tele.data[10] == 1 && tele.data[11] == 145);
    request(a, peerCmd(52, 2), 6);
    exchange();
    pushed(a, 0x8d);
    request(a, {38, 0, 0, 0, 1}, 0);
    Bytes loc(9);
    loc[0] = 14;
    put32(loc, 1, 41100000);
    put32(loc, 5, -93000000);
    request(a, loc, 0);
    assert(request(a, {39, 0, 0, 0}, 0x8b).len == 12);
    assert(p.read32(request(a, hello, 5).data + 36) == 0);
    request(a, {38, 0, 0, 1}, 0);
    assert(request(a, {39, 0, 0, 0}, 0x8b).len == 23);
    Bytes admin = peerCmd(26);
    admin.push_back('x');
    request(a, admin, 6);
    exchange();
    ContactInfo c{};
    assert(a.chat.getContactByIdx(MAX_ANON_CONTACTS, c));
    uint8_t login[13] = {0, 0, 0, 0, 0, 1, 3};
    a.chat.onContactResponse(c, login, 13);
    pushed(a, 0x85);
    request(a, peerCmd(28), 0);
    request(a, peerCmd(29), 0);
    request(a, peerCmd(28), 1);
    request(a, peerCmd(27), 6);
    exchange();
    a.chat.onContactResponse(c, login, 13);
    pushed(a, 0x87);
    Bytes binary = peerCmd(50);
    binary.push_back(4);
    request(a, binary, 6);
    exchange();
    binary[0] = 57;
    request(a, binary, 6);
    exchange();
    Bytes cli(16);
    cli[0] = 2;
    cli[1] = 3;
    memcpy(cli.data() + 7, c.id.pub_key, 6);
    memcpy(cli.data() + 13, "ver", 3);
    request(a, cli, 6);
    exchange();
    assert(b.chat.phone.inbox.at(0).data[11] == 3);
    Bytes radio(12);
    radio[0] = 11;
    put32(radio, 1, 915000);
    put32(radio, 5, 125000);
    radio[9] = 9;
    radio[10] = 6;
    radio[11] = 1;
    request(a, radio, 1);
    radio[11] = 0;
    request(a, radio, 0);
    request(a, {12, 14}, 0);
    auto self = request(a, hello, 5);
    assert(p.read32(self.data + 48) == 915000 && self.data[56] == 9 && self.data[57] == 6 &&
           self.data[2] == 14);
    put32(radio, 1, 868000);
    request(a, radio, 1);
    request(a, {12, 23}, 1);
    request(a, {61, 0, 2}, 0);
    request(a, {58, 2, 4}, 0);
    assert(request(a, {59}, 25).data[2] == 4);
    request(a, {60}, 26);
    request(a, {37, 0, 0, 0, 0}, 0);
    request(a, {21, 0, 0, 0, 0, 232, 3, 0, 0}, 0);
    assert(p.read32(request(a, {43}, 23).data + 5) == 1000);
    Bytes scope(48);
    scope[0] = 63;
    scope[1] = 'A';
    scope[32] = 9;
    request(a, scope, 0);
    assert(request(a, {64}, 28).data[32] == 9);
    request(a, {54, 1}, 0);
    request(a, {54, 0}, 0);
    request(a, {63}, 0);
    assert(request(a, {64}, 28).len == 1);
    field::PhoneStore reload;
    assert(reload.load() && reload.cfg.find(c.id.pub_key) && reload.cfg.freq == 915000 &&
           !strcmp(reload.cfg.channels[1].name, "Office"));
    api.system.flash.companion[4010] = 1;
    assert(!reload.load() && !reload.commit());
    api.system.flash.companion[4010] = 255;
    request(a, peerCmd(15), 0);
    request(a, getKey, 1);
    request(a, edit, 0);
    request(a, getKey, 3);
    Bytes imp(ad.data, ad.data + ad.len);
    imp[0] = 18;
    request(a, imp, 0);
    exchange();
    request(a, {25, 0, 1, 2, 3, 4}, 0);
    exchange();
    request(a, {55, 0x80, 1, 2, 3}, 0);
    exchange();
    request(a, {36, 1, 2, 3, 4, 0, 0, 0, 0, 0, 7}, 6);
    exchange();
    Bytes raw{65, 1};
    raw.insert(raw.end(), ad.data + 1, ad.data + ad.len);
    request(a, raw, 0);
    exchange();
    request(a, {65, 1, 0, 0, 0}, 1);
    request(a, {62, 1, 60, 1, 0}, 1);
    request(a, {99}, 1);
    // No private material leaves the link without a matching, unexpired grant.
    a.app.keyAction = 23;
    a.app.keyUntil = millis() - 1;
    request(a, {23}, 1);
    a.app.keyAction = 23;
    a.app.keyUntil = millis() + 60000;
    auto backup = request(a, {23}, 14);
    assert(backup.len == 65);
    request(a, {23}, 1);
    Bytes impKey(backup.data, backup.data + 65);
    impKey[0] = 24;
    request(a, impKey, 1);
    a.app.keyAction = 24;
    a.app.keyUntil = millis() + 60000;
    // Earlier startup test deliberately corrupted this page. Never overwrite it.
    assert(request(a, impKey, 1).data[1] == 5);
    api.system.flash.page[15] ^= 1;
    a.app.keyAction = 24;
    request(a, impKey, 0);
    assert(a.app.rebootPhone);
    static Node rebooted;
    assert(rebooted.chat.init() && rebooted.chat.self_id.matches(a.chat.self_id));
    assert(rebooted.chat.getNumContacts() == 1 && rebooted.app.radio.chatTune().sf == 9);
    assert(rebooted.chat.restoreGroup(1) && !strcmp(rebooted.app.groupName[1], "#field"));
    rebooted.app.radio.enter(field::Chat, millis());
    request(rebooted, hello, 5);
    rebooted.app.keyUntil = millis() + 60000;
    rebooted.app.keyAction = 51;
    request(rebooted, {51, 'r', 'e', 's', 'e', 't'}, 0);
    static Node cleared;
    assert(cleared.chat.init() && !cleared.chat.self_id.matches(a.chat.self_id) &&
           cleared.chat.getNumContacts() == 0 && !cleared.app.customChannel[1]);
    cleared.app.radio.enter(field::Chat, millis());
    request(cleared, hello, 5);
    request(cleared, {19, 'r', 'e', 'b', 'o', 'o', 't'}, 0);
    assert(cleared.app.rebootPhone);
    const int cmds[] = {
#include "command_ids.inc"
    };
    for (int cmd : cmds)
        if (!covered[cmd]) {
            fprintf(stderr, "Missing command %d\n", cmd);
            abort();
        }
    printf("%zu upstream companion command IDs exercised with success responses\n",
           sizeof(cmds) / sizeof(*cmds));
    puts("Companion v14 settings, contacts, binary channels, room, telemetry, routing, signing and key "
         "guards passed");
}
