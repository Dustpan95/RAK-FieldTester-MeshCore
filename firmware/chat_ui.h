// Included inside field after the common UI controls.
const char *target() {
    return destination(app.recipient);
}
void togglePhone();
bool restoreGroup(int idx);
bool checkRange(int id);
int repeaters();
int distanceMeters(int id);
void chatPanel() {
    auto &s = app;
    if (s.panel == 13) {
        text(8, 79, 2, gold, "Restore open channel?");
        text(8, 115, 1, white, "This replaces the app channel and key.");
        text(8, 136, 1, muted, "Back up the channel first.");
        button(6, 187, 308, 46, Confirm, s.cursor ? "Restore hashtag" : "Restore Public", gold);
    } else if (s.panel == 9) {
        text(8, 73, 2, gold, "Identity access");
        text(8, 104, 1, white, "Allow one action from this connected phone.");
        text(8, 127, 1, muted, "Import replaces your MeshCore identity.");
        text(8, 145, 1, muted, "Reset clears MeshCore data and identity.");
        text(8, 167, 1, gold, "Only use with a phone you trust.");
        row(Left, "Export", Middle, "Import", Right, "Reset");
    } else if (s.panel >= 10) {
        text(8, 75, 2, gold,
             s.panel == 10   ? "Export private key?"
             : s.panel == 11 ? "Replace identity?"
                             : "Erase MeshCore data?");
        text(8, 110, 1, white,
             s.panel == 10 ? "Phone can impersonate this identity."
                           : "This cannot be undone. Back up first.");
        text(8, 136, 1, muted, "After approval, request it in the app.");
        button(6, 187, 308, 47, Confirm, "Allow once / 60 seconds", gold);
    } else if (s.panel == 6) {
        const char *states[] = {"Bluetooth off", "Discoverable / 120s", "Pairing", "Waiting for MTU",
                                "Encrypted link"};
#ifdef FIELD_SIMULATOR
        states[4] = "Demo link / no BLE";
#endif
        text(8, 73, 2, s.phoneState == 4 ? mint : blue, states[s.phoneState]);
        text(8, 99, 1, white, fmt("MeshCore-%.15s   %d waiting", s.node, s.queuedPhone));
        if (s.phoneState == 2 && s.pairing[0])
            text(8, 128, 3, gold, fmt("PIN %.6s", s.pairing));
#ifdef FIELD_SIMULATOR
        else if (s.phoneState == 1)
            button(6, 132, 308, 46, Security, "Simulate connected phone", blue);
#endif
        else if (s.phoneState == 4) {
            text(8, 120, 1, s.keyAction ? gold : muted,
                 s.keyAction   ? "One action armed / Stop cancels"
                 : s.gpsTime   ? "GPS time"
                 : s.phoneTime ? "Phone time"
                               : "Encrypted / device controls enabled");
            button(6, 141, 308, 44, Security, s.keyAction ? "Cancel approval" : "Identity access",
                   gold);
        } else {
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
             s.cursor < 2 ? (s.customChannel[s.cursor] ? "App channel / verify key in app"
                                                       : "Open group / anyone can read")
                          : peerInfo(s.cursor, false));
        if (s.cursor < 2 && s.customChannel[s.cursor]) {
            button(6, 143, 150, 41, Option, "Profile", blue);
            button(163, 143, 151, 41, Extra, "Restore", gold);
        } else if (s.cursor < 2)
            button(6, 143, 308, 41, Option, "My node & channel", blue);
        else {
            button(6, 143, 150, 41, Extra, "Reset path", blue);
            button(163, 143, 151, 41, Right, pinned(s.cursor, false) ? "Unsave" : "Save peer", gold);
        }
        row(Prev, "Prev", Next, "Next", Confirm, "Select");
    } else if (s.panel == 4) {
        text(9, 73, 1, muted, peerInfo(0, false));
        button(6, 92, 308, 43, Left, fmt("Name  %.15s", s.node));
        button(6, 142, 308, 43, Right,
               s.customChannel[1] ? "Replace app channel" : fmt("Channel  %.15s", s.hashtag), blue);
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
    if (s.panel == 13) {
        if (id == Confirm) {
            bool ok = restoreGroup(s.cursor);
            s.panel = 3;
            notice(ok ? "Channel restored" : "Restore failed");
        }
        return true;
    }
    if (s.panel >= 9) {
        if (s.phoneState != 4) {
            s.panel = 6;
            return true;
        }
        if (s.panel == 9 && (id == Left || id == Middle || id == Right))
            s.panel = id == Left ? 10 : id == Middle ? 11 : 12;
        else if (s.panel >= 10 && id == Confirm) {
            s.keyAction = s.panel == 10 ? 23 : s.panel == 11 ? 24 : 51;
            s.keyUntil = uptime() + 60000;
            s.panel = 6;
        }
        return true;
    }
#ifdef FIELD_SIMULATOR
    if (id == Security && s.phoneState == 1) {
        s.phoneState = 4;
        return true;
    }
#endif
    if (id == Security && s.phoneState == 4) {
        if (s.keyAction)
            s.keyAction = 0;
        else
            s.panel = 9;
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
        if (id == Extra && s.cursor < 2) {
            if (s.phoneState || s.draft[0])
                notice("Stop BLE and finish draft");
            else
                s.panel = 13;
        } else if (id == Extra)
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
