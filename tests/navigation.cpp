#include "navigation.h"
#include <cassert>
using namespace field;
struct Receiver {
    bool automatic = false, implicit = false, fresh = true, valid = true, position = false;
    void setAutoPVT(bool enable, bool update) {
        automatic = enable;
        implicit = update;
    }
    bool getPVT(int timeout) {
        assert(timeout >= 100);
        return fresh && (!automatic || implicit);
    }
    bool getDateValid(int) { return valid; }
    bool getTimeValid(int) { return valid; }
    int getYear(int) { return 2024; }
    int getMonth(int) { return 2; }
    int getDay(int) { return 29; }
    int getHour(int) { return 0; }
    int getMinute(int) { return 0; }
    int getSecond(int) { return 7; }
    bool getGnssFixOk(int) { return position; }
    int32_t getLatitude(int) { return 120000000; }
    int32_t getLongitude(int) { return -1230000000; }
};
int main() {
    assert(enteredUtc("202402290000") == 1709164800);
    assert(enteredUtc("209912312359") == 4102444740u);
    assert(!enteredUtc("202502290000"));
    assert(!enteredUtc("202404310000"));
    assert(!enteredUtc("202500011240"));
    assert(!enteredUtc("202501012400"));
    assert(!enteredUtc("202501012360"));
    assert(!enteredUtc("20250101123"));
    assert(!enteredUtc("20250101123x"));
    assert(!utcSeconds(2019, 2, 3, 4, 5, 6));
    assert(!utcSeconds(2100, 1, 1, 0, 0, 0));
    Receiver gps;
    Fix fix;
    uint32_t last = 0;
    gps.setAutoPVT(true, false);
    assert(!readNavigation(gps, fix, 500, last));
    enableNavigation(gps);
    assert(gps.automatic && gps.implicit);
    assert(readNavigation(gps, fix, 1000, last) == 1709164807 && !fix.ok);
    gps.valid = false;
    gps.position = true;
    assert(!readNavigation(gps, fix, 1500, last));
    assert(fix.ok && fix.lon == -1230000000 && last == 1500);
    gps.fresh = false;
    assert(!readNavigation(gps, fix, 2000, last) && fix.ok);
    assert(!readNavigation(gps, fix, 7000, last) && !fix.ok && !fix.lat && !fix.lon);
    gps.automatic = false;
    gps.fresh = gps.valid = true;
    assert(readNavigation(gps, fix, 7500, last) == 1709164807 && fix.ok);
    puts("UTC calendar, automatic and polled PVT, independent time and position, stale fix passed");
}
