// make_watch <probe Logs dir> <app folder> [--end UTC] [--checkin] [--days N] [--no-restarts]
//
// A pretend watch for X Energy's simulator: Jon's probe week moved by whole days to end at
// --end (default now), run through the app's own Tracker and Recorder, a minute at a time, as
// the service runs them (a flush and a state save every five minutes), into <app folder>/Data/:
// minutes.bin, state.bin, nights.csv, days.csv, events.csv. The simulator then opens on his
// real week. An --end inside the week cuts it there instead (a morning, for the screens: the
// simulator is then run at that time with faketime). --days keeps only the last N days (a new
// wearer: --days 2 shows Learning).
// --checkin adds a check-in on the last morning. The probe's Off and Heart-only nights had no
// movement, so nothing could charge Energy: as the replay does, Energy restarts at 50 at 08:00
// after them (--no-restarts: as the app would, with no such nights). Host only (NOTES "SL2").

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <memory>
#include <string>

#include "HostDataIo.hpp"
#include "Replay.hpp"
#include "Tracker.hpp"

using namespace XEnergy;

int main(int argc, char** argv)
{
    if (argc < 3) {
        std::fprintf(stderr, "usage: make_watch <probe Logs dir> <app folder> [--end UTC] [--checkin] [--days N] "
                             "[--no-restarts]\n");
        return 2;
    }
    uint32_t end = static_cast<uint32_t>(std::time(nullptr));
    bool checkin = false;
    bool restarts = true;
    int keepDays = 0;
    for (int i = 3; i < argc; ++i) {
        if (std::strcmp(argv[i], "--end") == 0 && i + 1 < argc) {
            end = static_cast<uint32_t>(std::strtoul(argv[++i], nullptr, 10));
        } else if (std::strcmp(argv[i], "--checkin") == 0) {
            checkin = true;
        } else if (std::strcmp(argv[i], "--no-restarts") == 0) {
            restarts = false;
        } else if (std::strcmp(argv[i], "--days") == 0 && i + 1 < argc) {
            keepDays = std::atoi(argv[++i]);
        }
    }
    XEnergyReplay::Loaded week = XEnergyReplay::loadProbeLogs(argv[1]);
    if (week.minutes.empty()) {
        std::fprintf(stderr, "no min_*.csv rows in %s\n", argv[1]);
        return 1;
    }
    // Whole days, so each minute keeps its time of day; the last minute at or before --end.
    const uint32_t last = week.minutes.back().utc;
    int32_t shift = end > last ? static_cast<int32_t>((end - last) / 86400u) : 0;
    const uint32_t cut = end < last ? end : UINT32_MAX;   // inside the week: stop there
    const int32_t firstKept = keepDays > 0 ? week.minutes.back().day - keepDays + 1 : INT32_MIN;
    XEnergyHost::DirDataIo io(argv[2]);
    Recorder rec(io);
    if (!rec.openRing()) {
        std::fprintf(stderr, "cannot write %s/Data/minutes.bin\n", argv[2]);
        return 1;
    }
    TrackerState fresh;
    AppExtras extras;
    if (rec.loadState(fresh, extras) == StateLoad::Ok) {
        std::fprintf(stderr, "%s/Data/state.bin is there already: start from an empty folder\n", argv[2]);
        return 1;
    }
    for (int k = 0; k < 5; ++k) {
        extras.zones[k] = static_cast<uint8_t>((week.maxHr * (50 + 10 * k) + 50) / 100);
    }
    auto storage = std::make_unique<TrackerStorage<1440>>();
    Tracker tracker(storage->span(), &rec);
    tracker.setZones(extras.zones);
    extras.starts = 1;
    if (restarts) {
        const XEnergyReplay::Result r = XEnergyReplay::run(week);
        for (const XEnergyReplay::NightOut& night : r.nights) {
            if (!night.motion && night.day + 1 >= firstKept) {
                tracker.pinEnergy(night.day + 1 + shift, 8 * 60, r.constants.start);
            }
        }
    }
    size_t n = 0;
    uint32_t lastKept = 0;
    for (Minute m : week.minutes) {
        if (m.day < firstKept) {
            continue;
        }
        if (m.utc > cut) {
            break;
        }
        m.utc += static_cast<uint32_t>(shift) * 86400u;
        m.day += shift;
        if (extras.firstUtc == 0) {
            extras.firstUtc = m.utc;
            rec.event(m.utc, "start", 0, 0);
        }
        const size_t nights = rec.history().nights();
        if (!tracker.add(m)) {
            continue;
        }
        rec.minuteAdded(m);
        lastKept = m.utc;
        if (++n % 5 == 0 || rec.history().nights() != nights) {
            rec.flush();
            rec.saveState(tracker.state(), extras);
        }
    }
    if (checkin) {
        const Minute& m = tracker.minute(tracker.count() - 1);
        CheckIn c;
        c.utc = m.utc - (m.minuteOfDay > 8 * 60 + 30 ? (m.minuteOfDay - (8 * 60 + 30)) * 60u : 0u);
        c.feel = 4;
        c.tags = kTagCaffeine;
        rec.checkIn(c);
        extras.lastCheckIn = c;
    }
    rec.flush();
    rec.saveState(tracker.state(), extras);
    std::printf("%zu minutes to %s, ending %u (shifted %d days); %zu nights settled, %zu minutes open, %u write "
                "errors\n",
                n, argv[2], static_cast<unsigned>(lastKept),
                static_cast<int>(shift), rec.history().nights(), tracker.count(),
                static_cast<unsigned>(rec.writeErrors()));
    return rec.writeErrors() == 0 ? 0 : 1;
}
