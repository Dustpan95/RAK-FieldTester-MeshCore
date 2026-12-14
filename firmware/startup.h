#pragma once
#include <stdint.h>
#include <string.h>

namespace field {
// The RUI event loop must run while waiting for an optional USB hold.
// A failed version check or a watchdog reset cannot be overridden by RUN.
class Startup {
  public:
    enum Stage { Waiting, Held, Watchdog, UnexpectedBoot, Starting, Active };
    static constexpr uint32_t window = 8000;

  private:
    Stage stage = Waiting;
    uint32_t since = 0;
    bool grace = false;

  public:
    void begin(uint32_t now, bool powered, bool dog, const char *version) {
        since = now;
        grace = powered;
        stage = strcmp(version, "RUI_BOOT_0.7_nRF52840") ? UnexpectedBoot : dog ? Watchdog : Waiting;
    }
    const char *status() const {
        static const char *const labels[] = {"WAIT",          "HELD",     "WATCHDOG",
                                             "BOOT_MISMATCH", "STARTING", "ACTIVE"};
        return labels[stage];
    }
    bool command(bool usb, const char *arg) {
        if (!usb || !arg)
            return false;
        if (!strcmp(arg, "?"))
            return true;
        if (stage != Waiting && stage != Held)
            return false;
        if (!strcmp(arg, "HOLD")) {
            stage = Held;
            return true;
        }
        if (!strcmp(arg, "RUN")) {
            stage = Waiting;
            grace = false;
            return true;
        }
        return false;
    }
    bool startOnce(uint32_t now) {
        if (stage != Waiting || (grace && now - since < window))
            return false;
        stage = Starting;
        return true;
    }
    void ready() {
        if (stage == Starting)
            stage = Active;
    }
    bool running() const { return stage == Active; }
};
} // namespace field
