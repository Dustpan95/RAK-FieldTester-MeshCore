// Included inside field after the common UI controls.
const char *target() {
    return destination(app.recipient);
}
void togglePhone();
bool checkRange(int id);
int repeaters();
int distanceMeters(int id);
void chatPanel() {
    auto &s = app;
    if (s.panel == 6) {
        const char *states[] = {"Bluetooth off", "Discoverable / 120s", "Pairing", "Waiting for MTU",
                                "Encrypted link"};
        text(8, 73, 2, s.phoneState == 4 ? mint : blue, states[s.phoneState]);
        text(8, 99, 1, white, fmt("MeshCore-%.15s   %d waiting", s.node, s.queuedPhone));
        if (s.phoneState == 2 && s.pairing[0])
            text(8, 128, 3, gold, fmt("PIN %.6s", s.pairing));
        else {
            text(8, 124, 1, muted, "Connect from the MeshCore phone app.");
            text(8, 142, 1, muted, "Only pair your phone. Home disconnects.");
            text(8, 161, 1, muted,
                 s.gpsTime     ? "UTC from GPS"
                 : s.phoneTime ? "UTC from phone"
                               : "Waiting for UTC or manual time");
        }
        row(Left, s.phoneState ? "Stop" : "Start", Diagnostic, "Network", Range, "Range");
    } else if (s.panel == 7) {
        text(8, 73, 2, blue, fmt("%d peers / %d repeaters", contacts(), repeaters()));
        text(8, 100, 1, white, fmt("Last RX  %d dBm    SNR %d dB", s.rssi, s.snr));
        text(8, 119, 1, white,
             s.lastHops >= 0 ? fmt("Last message   %d flood hops", s.lastHops)
                             : "No recent flood path");
        text(8, 141, 1, mint,
             fmt("Direct ACK %lu/%lu    RTT %lu ms", (unsigned long)s.directAck,
                 (unsigned long)s.directSent, (unsigned long)s.lastAckMs));
        text(8, 165, 1, muted,
             s.directPending ? "Waiting for direct acknowledgement"
                             : "RTT uses the last acknowledged direct message");
        row(Phone, "Phone", More, "Peers", Range, "Range");
    } else if (s.panel == 8) {
        int metres = distanceMeters(s.recipient);
        bool same = s.rangePeer == s.recipient;
        text(8, 73, 2, blue, "Peer range check");
        text(8, 98, 1, white, s.recipient < 2 ? "Choose a chat peer first" : fmt("To %.30s", target()));
        text(8, 117, 1, muted,
             metres < 0 ? "Need local fix and advertised peer GPS"
                        : fmt("Approx %d m to advertised location", metres));
        text(8, 137, 1, mint,
             fmt("ACK %lu/%lu   %lu%%", (unsigned long)(same ? s.rangeAck : 0),
                 (unsigned long)(same ? s.rangeSent : 0),
                 same && s.rangeSent ? (unsigned long)(100 * s.rangeAck / s.rangeSent) : 0ul));
        text(8, 162, 1, gold,
             s.directPending ? "Waiting for ACK" : "Send transmits one direct test message");
        row(More, "Peers", Extra, "Reset", Confirm, "Send");
    } else if (s.panel == 3) {
        text(9, 72, 1, blue, fmt("DESTINATION   %d / %d", s.cursor + 1, contacts() + 2));
        text(9, 91, 2, white, fmt("%.25s", destination(s.cursor)));
        text(9, 117, 1, muted,
             s.cursor < 2 ? "Open group / anyone can read" : peerInfo(s.cursor, false));
        if (s.cursor < 2)
            button(6, 143, 308, 41, Option, "My node & channel", blue);
        else {
            button(6, 143, 150, 41, Extra, "Reset path", blue);
            button(163, 143, 151, 41, Right, pinned(s.cursor, false) ? "Unsave" : "Save peer", gold);
        }
        row(Prev, "Prev", Next, "Next", Confirm, "Select");
    } else if (s.panel == 4) {
        text(9, 73, 1, muted, peerInfo(0, false));
        button(6, 92, 308, 43, Left, fmt("Name  %.15s", s.node));
        button(6, 142, 308, 43, Right, fmt("Channel  %.15s", s.hashtag), blue);
        button(6, 194, 308, 41, Middle, s.localAdvert ? "Advert  /  Zero hop" : "Advert  /  Flood",
               gold);
    } else if (s.panel == 5) {
        if (s.messages.count) {
            auto &l = s.messages.at(s.age);
            text(8, 73, 1, blue,
                 fmt("%d/%d   %.23s   %02u:%02u UTC", s.age + 1, s.messages.count, l.room,
                     unsigned(l.utc / 3600 % 24), unsigned(l.utc / 60 % 60)));
            for (int i = 0; i < 4 && i * 25 < int(strlen(l.s)); i++)
                text(8, 89 + i * 20, 2, white, fmt("%.25s", l.s + i * 25));
            text(8, 175, 1, muted,
                 l.rssi ? fmt("RX  %d dBm   %d dB SNR", l.rssi, l.snr) : "Local event");
        } else
            text(8, 117, 2, muted, "No messages yet");
        row(Prev, "Older", Next, "Newer", Confirm, "Latest");
    }
}
bool chatTap(int id) {
    auto &s = app;
    if (id == Phone) {
        s.panel = 6;
        return true;
    }
    if (id == Diagnostic) {
        s.panel = 7;
        return true;
    }
    if (id == Range) {
        s.panel = 8;
        return true;
    }
    if (s.panel >= 6) {
        if (id == More) {
            s.panel = 3;
            s.cursor = s.recipient;
        } else if (id == Left && s.panel == 6)
            togglePhone();
        else if (id == Extra && !s.directPending) {
            s.rangeSent = s.rangeAck = 0;
        } else if (id == Confirm) {
            if (!checkRange(s.recipient))
                notice("Check chat peer, UTC and radio");
            else
                notice("Range check queued");
        }
        return true;
    }
    if (s.panel == 3) {
        int count = contacts() + 2;
        if (id == Prev || id == Next)
            s.cursor = (s.cursor + count + (id == Next ? 1 : -1)) % count;
        if (id == Right && !pinned(s.cursor, true))
            notice("Save failed / max 8 peers");
        if (id == Extra)
            peerInfo(s.cursor, true);
        if (id == Option)
            s.panel = 4;
        if (id == Confirm) {
            if (s.draft[0] && s.recipient != s.cursor) {
                notice("Finish or clear current draft");
                return true;
            }
            s.recipient = s.cursor;
            s.panel = 0;
        }
        return true;
    }
    if (s.panel == 4) {
        if (id == Middle)
            s.localAdvert = !s.localAdvert;
        if ((id == Left || id == Right) && s.phoneState) {
            notice("Stop Bluetooth to edit profile");
            return true;
        }
        if (id == Right && s.draft[0] && s.recipient == 1) {
            notice("Finish current draft first");
            return true;
        }
        if (id == Left || id == Right) {
            s.editMode = id == Left ? 1 : 2;
            s.panel = 1;
            strcpy(s.edit, s.editMode == 2 ? "#" : "");
            digits = false;
            s.lower = s.editMode == 2;
        }
        return true;
    }
    if (s.panel == 5) {
        if ((id == Prev || id == Next) && s.messages.count)
            s.age = (s.age + s.messages.count + (id == Prev ? 1 : -1)) % s.messages.count;
        if (id == Confirm) {
            s.age = 0;
            s.panel = 0;
        }
        return true;
    }
    if (id == ProfileMenu) {
        s.panel = 4;
        return true;
    }
    if (id == More && !s.panel) {
        s.cursor = s.recipient;
        s.panel = 3;
        return true;
    }
    if (id == Left && !s.panel) {
        s.panel = 5;
        return true;
    }
    if (id == Case) {
        s.lower = !s.lower;
        digits = false;
        return true;
    }
    if (s.panel == 1 && s.editMode) {
        int n = strlen(s.edit), base = s.editMode == 2 ? 1 : 0;
        if (id == Option)
            digits = !digits;
        if (id == Less && n > base)
            s.edit[n - 1] = 0;
        if (id >= Key && id < Key + 30 && n < 15) {
            char ch = keyset()[id - Key];
            if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') ||
                ch == '-' || ch == '_') {
                if (base && ch >= 'A' && ch <= 'Z')
                    ch += 'a' - 'A';
                s.edit[n] = ch;
                s.edit[n + 1] = 0;
            }
        }
        if (id == Confirm && n > base) {
            bool saved = profileSave(base ? s.node : s.edit, base ? s.edit : s.hashtag);
            s.editMode = 0;
            s.panel = 4;
            notice(saved ? "Profile updated" : "Profile save failed");
        }
        return true;
    }
    return false;
}
