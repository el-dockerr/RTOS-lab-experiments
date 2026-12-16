// Lab 7: FDIR (Fault Detection, Isolation and Recovery) as a state machine + watchdog
// Build: clang++ -std=c++20 -O2 -Wall fdir.cpp -o fdir
#include <cstdint>
#include <cstdio>

enum class Mode { Nominal, Degraded, Safe };
const char* name(Mode m) { return m == Mode::Nominal ? "NOMINAL" : m == Mode::Degraded ? "DEGRADED" : "SAFE"; }

// Limit monitoring with "persistence": only trigger after N consecutive violations.
// Prevents a single measurement outlier from sending the whole satellite into safe mode.
struct LimitMonitor {
    double low, high; int persistence; int count = 0;
    bool check(double v) {
        if (v < low || v > high) { if (++count >= persistence) return true; }
        else count = 0;
        return false;
    }
};

// Software watchdog: must be "fed" regularly, otherwise reset.
struct Watchdog {
    int timeoutTicks; int remaining;
    void kick() { remaining = timeoutTicks; }
    bool tick() { return --remaining <= 0; }   // true = expired
};

struct Persistent { int bootCount = 0; };      // survives a reset (e.g. in protected RAM/FRAM)

int main() {
    Persistent nv;
    for (int boot = 0; boot < 5; ++boot) {
        ++nv.bootCount;
        Mode mode = nv.bootCount > 3 ? Mode::Safe : Mode::Nominal;   // too many resets -> straight to safe mode
        std::printf("\n=== Boot #%d, starting in %s ===\n", nv.bootCount, name(mode));
        LimitMonitor battery{6.4, 8.4, 3};
        Watchdog wd{5, 5};
        bool reset = false;

        for (int t = 0; t < 30 && !reset; ++t) {
            // --- Simulated environment ---
            double vbat = 7.6;
            if (boot == 0 && t >= 8 && t <= 9) vbat = 6.1;   // short dip: only 2 ticks -> no alarm
            if (boot == 0 && t >= 15) vbat = 6.0;            // real fault: permanently too low
            const bool softwareHangs = (boot >= 1 && t >= 12 && mode != Mode::Safe); // hangs from t=12

            // --- Main loop of the on-board software ---
            if (!softwareHangs) {
                if (battery.check(vbat) && mode == Mode::Nominal) {
                    mode = Mode::Degraded;
                    std::printf("t=%2d  EVENT: battery %.1f V below limit (3x in a row) -> %s, payload off\n", t, vbat, name(mode));
                }
                wd.kick();
            }
            if (wd.tick()) {   // the hung software no longer feeds the watchdog
                std::printf("t=%2d  WATCHDOG expired -> hardware reset\n", t);
                reset = true;
            }
        }
        if (!reset) { std::printf("End of run in mode %s\n", name(mode)); if (boot == 0) continue; else break; }
    }
    return 0;
}
