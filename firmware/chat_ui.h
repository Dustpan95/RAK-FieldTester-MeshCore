// Included inside field after the common UI controls.
const char *target() {
    return destination(app.recipient);
}
void chatPanel() {
    auto &s = app;
    if (s.panel == 3) {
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
