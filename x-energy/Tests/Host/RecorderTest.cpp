// X Energy's files (Recorder.hpp): Jon's week through the Tracker and the Recorder as the
// service runs them (a flush and a state save every five minutes), with restarts that know
// nothing but the files, must leave the batch's answers in the ring and the CSV files.
#include <gtest/gtest.h>

#include <algorithm>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "HostDataIo.hpp"
#include "Replay.hpp"
#include "Tracker.hpp"

using namespace XEnergy;

namespace
{

const XEnergyReplay::Loaded& week()
{
    static const XEnergyReplay::Loaded w = XEnergyReplay::loadProbeLogs(XENERGY_FIXTURES);
    return w;
}

const XEnergyReplay::Result& batch()
{
    static const XEnergyReplay::Result r = XEnergyReplay::run(week());
    return r;
}

/// One run of the app, from a start (or a restart from the files) to @p stop minutes.
struct App {
    std::unique_ptr<TrackerStorage<1440>> storage = std::make_unique<TrackerStorage<1440>>();
    std::unique_ptr<Recorder> rec;
    std::unique_ptr<Tracker>  tracker;
    AppExtras extras;

    explicit App(XEnergyHost::MemDataIo& io)
    {
        const XEnergyReplay::Result& r = batch();
        rec = std::make_unique<Recorder>(io);
        EXPECT_TRUE(rec->openRing());
        tracker = std::make_unique<Tracker>(storage->span(), rec.get(), r.constants);
        tracker->setZones(r.zoneTh);
        TrackerState s;
        const StateLoad load = rec->loadState(s, extras);
        if (load == StateLoad::Ok) {
            tracker->restore(s);
        }
        // The replay's 08:00 restarts not yet in Energy at F (the app has none; the test mirrors
        // the batch), before the span is read again, as minutes may settle on the way.
        int64_t afterKey = INT64_MIN;
        const std::vector<Minute>& all = week().minutes;
        for (size_t k = 1; load == StateLoad::Ok && k < all.size(); ++k) {
            if (all[k].utc >= s.frontierUtc) {
                afterKey = static_cast<int64_t>(all[k - 1].day) * 1440 + all[k - 1].minuteOfDay;
                break;
            }
        }
        for (const XEnergyReplay::NightOut& n : r.nights) {
            if (!n.motion && static_cast<int64_t>(n.day + 1) * 1440 + 8 * 60 > afterKey) {
                tracker->pinEnergy(n.day + 1, 8 * 60, r.constants.start);
            }
        }
        if (load == StateLoad::Ok) {
            // The span again from the ring: every slot from F to the last minute.
            for (uint32_t utc = s.frontierUtc - s.frontierUtc % 60u; utc <= s.lastUtc; utc += 60u) {
                Stored st;
                if (rec->readMinute(utc, st)) {
                    EXPECT_TRUE(tracker->add(st.minute));
                }
            }
        }
        ++extras.starts;
    }

    void minute(const Minute& m, size_t i)
    {
        const size_t nights = rec->history().nights();
        EXPECT_TRUE(tracker->add(m));
        rec->minuteAdded(m);
        if (i % 5 == 4 || rec->history().nights() != nights) {
            rec->flush();
            rec->saveState(tracker->state(), extras);
        }
    }
};

NightRecord asRecord(const XEnergyReplay::NightOut& n)
{
    NightRecord r;
    r.day = n.day;
    r.report = n.report;
    r.readiness = n.readiness;
    r.baselineSleepX10 = n.baselineSleepX10;
    r.restingUsed = n.restingUsed;
    r.debt7 = n.debt7;
    r.energyBed = n.energyBed;
    r.energyWake = n.energyWake;
    r.motion = n.motion;
    return r;
}

} // namespace

TEST(Recorder, TheWeekThroughTheFilesWithRestarts)
{
    const XEnergyReplay::Result& r = batch();
    const std::vector<Minute>& all = week().minutes;
    XEnergyHost::MemDataIo io;
    // Restarts just after a flush (an update, or the watch restarting the app): nothing lost.
    const size_t stops[] = {1205, 4000, 8005, 10505, all.size()};   // each just after a flush (i % 5 == 4)
    size_t i = 0;
    std::unique_ptr<App> app;
    for (size_t stop : stops) {
        app = std::make_unique<App>(io);
        for (; i < stop; ++i) {
            app->minute(all[i], i);
        }
    }
    app->tracker->settleAll();
    app->rec->flush();
    EXPECT_EQ(app->rec->writeErrors(), 0u);
    EXPECT_EQ(app->extras.starts, 5);

    // The ring: the last ten days, settled, with the batch's labels and Energy.
    const uint32_t lastUtc = all.back().utc;
    size_t checked = 0;
    for (size_t k = 0; k < all.size(); ++k) {
        Stored st;
        const bool there = app->rec->readMinute(all[k].utc, st);
        if (all[k].utc + Ring::kDays * 86400u <= lastUtc) {
            continue;   // older than the ring: overwritten, unless a later lap had a gap there
        }
        ASSERT_TRUE(there) << k;
        EXPECT_TRUE(st.settled) << k;
        EXPECT_EQ(st.label, r.labels[k]) << k << " " << XEnergyReplay::dateText(all[k].day) << " "
                                          << XEnergyReplay::clockText(all[k].minuteOfDay);
        EXPECT_EQ(st.energy, static_cast<uint8_t>((r.energy[k] + 500) / 1000))
            << k << " " << XEnergyReplay::dateText(all[k].day) << " " << XEnergyReplay::clockText(all[k].minuteOfDay)
            << " " << labelCode(st.label) << " batch " << r.energy[k];
        ++checked;
    }
    EXPECT_GT(checked, 11500u);   // ten days of the week, less its gaps

    // nights.csv: the batch's nights, line for line.
    std::string want = kNightsCsvHeader;
    for (const XEnergyReplay::NightOut& n : r.nights) {
        char line[256];
        nightCsvLine(asRecord(n), line, sizeof(line));
        want += line;
    }
    EXPECT_EQ(io.text(DataPath::kNights), want);
    // days.csv: a line a day.
    const std::string days = io.text(DataPath::kDays);
    EXPECT_EQ(static_cast<size_t>(std::count(days.begin(), days.end(), '\n')), r.days.size() + 1);
    // events.csv: a night line each night.
    const std::string events = io.text(DataPath::kEvents);
    EXPECT_EQ(events.rfind(kEventsCsvHeader, 0), 0u);
    size_t nightEvents = 0;
    for (size_t p = events.find(",night,"); p != std::string::npos; p = events.find(",night,", p + 1)) {
        ++nightEvents;
    }
    EXPECT_EQ(nightEvents, r.nights.size());
    // The history the screens read.
    EXPECT_EQ(app->rec->history().nights(), r.nights.size());
    EXPECT_EQ(app->rec->history().night(0).day, r.nights.back().day);
}

TEST(Recorder, ACrashLosesOnlyTheMinutesNotYetWritten)
{
    const std::vector<Minute>& all = week().minutes;
    XEnergyHost::MemDataIo io;
    auto app = std::make_unique<App>(io);
    const size_t crash = 5003;   // three minutes after the last flush
    for (size_t i = 0; i < crash; ++i) {
        app->minute(all[i], i);
    }
    app = std::make_unique<App>(io);
    // The span came back from the ring, up to the last minute written.
    ASSERT_GT(app->tracker->count(), 0u);
    EXPECT_EQ(app->tracker->minute(app->tracker->count() - 1).utc, all[crash - 4].utc);
    for (size_t i = crash; i < all.size(); ++i) {
        app->minute(all[i], i);
    }
    app->tracker->settleAll();
    app->rec->flush();
    EXPECT_EQ(app->rec->writeErrors(), 0u);
}

TEST(Recorder, WriteErrorsAreCountedAndLogged)
{
    XEnergyHost::MemDataIo io;
    Recorder rec(io);
    ASSERT_TRUE(rec.openRing());
    EXPECT_EQ(io.files[DataPath::kRing].size(), Ring::kFileBytes);
    io.failWrites = true;
    Minute m;
    m.utc = 1764900000u;
    m.day = static_cast<int32_t>(m.utc / 86400u);
    m.minuteOfDay = static_cast<uint16_t>((m.utc % 86400u) / 60u);
    rec.minuteAdded(m);
    EXPECT_FALSE(rec.flush());
    EXPECT_GT(rec.writeErrors(), 0u);
    io.failWrites = false;
    rec.minuteAdded(m);
    EXPECT_TRUE(rec.flush());
    // The error is in events.csv once the files work again.
    EXPECT_NE(io.text(DataPath::kEvents).find("write_error,1,"), std::string::npos);
    Stored st;
    EXPECT_TRUE(rec.readMinute(m.utc, st));
    EXPECT_FALSE(st.settled);
}
