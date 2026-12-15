// Included inside field after the common UI controls.
Inspector inspector;
uint32_t uptime();
void exportActivity();
const char *activityHeader = "id,label,type,uptime_ms,khz,sf,rssi,snr,fcnt16,port";
const char *activityRow(const Activity &h, const Observation &v) {
    static char line[128];
    snprintf(line, sizeof line, "%s,%s,%s,%lu,%lu,%d,%d,%d,%d,%d", h.id, h.label,
             h.join ? "join" : "data", (unsigned long)v.ms, (unsigned long)v.khz, v.sf, v.db, v.snr,
             h.join ? -1 : int(v.counter), v.port);
    return line;
}
void monitorScreen() {
    auto &s = app;
    auto &r = s.radio;
    auto &d = inspector;
    const Frame &f = d.frame;
    if (s.panel == 4 || s.panel == 5) {
        const Activity &h = s.book.nodes[s.book.selected];
        auto &v = h.recent.at(0);
        uint32_t now = uptime();
        if (s.panel == 5) {
            const auto &e = h.recent.at(s.eventAge);
            text(8, 71, 1, blue,
                 fmt("%.16s  RX %d/%d   %lus ago", h.id, s.eventAge + 1, h.recent.count,
                     (unsigned long)(now - e.ms) / 1000));
            text(8, 88, 1, white,
                 fmt("%lukHz SF%d   %d dBm    %d dB", (unsigned long)e.khz, e.sf, e.db, e.snr));
            text(8, 104, 1, white,
                 h.join ? "Join request / result unknown"
                        : fmt("FCnt %u   Port %d   Resets? %lu", unsigned(e.counter), e.port,
                              (unsigned long)h.discontinuities));
            text(8, 121, 1, muted,
                 h.interval && h.expected
                     ? fmt("Last interval %lus   Due in %lus", (unsigned long)h.interval / 1000,
                           (unsigned long)h.dueIn(now))
                 : h.interval ? fmt("Last interval %lus / watch off", (unsigned long)h.interval / 1000)
                              : "Waiting for another sample");
            button(6, 144, 150, 42, More, "Label", blue);
            button(163, 144, 151, 42, Extra,
                   h.expected ? fmt("Every %us", unsigned(h.expected)) : "Watch off", gold);
            row(Prev, "Older", Next, "Newer", Right, "CSV");
            return;
        }
        const char *state[] = {"HEARD", "ACTIVE", "OVERDUE", "SILENT"};
        int st = r.fault ? 0 : h.status(now);
        text(8, 71, 1, blue,
             fmt("RECENT IDs %d/%d   %s   %.15s", s.book.selected + 1, s.book.used,
                 h.join ? "DevEUI" : "DevAddr", h.label));
        text(8, 87, 2, white, h.id);
        text(225, 91, 1, st > 1 ? gold : mint, r.fault ? "PAUSED" : state[st]);
        text(8, 109, 1, white,
             fmt("%lu RX   %lus ago    %d dBm    %d dB", (unsigned long)h.count,
                 (unsigned long)(now - v.ms) / 1000, v.db, v.snr));
        text(8, 126, 1, muted,
             h.join ? "Join requests / gateway result unknown"
                    : fmt("FCnt %u   Gaps? %lu   Repeats %lu", unsigned(v.counter),
                          (unsigned long)h.gaps, (unsigned long)h.repeats));
        button(6, 146, 308, 42, Option, "Activity & alerts", blue);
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
        int alerts = r.fault ? 0 : s.book.alarms(uptime());
        button(215, 153, 99, 36, Records, alerts ? fmt("Late %d", alerts) : "Devices",
               alerts ? gold : white);
        row(Left, "History", Middle, r.locked ? "Resume" : "Lock", Right,
            s.filter[0] ? "Clear" : "Filter");
    }
}
void monitorTap(int id) {
    auto &s = app;
    auto &r = s.radio;
    auto &d = inspector;
    if (s.panel == 6) {
        size_t n = strlen(s.edit);
        if (id == Option)
            digits = !digits;
        if (id == Case) {
            s.lower = !s.lower;
            digits = false;
        }
        if (id == Less && n)
            s.edit[n - 1] = 0;
        if (id >= Key && id < Key + 30 && n < 15) {
            char ch = keyset()[id - Key];
            if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') ||
                ch == '_' || (ch == '-' && n)) {
                s.edit[n] = ch;
                s.edit[n + 1] = 0;
            }
        }
        if (id == Confirm) {
            strcpy(s.book.nodes[s.book.selected].label, s.edit);
            s.editMode = 0;
            s.panel = 5;
        }
        return;
    }
    if (s.panel == 5) {
        Activity &h = s.book.nodes[s.book.selected];
        if (id == Prev || id == Next)
            s.eventAge = (s.eventAge + h.recent.count + (id == Prev ? 1 : -1)) % h.recent.count;
        if (id == Extra) {
            const uint16_t rates[] = {0, 10, 30, 60, 120, 300, 600, 900, 1800, 3600};
            int i = 0;
            while (i < 9 && rates[i] != h.expected)
                i++;
            h.expected = rates[(i + 1) % 10];
        }
        if (id == More) {
            s.edit[0] = 0;
            s.editMode = 3;
            digits = s.lower = false;
            s.panel = 6;
        }
        if (id == Right)
            exportActivity();
        return;
    }
    if (s.panel == 4) {
        int &index = s.book.selected;
        if (id == Prev || id == Next)
            index = (index + s.book.used + (id == Next ? 1 : -1)) % s.book.used;
        if (id == Option) {
            s.eventAge = 0;
            s.panel = 5;
        }
        if (id == Confirm) {
            s.filterTo(s.book.nodes[index].id);
            index = -1;
            s.panel = 0;
        }
        return;
    }
    if (id == Records) {
        if (!s.book.used) {
            notice("No devices heard yet");
            return;
        }
        s.book.selected = s.book.newest();
        s.panel = 4;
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
