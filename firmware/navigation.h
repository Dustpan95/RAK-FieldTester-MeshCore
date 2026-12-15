#pragma once
#include "core.h"

namespace field {
// UTC only. Restrict the calendar before indexing or doing 32-bit arithmetic.
inline uint32_t utcSeconds(unsigned year, unsigned month, unsigned day, unsigned hour, unsigned minute,
                           unsigned second) {
    if (year < 2024 || year > 2099 || month < 1 || month > 12 || hour > 23 || minute > 59 ||
        second > 59)
        return 0;
    const unsigned lengths[] = {31, year % 4 == 0 ? 29u : 28u, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (!day || day > lengths[month - 1])
        return 0;
    unsigned days = (year - 1970) * 365 + (year - 1969) / 4 + day - 1;
    for (unsigned i = 1; i < month; ++i)
        days += lengths[i - 1];
    return days * 86400u + hour * 3600u + minute * 60u + second;
}
inline uint32_t enteredUtc(const char *digits) {
    if (strlen(digits) != 12)
        return 0;
    unsigned pairs[6]{};
    for (int i = 0; i < 12; ++i) {
        if (digits[i] < '0' || digits[i] > '9')
            return 0;
        pairs[i / 2] = pairs[i / 2] * 10 + (digits[i] - '0');
    }
    return utcSeconds(pairs[0] * 100 + pairs[1], pairs[2], pairs[3], pairs[4], pairs[5], 0);
}

template <class Receiver> void enableNavigation(Receiver &gps) {
    // SparkFun 2.2.27 requires implicit updates for getPVT() to read auto reports.
    // If enabling fails the library stays in explicit poll mode.
    gps.setAutoPVT(true, true);
}
template <class Receiver>
uint32_t readNavigation(Receiver &gps, Fix &fix, uint32_t now, uint32_t &lastFix) {
    uint32_t utc = 0;
    // The wait applies only to explicit polling. Auto mode reads buffered data.
    if (gps.getPVT(150)) {
        if (gps.getDateValid(0) && gps.getTimeValid(0))
            utc = utcSeconds(gps.getYear(0), gps.getMonth(0), gps.getDay(0), gps.getHour(0),
                             gps.getMinute(0), gps.getSecond(0));
        fix.ok = gps.getGnssFixOk(0);
        if (fix.ok) {
            fix.lat = gps.getLatitude(0);
            fix.lon = gps.getLongitude(0);
            lastFix = now;
        }
    }
    if (!fix.ok || now - lastFix > 5000)
        fix = Fix{};
    return utc;
}
} // namespace field
