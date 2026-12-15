// Included inside field after the common UI controls.
Inspector inspector;
struct Heard {
    char id[17]{};
    int count = 0, best = -151;
    uint32_t ms = 0, khz = 0;
    int sf = 0;
};
Heard heard[32];
int nHeard = 0;
void summarize(const State &s) {
    nHeard = 0;
    for (int i = 0; i < s.frames.count; i++) {
        const auto &f = s.frames.at(i);
        int j = 0;
        while (j < nHeard && strcmp(heard[j].id, f.id))
            j++;
        if (j == nHeard) {
            heard[j] = Heard{};
            strcpy(heard[j].id, f.id);
            heard[j].ms = f.ms;
            heard[j].khz = f.khz;
            heard[j].sf = f.sf;
            nHeard++;
        }
        heard[j].count++;
        if (heard[j].best < f.rssi)
            heard[j].best = f.rssi;
    }
}
void monitorScreen() {
    auto &s = app;
    auto &r = s.radio;
    auto &d = inspector;
    const Frame &f = d.frame;
    if (s.panel == 4) {
        const auto &h = heard[s.cursor];
        text(8, 72, 1, blue,
             fmt("RECENT IDs   %d / %d    %s", s.cursor + 1, nHeard,
                 strlen(h.id) == 16 ? "DevEUI" : "DevAddr"));
        text(8, 91, 2, white, h.id);
        text(8, 118, 1, mint,
             fmt("%d heard   Peak %d dBm    Last %lus", h.count, h.best, (unsigned long)h.ms / 1000));
        text(8, 139, 1, muted, fmt("Last RX   %lukHz   SF%d", (unsigned long)h.khz, h.sf));
        text(8, 163, 1, muted, "Snapshot of recent frames / unverified IDs");
        row(Prev, "Prev", Next, "Next", Confirm, "Filter");
    } else if (s.panel == 1) {
        text(9, 75, 1, muted,
             fmt("US915 SB%d    CH %d    %s", r.cfg.bank,
                 r.bin == 32 ? 63 + r.cfg.bank : (r.cfg.bank - 1) * 8 + r.bin % 8,
                 r.locked ? "LOCKED" : "HOPPING"));
        button(6, 93, 150, 41, Prev, "- Channel");
        button(163, 93, 151, 41, Next, "+ Channel");
        button(6, 143, 150, 41, More,
               r.bin == 32 ? "DR4 wide" : fmt("DR%d / SF%d", r.bin / 8, r.tune().sf), blue);
        button(163, 143, 151, 41, Extra, fmt("%d ms", r.dwellMs), blue);
        row(Left, "Hop", Middle, "Lock", Right, "Last RX");
    } else if (s.panel == 2) {
        text(8, 71, 1, blue,
             fmt("%s %s   %d B   %d dBm", f.type ? "ADDR" : "DEV", f.id, f.length, f.rssi));
        if (!f.type) {
            text(8, 93, 2, white, "Join request");
            text(8, 123, 1, white, fmt("JoinEUI   %s", f.join));
            text(8, 147, 1, muted, "No application data in join requests.");
            row(Prev, "Older", Middle, "Tune RX", Next, "Newer");
            return;
        }
        text(8, 87, 1, white,
             fmt("FCnt16 %u   Port %d   %u B   %s", unsigned(f.counter), f.port, unsigned(f.size),
                 f.type == 4 ? "Confirmed" : "Unconfirmed"));
        if (d.valid && f.port == 10 && f.size == 11 && d.plain[2] <= 1) {
            text(8, 101, 1, mint,
                 fmt("Field format?  Seq %u   GPS %s", unsigned((d.plain[0] << 8) | d.plain[1]),
                     d.plain[2] ? "yes" : "no"));
        } else
            text(8, 101, 1, d.valid ? mint : gold,
                 d.valid                ? "Network MIC OK / using AppSKey"
                 : !f.size              ? "No payload"
                 : !f.port              ? "MAC commands / encrypted"
                 : d.session.matches(f) ? "MIC failed or unsupported / encrypted"
                                        : "Encrypted / tap Keys for owned device");
        for (int j = 0; j < 4; j++) {
            int k = d.page * 48 + j * 12;
            if (k >= f.size)
                break;
            char hex[37]{}, ascii[13]{};
            for (int i = 0; i < 12 && k + i < f.size; i++) {
                uint8_t b = d.valid ? d.plain[k + i] : f.raw[f.start + k + i];
                snprintf(hex + i * 3, 4, "%02X ", unsigned(b));
                ascii[i] = d.valid && b >= 32 && b < 127 ? char(b) : '.';
            }
            text(8, 117 + j * 13, 1, white, hex);
            if (d.valid)
                text(230, 117 + j * 13, 1, mint, ascii);
        }
        text(8, 174, 1, muted,
             fmt("%lukHz   SF%d   %lus   Page %d/%d", (unsigned long)f.khz, f.sf,
                 (unsigned long)f.ms / 1000, d.page + 1, f.size ? (f.size + 47) / 48 : 1));
        row(Left, "Page", Middle, "Tune RX", Right, d.session.address[0] ? "Forget" : "Keys");
    } else if (s.panel == 3) {
        int n = strlen(d.input);
        text(8, 66, 1, gold,
             fmt("1.0.x  %s    %d/%d    RAM only",
                 n < 32   ? "NwkSKey"
                 : n < 64 ? "AppSKey"
                          : "FCnt high",
                 n < 32   ? n
                 : n < 64 ? n - 32
                          : n - 64,
                 n < 64 ? 32 : 4));
        for (int i = 0; i < 16; i++)
            button(6 + 39 * (i % 8), 81 + 54 * (i / 8), 35, 49, Key + i, fmt("%X", i));
        row(Less, "Del", Extra, "0000", Confirm, "Read");
    } else {
        text(8, 71, 1, blue,
             fmt("%lu RX  %lu JOIN  SB%d  %s  %.16s", (unsigned long)s.packets, (unsigned long)s.joins,
                 r.cfg.bank, r.locked ? "LOCK" : "HOP", s.filter[0] ? s.filter : "ALL"));
        if (s.frames.count) {
            const Frame &p = s.frames.at(s.age);
            text(8, 88, 2, white, fmt("%s %s", p.type ? "ADDR" : "DEV", p.id));
            text(8, 108, 1, muted,
                 p.type ? fmt("FCnt16 %u   Port %d   %u B   %s", unsigned(p.counter), p.port,
                              unsigned(p.size), p.type == 4 ? "Confirmed" : "Unconfirmed")
                        : fmt("JoinEUI  %s", p.join));
            text(8, 123, 1, white,
                 fmt("%lus   %lukHz   SF%d / %d   #%d", (unsigned long)p.ms / 1000,
                     (unsigned long)p.khz, p.sf, p.bw, s.age + 1));
            int seen = 0;
            for (int i = 0; i < s.frames.count; i++)
                seen += !strcmp(s.frames.at(i).id, p.id);
            text(8, 138, 1, strength(p.rssi),
                 fmt("%d dBm    %d dB    Seen %dx in history", p.rssi, p.snr, seen));
        } else
            text(8, 107, 2, muted, "Listening...");
        button(6, 153, 99, 36, Option, "Tune", blue);
        button(110, 153, 100, 36, Extra, "Inspect", blue);
        button(215, 153, 99, 36, Records, "Devices");
        row(Left, "History", Middle, r.locked ? "Resume" : "Lock", Right,
            s.filter[0] ? "Clear" : "Filter");
    }
}
void monitorTap(int id) {
    auto &s = app;
    auto &r = s.radio;
    auto &d = inspector;
    if (s.panel == 4) {
        if (id == Prev || id == Next)
            s.cursor = (s.cursor + nHeard + (id == Next ? 1 : -1)) % nHeard;
        if (id == Confirm) {
            s.filterTo(heard[s.cursor].id);
            s.panel = 0;
        }
        return;
    }
    if (id == Records) {
        summarize(s);
        if (nHeard) {
            s.cursor = 0;
            s.panel = 4;
        } else
            notice("No devices heard yet");
        return;
    }
    if (s.panel == 3) {
        int n = strlen(d.input);
        if (id >= Key && id < Key + 16 && n < 68)
            d.input[n] = "0123456789ABCDEF"[id - Key];
        if (id == Less && n)
            d.input[n - 1] = 0;
        if (id == Extra && n == 64)
            strcpy(d.input + 64, "0000");
        if (id == Confirm) {
            if (n == 68) {
                d.commit();
                s.panel = 2;
            } else
                notice("32 + 32 hex, then FCnt high (4)");
        }
        return;
    }
    if (s.panel == 2) {
        if (id == Left && d.frame.size)
            d.page = (d.page + 1) % ((d.frame.size + 47) / 48);
        if (id == Right) {
            if (d.session.address[0]) {
                d.session.clear();
                d.load(d.frame);
                notice("Session cleared");
            } else if (d.frame.port < 1 || d.frame.port > 223 || !d.frame.size)
                notice("No supported application payload");
#ifdef __wasm__
            else
                notice("Demo / never enter real keys");
#else
            else
                s.panel = 3;
#endif
        }
        if ((id == Prev || id == Next) && s.frames.count) {
            s.age = (s.age + s.frames.count + (id == Prev ? 1 : -1)) % s.frames.count;
            d.load(s.frames.at(s.age));
        }
        if (id == Middle) {
            if (d.frame.slot >= 33 || d.frame.slot < 0)
                return;
            r.bin = d.frame.slot;
            if (r.tune().khz != d.frame.khz) {
                r.bin = 0;
                retune();
                notice("Select original SB in Settings");
                return;
            }
            r.locked = true;
            retune();
            s.panel = 0;
            d.close();
        }
        return;
    }
    if (s.panel == 1) {
        if (id == Extra) {
            r.dwellMs = r.dwellMs == 1800   ? 500
                        : r.dwellMs == 500  ? 1000
                        : r.dwellMs == 1000 ? 3000
                                            : 1800;
            return;
        }
        if (id == Right) {
            if (!s.frames.count) {
                notice("No frames yet");
                return;
            }
            d.load(s.frames.at(0));
            s.panel = 2;
            monitorTap(Middle);
            return;
        }
        r.locked = id != Left;
        if (id == Left || id == Middle) {
            s.panel = 0;
            return;
        }
        if (id == More)
            r.bin = r.bin == 32 ? 0 : r.bin >= 24 ? 32 : r.bin + 8;
        if (id == Prev || id == Next)
            r.bin = r.bin == 32 ? 0 : r.bin / 8 * 8 + (r.bin + 8 + (id == Prev ? -1 : 1)) % 8;
        retune();
        return;
    }
    if (id == Option) {
        s.panel = 1;
        r.locked = true;
    }
    if (id == Extra) {
        if (!s.frames.count) {
            notice("Waiting for first frame");
            return;
        }
        d.load(s.frames.at(s.age));
        s.panel = 2;
    }
    if (id == Middle)
        r.locked = !r.locked;
    if ((id == Left || id == Next) && s.frames.count)
        s.age = (s.age + s.frames.count + (id == Left ? 1 : -1)) % s.frames.count;
    if (id == Right) {
        if (*s.filter)
            s.filter[0] = 0;
        else if (s.frames.count)
            s.filterTo(s.frames.at(s.age).id);
        s.age = 0;
    }
}
