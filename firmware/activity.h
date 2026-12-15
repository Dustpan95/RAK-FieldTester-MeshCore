#pragma once
// Included after Frame and Ring. Metadata only. Keep activity independent of
// the packet filter and never infer the gateway's state from an RF observation.
struct Observation {
    uint32_t ms, khz;
    uint16_t counter;
    int16_t db;
    int8_t snr, sf;
    int16_t port;
};
struct Activity {
    char id[17]{}, label[16]{};
    Ring<Observation, 6> recent;
    uint32_t count = 0, gaps = 0, repeats = 0, discontinuities = 0, interval = 0, order = 0;
    uint16_t expected = 0;
    int best = -151;
    bool join = false;
    uint32_t since = 0;
    void record(const Frame &f, uint32_t serial) {
        if (count) {
            auto &last = recent.at(0);
            interval = f.ms - last.ms;
            if (f.type) {
                uint16_t delta = uint16_t(f.counter - last.counter);
                if (!delta)
                    ++repeats;
                else if (delta >= 32768)
                    ++discontinuities;
                else
                    gaps += delta - 1;
            }
        }
        join = !f.type;
        if (!count)
            strcpy(id, f.id);
        order = serial;
        since = f.ms;
        if (best < f.rssi)
            best = f.rssi;
        recent.push(
            {f.ms, f.khz, f.counter, int16_t(f.rssi), int8_t(f.snr), int8_t(f.sf), int16_t(f.port)});
        count++;
    }
    int status(uint32_t now) const {
        if (!expected)
            return 0;
        uint32_t elapsed = now - since;
        return elapsed >= 3000u * expected ? 3 : elapsed >= 1500u * expected ? 2 : 1;
    }
    uint32_t dueIn(uint32_t now) const {
        uint32_t elapsed = now - since;
        return elapsed >= expected * 1000u ? 0 : (expected * 1000u - elapsed + 999) / 1000;
    }
};
struct ActivityBook {
    Activity nodes[24];
    int used = 0, selected = -1;
    uint32_t serial = 0, skipped = 0;
    void receive(const Frame &f) {
        int oldest = -1;
        for (int i = 0; i < used; i++) {
            auto &h = nodes[i];
            if (!strcmp(f.id, h.id)) {
                h.record(f, ++serial);
                return;
            }
            if (!h.expected && !h.label[0] && i != selected &&
                (oldest < 0 || serial - h.order > serial - nodes[oldest].order))
                oldest = i;
        }
        if (used < 24)
            oldest = used++;
        if (oldest < 0) {
            ++skipped;
            return;
        }
        nodes[oldest] = Activity{};
        nodes[oldest].record(f, ++serial);
    }
    int newest() const {
        int idx = 0;
        for (int i = 1; i < used; i++)
            if (serial - nodes[i].order < serial - nodes[idx].order)
                idx = i;
        return idx;
    }
    int alarms(uint32_t now) const {
        int n = 0;
        for (int i = 0; i < used; i++)
            if (nodes[i].status(now) > 1)
                n++;
        return n;
    }
    void resume(uint32_t now) {
        selected = -1;
        for (int i = 0; i < used; i++)
            nodes[i].since = now;
    }
};
