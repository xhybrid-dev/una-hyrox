// The Tracker (SL2): Jon's probe week fed a minute at a time, as the resident app will see it,
// must give the batch replay's answers exactly: every minute's label and Energy, every night,
// every day, and so the golden summary to the character. And settling a night early (from
// 06:40, once its last block is 100 minutes gone) must give the same answer as waiting for 14:00.
#include <gtest/gtest.h>

#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "Replay.hpp"
#include "StateCodec.hpp"
#include "Tracker.hpp"

using namespace XEnergy;

namespace
{

struct Collect : TrackerSink {
    std::vector<uint32_t> utc;
    std::vector<Label>    labels;
    std::vector<int32_t>  energy;
    std::vector<NightRecord> nights;
    std::vector<DayRecord>   days;
    std::vector<uint32_t> nightSettledAt;   ///< the last minute added when each night settled
    uint32_t lastAdded = 0;
    int forcedCount = 0;

    void minuteSettled(const Minute& m, Label label, int32_t e) override
    {
        utc.push_back(m.utc);
        labels.push_back(label);
        energy.push_back(e);
    }
    void nightSettled(const NightRecord& r) override
    {
        nights.push_back(r);
        nightSettledAt.push_back(lastAdded);
    }
    void daySettled(const DayRecord& r) override { days.push_back(r); }
    void forced(uint32_t, uint32_t) override { ++forcedCount; }
};

struct Run {
    std::unique_ptr<TrackerStorage<1440>> storage = std::make_unique<TrackerStorage<1440>>();
    Collect sink;
    std::unique_ptr<Tracker> tracker;
};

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

std::unique_ptr<Run> feed(const TrackerParams& p)
{
    auto run = std::make_unique<Run>();
    const XEnergyReplay::Result& r = batch();
    run->tracker = std::make_unique<Tracker>(run->storage->span(), &run->sink, r.constants, p);
    run->tracker->setZones(r.zoneTh);
    run->tracker->setNeedMin(480);
    // The replay restarts Energy at 08:00 after the probe's nights without movement; the app
    // never does, so the test pins it there.
    for (const XEnergyReplay::NightOut& n : r.nights) {
        if (!n.motion) {
            run->tracker->pinEnergy(n.day + 1, 8 * 60, r.constants.start);
        }
    }
    for (const Minute& m : week().minutes) {
        run->sink.lastAdded = m.utc;
        EXPECT_TRUE(run->tracker->add(m));
    }
    run->tracker->settleAll();
    return run;
}

std::string golden()
{
    std::ifstream in(std::string(XENERGY_GOLDEN) + "/probe_week.md");
    std::stringstream s;
    s << in.rdbuf();
    return s.str();
}

/// The batch's result with the tracker's minutes, nights and days put in its place.
XEnergyReplay::Result asResult(const Collect& c)
{
    XEnergyReplay::Result out = batch();
    out.labels = c.labels;
    out.energy = c.energy;
    out.nights.clear();
    for (const NightRecord& n : c.nights) {
        XEnergyReplay::NightOut o;
        o.day = n.day;
        o.report = n.report;
        o.readiness = n.readiness;
        o.baselineSleepX10 = n.baselineSleepX10;
        o.restingUsed = n.restingUsed;
        o.debt7 = n.debt7;
        o.energyBed = n.energyBed;
        o.energyWake = n.energyWake;
        o.motion = n.motion;
        out.nights.push_back(o);
    }
    std::map<uint32_t, size_t> indexOf;
    for (size_t i = 0; i < out.minutes.size(); ++i) {
        indexOf[out.minutes[i].utc] = i;
    }
    out.days.clear();
    for (const DayRecord& d : c.days) {
        XEnergyReplay::DayOut o;
        o.day = d.day;
        o.restingX10 = d.restingX10;
        o.any = d.any;
        o.energyMin = d.energyMin;
        o.energyMax = d.energyMax;
        o.energyEnd = d.energyEnd;
        for (uint8_t k = 0; k < d.spellCount; ++k) {
            Spell s;
            s.kind = d.spells[k].kind;
            s.first = indexOf[d.spells[k].startUtc];
            s.last = s.first;
            s.minutes = d.spells[k].minutes;
            s.hr = d.spells[k].hr;
            o.spells.push_back(s);
        }
        out.days.push_back(o);
    }
    return out;
}

void expectSameNight(const NightRecord& a, const NightRecord& b)
{
    EXPECT_EQ(a.day, b.day);
    EXPECT_EQ(a.report.found, b.report.found) << a.day;
    EXPECT_EQ(a.report.startUtc, b.report.startUtc) << a.day;
    EXPECT_EQ(a.report.endUtc, b.report.endUtc) << a.day;
    EXPECT_EQ(a.report.asleepMin, b.report.asleepMin) << a.day;
    EXPECT_EQ(a.report.wasoMin, b.report.wasoMin) << a.day;
    EXPECT_EQ(a.report.lowest30X10, b.report.lowest30X10) << a.day;
    EXPECT_EQ(a.readiness.score, b.readiness.score) << a.day;
    EXPECT_EQ(a.energyBed, b.energyBed) << a.day;
    EXPECT_EQ(a.energyWake, b.energyWake) << a.day;
    EXPECT_EQ(a.debt7, b.debt7) << a.day;
}

} // namespace

TEST(Tracker, TheProbeWeekLiveEqualsTheBatch)
{
    const XEnergyReplay::Result& r = batch();
    ASSERT_GT(r.minutes.size(), 13000u);
    const auto run = feed(TrackerParams{});
    const Collect& c = run->sink;

    // Every minute, once, in order, with the batch's label and Energy.
    ASSERT_EQ(c.utc.size(), r.minutes.size());
    size_t labelDiffs = 0, energyDiffs = 0;
    for (size_t i = 0; i < r.minutes.size(); ++i) {
        ASSERT_EQ(c.utc[i], r.minutes[i].utc) << i;
        if (c.labels[i] != r.labels[i] && labelDiffs++ < 5) {
            ADD_FAILURE() << "label at " << XEnergyReplay::dateText(r.minutes[i].day) << " "
                          << XEnergyReplay::clockText(r.minutes[i].minuteOfDay) << ": live "
                          << labelCode(c.labels[i]) << ", batch " << labelCode(r.labels[i]);
        }
        if (c.energy[i] != r.energy[i] && energyDiffs++ < 5) {
            ADD_FAILURE() << "Energy at " << XEnergyReplay::dateText(r.minutes[i].day) << " "
                          << XEnergyReplay::clockText(r.minutes[i].minuteOfDay) << ": live " << c.energy[i]
                          << ", batch " << r.energy[i];
        }
    }
    EXPECT_EQ(labelDiffs, 0u);
    EXPECT_EQ(energyDiffs, 0u);
    EXPECT_EQ(c.forcedCount, 0);

    // Every night and day, so the golden to the character.
    ASSERT_EQ(c.nights.size(), r.nights.size());
    ASSERT_EQ(c.days.size(), r.days.size());
    EXPECT_EQ(XEnergyReplay::markdown(asResult(c)), golden());
}

TEST(Tracker, EarlySettleEqualsWaitingFor1400)
{
    const auto early = feed(TrackerParams{});
    TrackerParams late;
    late.earlySettle = false;
    const auto waited = feed(late);
    const Collect& a = early->sink;
    const Collect& b = waited->sink;
    ASSERT_EQ(a.nights.size(), b.nights.size());
    ASSERT_EQ(a.days.size(), b.days.size());
    for (size_t k = 0; k < a.nights.size(); ++k) {
        expectSameNight(a.nights[k], b.nights[k]);
        EXPECT_EQ(a.days[k].restingX10, b.days[k].restingX10);
        EXPECT_EQ(a.days[k].spellCount, b.days[k].spellCount);
    }
    EXPECT_EQ(a.labels, b.labels);
    EXPECT_EQ(a.energy, b.energy);

    // And the early settles were early: most nights with movement settle well before 14:00.
    int early1400 = 0;
    for (size_t k = 0; k + 1 < a.nights.size(); ++k) {
        if (!a.nights[k].report.found) {
            continue;
        }
        const uint32_t at = a.nightSettledAt[k];
        const uint32_t wake = a.nights[k].report.endUtc;
        EXPECT_GE(at + 60u, wake + 100u * 60u) << XEnergyReplay::dateText(a.nights[k].day);
        // 14:00 the next day, roughly: the late run settled it at its first minute from 14:00.
        if (at + 3600u < b.nightSettledAt[k]) {
            ++early1400;
        }
    }
    EXPECT_GE(early1400, 4);
}

TEST(Tracker, TheOpenNightIsTheBatchsSoFar)
{
    // Part way through a night's data, the provisional night is the batch's night on the data
    // so far: feed up to the small hours of the first night found, and compare.
    const XEnergyReplay::Result& r = batch();
    const XEnergyReplay::NightOut* first = nullptr;
    for (const XEnergyReplay::NightOut& n : r.nights) {
        if (n.report.found) {
            first = &n;
            break;
        }
    }
    ASSERT_NE(first, nullptr);
    auto storage = std::make_unique<TrackerStorage<1440>>();
    Collect sink;
    Tracker t(storage->span(), &sink, r.constants);
    t.setZones(r.zoneTh);
    for (const Minute& m : week().minutes) {
        if (m.utc >= first->report.endUtc) {
            break;
        }
        t.add(m);
    }
    NightRecord so;
    t.openNight(so);
    EXPECT_TRUE(so.provisional);
    EXPECT_EQ(so.day, first->day);
    ASSERT_TRUE(so.report.found);
    EXPECT_EQ(so.report.startUtc, first->report.startUtc);
    EXPECT_EQ(so.report.endUtc, first->report.endUtc);
    EXPECT_EQ(so.report.asleepMin, first->report.asleepMin);
    EXPECT_TRUE(sink.nights.empty() || sink.nights.back().day < first->day);
}

TEST(Tracker, ASmallSpanForcesAndSaysSo)
{
    // A 120-minute span cannot hold a still afternoon: its oldest minutes are settled as they
    // stand, the sink hears of it, and every minute still comes out once, in order.
    auto storage = std::make_unique<TrackerStorage<120>>();
    Collect sink;
    Tracker t(storage->span(), &sink);
    Minute m;
    m.day = 20000;
    m.utc = static_cast<uint32_t>(m.day) * 86400u + 12u * 3600u;
    m.minuteOfDay = 12 * 60;
    m.flags = kFlagHasMotion;
    m.maxStepX10 = 10;   // still, not frozen
    m.changeX10 = 40;
    for (int i = 0; i < 300; ++i) {
        ASSERT_TRUE(t.add(m));
        m.utc += 60;
        ++m.minuteOfDay;
    }
    EXPECT_GT(sink.forcedCount, 0);
    t.settleAll();
    ASSERT_EQ(sink.utc.size(), 300u);
    for (size_t i = 1; i < sink.utc.size(); ++i) {
        EXPECT_EQ(sink.utc[i], sink.utc[i - 1] + 60u);
    }
    EXPECT_EQ(sink.days.size(), 1u);
}

TEST(Tracker, RefusesMinutesOutOfOrderAndSkipsLongGaps)
{
    auto storage = std::make_unique<TrackerStorage<240>>();
    Collect sink;
    Tracker t(storage->span(), &sink);
    Minute m;
    m.day = 20000;
    m.utc = static_cast<uint32_t>(m.day) * 86400u + 9u * 3600u;
    m.minuteOfDay = 9 * 60;
    m.flags = kFlagHasMotion;
    m.maxStepX10 = 200;
    m.changeX10 = 900;
    EXPECT_TRUE(t.add(m));
    EXPECT_FALSE(t.add(m));
    // Three days later: each night and day in between is settled, empty.
    Minute later = m;
    later.day += 3;
    later.utc += 3u * 86400u;
    EXPECT_TRUE(t.add(later));
    EXPECT_EQ(sink.nights.size(), 3u);
    EXPECT_EQ(sink.days.size(), 3u);
    EXPECT_FALSE(sink.nights[1].report.found);
    // A year later: no record for each day.
    Minute far = later;
    far.day += 365;
    far.utc += 365u * 86400u;
    EXPECT_TRUE(t.add(far));
    EXPECT_LT(sink.nights.size(), 10u);
    EXPECT_EQ(t.state().openDay, far.day);
}

TEST(Tracker, AnySafeCutGivesTheSameAnswer)
{
    // F as close behind now as the cut rule allows, a minute at a time: still the batch.
    TrackerParams tight;
    tight.trail = 1;
    tight.minAdvance = 1;
    const auto run = feed(tight);
    const XEnergyReplay::Result& r = batch();
    EXPECT_EQ(run->sink.labels, r.labels);
    EXPECT_EQ(run->sink.energy, r.energy);
    EXPECT_EQ(XEnergyReplay::markdown(asResult(run->sink)), golden());
}

TEST(Tracker, ARestartCarriesOnExactly)
{
    // The app restarts (an update, a reset): its state as last saved, then the span's minutes
    // read again from the ring from F on. Restart at several moments, among them the small hours
    // and just after a night settles, and the week must come out as the batch's.
    const XEnergyReplay::Result& r = batch();
    const std::vector<Minute>& all = week().minutes;
    const size_t restarts[] = {700, 2300, 4100, 6000, 7777, 9200, 11500, 12800};
    Collect total;
    auto storage = std::make_unique<TrackerStorage<1440>>();
    // The replay's restarts still ahead (one behind F is already in Energy at F).
    auto pinAll = [&](Tracker& t, int64_t afterKey = INT64_MIN) {
        for (const XEnergyReplay::NightOut& n : r.nights) {
            if (!n.motion && static_cast<int64_t>(n.day + 1) * 1440 + 8 * 60 > afterKey) {
                t.pinEnergy(n.day + 1, 8 * 60, r.constants.start);
            }
        }
    };
    struct Forward : TrackerSink {
        Collect* to = nullptr;
        void minuteSettled(const Minute& m, Label l, int32_t e) override { to->minuteSettled(m, l, e); }
        void nightSettled(const NightRecord& n) override { to->nightSettled(n); }
        void daySettled(const DayRecord& d) override { to->daySettled(d); }
        void forced(uint32_t a, uint32_t b) override { to->forced(a, b); }
    } forward;
    forward.to = &total;
    auto t = std::make_unique<Tracker>(storage->span(), &forward, r.constants);
    t->setZones(r.zoneTh);
    pinAll(*t);
    size_t i = 0;
    for (size_t stop : restarts) {
        ASSERT_LT(stop, all.size());
        for (; i < stop; ++i) {
            ASSERT_TRUE(t->add(all[i]));
        }
        // A new process: nothing in RAM but what the files give back, through state.bin's bytes.
        static uint8_t bytes[kStateMaxBytes];
        History none;
        const size_t len = encodeState(t->state(), none, AppExtras{}, bytes, sizeof(bytes));
        ASSERT_GT(len, 0u);
        TrackerState saved;
        History h;
        AppExtras x;
        ASSERT_EQ(decodeState(bytes, len, saved, h, x), StateLoad::Ok);
        storage = std::make_unique<TrackerStorage<1440>>();
        t = std::make_unique<Tracker>(storage->span(), &forward, r.constants);
        t->setZones(r.zoneTh);
        t->restore(saved);
        size_t from = 0;
        while (from < all.size() && all[from].utc < saved.frontierUtc) {
            ++from;
        }
        ASSERT_GT(from, 0u);
        pinAll(*t, static_cast<int64_t>(all[from - 1].day) * 1440 + all[from - 1].minuteOfDay);
        for (size_t j = from; j < i; ++j) {
            ASSERT_TRUE(t->add(all[j])) << j;
        }
    }
    for (; i < all.size(); ++i) {
        ASSERT_TRUE(t->add(all[i]));
    }
    t->settleAll();
    EXPECT_EQ(total.utc.size(), r.minutes.size());
    size_t diffs = 0;
    for (size_t k = 0; k < r.minutes.size() && k < total.utc.size(); ++k) {
        if ((total.labels[k] != r.labels[k] || total.energy[k] != r.energy[k]) && diffs++ < 3) {
            ADD_FAILURE() << XEnergyReplay::dateText(r.minutes[k].day) << " "
                          << XEnergyReplay::clockText(r.minutes[k].minuteOfDay) << ": live "
                          << labelCode(total.labels[k]) << " " << total.energy[k] << ", batch "
                          << labelCode(r.labels[k]) << " " << r.energy[k];
        }
    }
    EXPECT_EQ(diffs, 0u);
    EXPECT_EQ(XEnergyReplay::markdown(asResult(total)), golden());
}
