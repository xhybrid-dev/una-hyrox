/**
 ******************************************************************************
 * @file    Tracker.cpp
 * @brief   X Energy live, a minute at a time (see the header).
 ******************************************************************************
 */

#include "Tracker.hpp"

#include <cstring>

#include "TrainingLoad.hpp"

namespace XEnergy
{

namespace
{
constexpr uint16_t kSmallHoursEnd = 6 * 60;   ///< the replay's "movement data in the small hours"
constexpr uint16_t kMaxEmptyDays  = 31;       ///< a longer gap is skipped without a record a day

int64_t keyOf(int32_t day, uint16_t minuteOfDay)
{
    return static_cast<int64_t>(day) * 1440 + minuteOfDay;
}

int64_t keyOf(const Minute& m)
{
    return keyOf(m.day, m.minuteOfDay);
}

uint8_t points(int32_t thousandths)
{
    return static_cast<uint8_t>((thousandths + 500) / 1000);
}

bool frozenish(const Minute& m, const SleepParams& p)
{
    return m.hasMotion() && m.changeX10 != kNone16 && m.changeX10 < p.frozenChangeX10;
}
} // namespace

Tracker::Tracker(const TrackerSpan& span, TrackerSink* sink, const EnergyConstants& c, const TrackerParams& p,
                 const SleepParams& sp, const DayParams& dp)
    : mSpan(span), mSink(sink), mC(c), mP(p), mSp(sp), mDp(dp)
{
    if (mSpan.minutes == nullptr || mSpan.worn == nullptr || mSpan.inactive == nullptr || mSpan.labels == nullptr ||
        mSpan.energy == nullptr || mSpan.capacity > 0xFFFFu) {
        mSpan.capacity = 0;
    }
    mS.energyF = c.start;
}

void Tracker::setZones(const uint8_t th[5])
{
    mZonesSet = false;
    if (th == nullptr) {
        return;
    }
    for (uint8_t k = 0; k < 5; ++k) {
        mZones[k] = th[k];
        mZonesSet = mZonesSet || th[k] > 0;
    }
}

bool Tracker::pinEnergy(int32_t day, uint16_t minuteOfDay, int32_t thousandths)
{
    if (mPinCount >= sizeof(mPins) / sizeof(mPins[0])) {
        return false;
    }
    mPins[mPinCount++] = EnergyPin{day, minuteOfDay, thousandths};
    return true;
}

// ---------------------------------------------------------------------------------------------
// The days' baselines

DayBase Tracker::baseFor(int32_t day) const
{
    for (const DayBase& b : mS.bases) {
        if (b.day == day) {
            return b;
        }
    }
    // A day not open yet (tomorrow's small hours, while tonight is open): today's baselines,
    // provisionally. They are the current ones, as nothing is added while a day is open.
    DayBase b;
    b.day = day;
    b.sleepHr = mS.base.sleepingHr();
    b.restHr = mS.base.restingHr();
    b.sleepX10 = mS.base.sleepingHrX10();
    return b;
}

DayBase* Tracker::baseEntry(int32_t day)
{
    for (DayBase& b : mS.bases) {
        if (b.day == day) {
            return &b;
        }
    }
    return nullptr;
}

void Tracker::setBase(int32_t day)
{
    DayBase* slot = baseEntry(day);
    if (slot == nullptr) {
        slot = &mS.bases[0];
        for (DayBase& b : mS.bases) {
            if (b.day < slot->day) {
                slot = &b;
            }
        }
    }
    *slot = DayBase{};
    slot->day = day;
    slot->sleepHr = mS.base.sleepingHr();
    slot->restHr = mS.base.restingHr();
    slot->sleepX10 = mS.base.sleepingHrX10();
}

// ---------------------------------------------------------------------------------------------
// The span

size_t Tracker::lowerIndex(int32_t day, uint16_t minuteOfDay) const
{
    const int64_t k = keyOf(day, minuteOfDay);
    size_t i = 0;
    while (i < mCount && keyOf(mSpan.minutes[i]) < k) {
        ++i;
    }
    return i;
}

size_t Tracker::nightStart() const
{
    return lowerIndex(mS.openDay, mP.nightFrom);
}

bool Tracker::safeCut(size_t k) const
{
    if (k == 0 || k >= mCount) {
        return false;
    }
    const Minute* m = mSpan.minutes;
    if (!consecutive(m[k - 1], m[k])) {
        return true;
    }
    if (k < 3) {
        return false;
    }
    for (size_t j = k - 3; j < k; ++j) {
        if (isStill(m[j]) || frozenish(m[j], mSp)) {
            return false;
        }
    }
    return true;
}

int32_t Tracker::stepEnergy(EnergyModel& model, size_t i, uint8_t& carryZone, uint8_t& carryLeft,
                            bool* pinsUsed) const
{
    const Minute& m = mSpan.minutes[i];
    for (size_t j = 0; j < mPinCount; ++j) {
        if (!pinsUsed[j] && m.day == mPins[j].day && m.minuteOfDay >= mPins[j].minute) {
            model.set(mPins[j].value);
            pinsUsed[j] = true;
        }
    }
    uint8_t zone = 0;
    if (m.hrAny > 0) {
        zone = mZonesSet ? HybridXLink::loadZoneOf(m.hrAny, mZones, 5) : 0;
        carryZone = zone;
        carryLeft = mP.zoneCarry;
    } else if (m.heartOff() && carryLeft > 0) {
        // Battery saver had heart rate off: effort carries over the minutes between readings.
        zone = carryZone;
        --carryLeft;
    } else {
        carryLeft = 0;
    }
    model.step(mSpan.labels[i], zone, m.hrGood, baseFor(m.day).restHr);
    return model.thousandths();
}

void Tracker::recompute()
{
    mSpellCount = 0;
    mOpenWindow = SleepWindow{};
    mOpenReport = NightReport{};
    mOpenInfo = WindowInfo{};
    mOpenMotion = false;
    const size_t n = mCount;
    if (n == 0) {
        return;
    }
    const Minute* m = mSpan.minutes;
    uint8_t* worn = mSpan.worn;
    uint8_t* inactive = mSpan.inactive;
    Label* labels = mSpan.labels;
    markWear(m, n, worn, mSp);
    markInactive(m, n, worn, inactive, mSp);
    labelBase(n, worn, labels);

    // Settled nights whose minutes are still here keep their windows.
    for (const SettledWindow& w : mS.windows) {
        if (!w.found) {
            continue;
        }
        for (size_t i = 0; i < n; ++i) {
            if (m[i].utc >= w.startUtc && m[i].utc < w.endUtc && worn[i] == kWearOn) {
                labels[i] = inactive[i] ? Label::Asleep : Label::AwakeInNight;
            }
        }
    }

    // The open night, as it stands.
    const size_t lo = lowerIndex(mS.openDay, mP.nightFrom);
    const size_t hi = lowerIndex(mS.openDay + 1, mP.nightTo);
    if (hi > lo) {
        const SleepWindow w = findMainSleep(m + lo, hi - lo, worn + lo, inactive + lo, baseFor(mS.openDay).restHr,
                                            mSp, &mOpenInfo);
        mOpenReport = reportNight(m + lo, hi - lo, worn + lo, inactive + lo, w, mSp);
        labelNight(m + lo, hi - lo, worn + lo, inactive + lo, w, labels + lo);
        if (w.found) {
            mOpenWindow.found = true;
            mOpenWindow.first = w.first + lo;
            mOpenWindow.last = w.last + lo;
        }
        for (size_t i = lo; i < hi && !mOpenMotion; ++i) {
            mOpenMotion = m[i].hasMotion() && m[i].day == mS.openDay + 1 && m[i].minuteOfDay < kSmallHoursEnd;
        }
    }

    // Naps, rest and raised heart rate, a local day at a time, each with its own baselines.
    size_t a = 0;
    while (a < n) {
        size_t b = a;
        while (b < n && m[b].day == m[a].day) {
            ++b;
        }
        const DayBase db = baseFor(m[a].day);
        const size_t cap = kDaySpells > db.spellsBefore ? kDaySpells - db.spellsBefore : 0;
        const size_t ns = findSpells(m + a, b - a, worn + a, inactive + a, labels + a, db.sleepHr, db.restHr, mTmp,
                                     cap, mDp);
        labelSpells(mTmp, ns, nullptr, labels + a);
        for (size_t k = 0; k < ns && mSpellCount < kSpanSpells; ++k) {
            SpanSpell& s = mSpells[mSpellCount++];
            s.first = static_cast<uint16_t>(mTmp[k].first + a);
            s.last = static_cast<uint16_t>(mTmp[k].last + a);
            s.minutes = mTmp[k].minutes;
            s.kind = mTmp[k].kind;
            s.hr = mTmp[k].hr;
            s.day = m[a].day;
        }
        a = b;
    }

    // Energy from its value at F.
    EnergyModel model(mC);
    model.set(mS.energyF);
    uint8_t carryZone = mS.carryZone;
    uint8_t carryLeft = mS.carryLeft;
    bool used[sizeof(mPins) / sizeof(mPins[0])] = {};
    for (size_t i = 0; i < n; ++i) {
        mSpan.energy[i] = points(stepEnergy(model, i, carryZone, carryLeft, used));
    }
}

void Tracker::finalize(size_t k)
{
    if (k == 0 || k > mCount) {
        return;
    }
    const Minute* m = mSpan.minutes;
    EnergyModel model(mC);
    model.set(mS.energyF);
    uint8_t carryZone = mS.carryZone;
    uint8_t carryLeft = mS.carryLeft;
    bool used[sizeof(mPins) / sizeof(mPins[0])] = {};
    for (size_t i = 0; i < k; ++i) {
        const int32_t e = stepEnergy(model, i, carryZone, carryLeft, used);
        if (mSink != nullptr) {
            mSink->minuteSettled(m[i], mSpan.labels[i], e);
        }
        if (m[i].day == mS.openDay) {
            mS.hist.add(m[i], mSpan.worn[i], mSpan.labels[i]);
            if (mSpan.labels[i] != Label::Unknown) {
                const uint8_t pt = points(e);
                if (!mS.dayAny) {
                    mS.dayMin = mS.dayMax = pt;
                    mS.dayAny = true;
                }
                mS.dayMin = pt < mS.dayMin ? pt : mS.dayMin;
                mS.dayMax = pt > mS.dayMax ? pt : mS.dayMax;
                mS.dayEnd = pt;
            }
        }
    }
    // Spells behind the cut (a cut never splits one).
    for (size_t j = 0; j < mSpellCount; ++j) {
        const SpanSpell& s = mSpells[j];
        if (s.last >= k) {
            continue;
        }
        if (DayBase* b = baseEntry(s.day)) {
            if (b->spellsBefore < 255) {
                ++b->spellsBefore;
            }
        }
        if (s.day == mS.openDay && mS.spellCount < kDaySpells) {
            DaySpell& d = mS.spells[mS.spellCount++];
            d.startUtc = m[s.first].utc;
            d.startMinute = m[s.first].minuteOfDay;
            d.minutes = s.minutes;
            d.kind = s.kind;
            d.hr = s.hr;
        }
    }
    // Pins used, or for a day already behind.
    const int32_t nextDay = k < mCount ? m[k].day : mS.lastDay + 1;
    size_t keep = 0;
    for (size_t j = 0; j < mPinCount; ++j) {
        if (!used[j] && mPins[j].day >= nextDay) {
            mPins[keep++] = mPins[j];
        }
    }
    mPinCount = keep;
    mS.energyF = model.thousandths();
    mS.carryZone = carryZone;
    mS.carryLeft = carryLeft;
    mS.haveBefore = true;

    const size_t rest = mCount - k;
    std::memmove(mSpan.minutes, mSpan.minutes + k, rest * sizeof(Minute));
    std::memmove(mSpan.worn, mSpan.worn + k, rest);
    std::memmove(mSpan.inactive, mSpan.inactive + k, rest);
    std::memmove(mSpan.labels, mSpan.labels + k, rest * sizeof(Label));
    std::memmove(mSpan.energy, mSpan.energy + k, rest);
    mCount = rest;
    mS.frontierUtc = mCount > 0 ? mSpan.minutes[0].utc : mS.lastUtc + 1u;
    recompute();
}

void Tracker::advance(size_t minAdvance, bool trailing)
{
    if (mCount < 2) {
        return;
    }
    size_t limit = trailing ? (mCount > mP.trail ? mCount - mP.trail : 0) : mCount - 1;
    const size_t night = nightStart();
    limit = limit < night ? limit : night;
    limit = limit < mCount - 1 ? limit : mCount - 1;
    const size_t least = minAdvance > 0 ? minAdvance : 1;
    for (size_t k = limit; k >= least && k > 0; --k) {
        if (safeCut(k)) {
            finalize(k);
            return;
        }
    }
}

void Tracker::forceRoom()
{
    if (mCount == 0) {
        return;
    }
    size_t limit = nightStart();
    if (limit == 0) {
        // The whole span is tonight (a small span): settle the night as it stands.
        recompute();
        settle();
        limit = nightStart();
        if (limit == 0) {
            limit = mCount;
        }
    }
    limit = limit < mCount ? limit : mCount;
    // An exact cut if there is one, else the oldest chunk as it stands.
    for (size_t k = limit < mCount ? limit : mCount - 1; k > 0; --k) {
        if (safeCut(k)) {
            finalize(k);
            return;
        }
    }
    const uint32_t from = mSpan.minutes[0].utc;
    size_t k = mP.forceChunk > 0 ? mP.forceChunk : 1;
    k = k < limit ? k : limit;
    const uint32_t to = mSpan.minutes[k - 1].utc + 60u;
    finalize(k);
    if (mSink != nullptr) {
        mSink->forced(from, to);
    }
}

// ---------------------------------------------------------------------------------------------
// Nights and days

bool Tracker::earlySettleOk() const
{
    if (mCount == 0) {
        return false;
    }
    const Minute& last = mSpan.minutes[mCount - 1];
    if (keyOf(last) < keyOf(mS.openDay + 1, mP.earliestSettle)) {
        return false;
    }
    if (!mOpenInfo.lastMayMatter) {
        return true;
    }
    return last.utc + 60u >= mOpenInfo.lastEndUtc + static_cast<uint32_t>(mP.settleAfter) * 60u;
}

uint8_t Tracker::energyBefore(uint32_t utc) const
{
    size_t i = mCount;
    while (i > 0 && mSpan.minutes[i - 1].utc > utc) {
        --i;
    }
    if (i > 0) {
        return mSpan.energy[i - 1];
    }
    if (mS.haveBefore || mCount == 0) {
        return points(mS.energyF);
    }
    return mSpan.energy[0];   // the replay's: the first minute's when none is before
}

void Tracker::buildNight(NightRecord& out, const NightReport& report, bool motion) const
{
    out = NightRecord{};
    out.day = mS.openDay;
    out.report = report;
    out.motion = motion;
    const DayBase db = baseFor(mS.openDay);
    out.restingUsed = db.restHr;
    out.baselineSleepX10 = db.sleepX10;
    ReadinessInput ri;
    ri.needMin = mNeedMin;
    if (report.found) {
        // The last seven nights found, tonight among them.
        uint16_t last[TrackerState::kDebt];
        size_t n = 0;
        const size_t keep = mS.asleepN >= TrackerState::kDebt ? TrackerState::kDebt - 1 : mS.asleepN;
        for (size_t j = mS.asleepN - keep; j < mS.asleepN; ++j) {
            last[n++] = mS.asleep[j];
        }
        last[n++] = report.asleepMin;
        out.debt7 = sleepDebt(last, n, mNeedMin);
        ri.night = true;
        ri.asleepMin = report.asleepMin;
        ri.lowest30X10 = report.lowest30X10;
        ri.baselineX10 = out.baselineSleepX10;
        ri.debt7Min = out.debt7;
    }
    out.readiness = readiness(ri);
    if (report.found) {
        out.energyBed = energyBefore(report.startUtc - 60u);
        out.energyWake = energyBefore(report.endUtc - 60u);
    }
}

void Tracker::buildDay(int32_t day, DayRecord& out) const
{
    out = DayRecord{};
    out.day = day;
    const bool open = day == mS.openDay;
    if (open) {
        mScratch = mS.hist;
        out.any = mS.dayAny;
        out.energyMin = mS.dayMin;
        out.energyMax = mS.dayMax;
        out.energyEnd = mS.dayEnd;
        for (uint8_t j = 0; j < mS.spellCount; ++j) {
            out.spells[out.spellCount++] = mS.spells[j];
        }
    } else {
        mScratch.clear();
    }
    for (size_t i = 0; i < mCount; ++i) {
        const Minute& m = mSpan.minutes[i];
        if (m.day != day) {
            continue;
        }
        mScratch.add(m, mSpan.worn[i], mSpan.labels[i]);
        if (mSpan.labels[i] != Label::Unknown) {
            const uint8_t pt = mSpan.energy[i];
            if (!out.any) {
                out.energyMin = out.energyMax = pt;
                out.any = true;
            }
            out.energyMin = pt < out.energyMin ? pt : out.energyMin;
            out.energyMax = pt > out.energyMax ? pt : out.energyMax;
            out.energyEnd = pt;
        }
    }
    out.restingX10 = mScratch.valueX10();
    for (size_t j = 0; j < mSpellCount && out.spellCount < kDaySpells; ++j) {
        const SpanSpell& s = mSpells[j];
        if (s.day != day) {
            continue;
        }
        DaySpell& d = out.spells[out.spellCount++];
        d.startUtc = mSpan.minutes[s.first].utc;
        d.startMinute = mSpan.minutes[s.first].minuteOfDay;
        d.minutes = s.minutes;
        d.kind = s.kind;
        d.hr = s.hr;
    }
    for (uint8_t j = 0; j < out.spellCount; ++j) {
        const DaySpell& s = out.spells[j];
        uint16_t& total = s.kind == SpellKind::Nap ? out.napMin
                          : (s.kind == SpellKind::Rest ? out.restMin : out.raisedMin);
        total = static_cast<uint16_t>(total + s.minutes);
    }
}

void Tracker::settle()
{
    // The caller has just recomputed: the open night and the span stand as the data has them.
    const int32_t d = mS.openDay;
    NightRecord night;
    buildNight(night, mOpenReport, mOpenMotion);
    DayRecord day;
    buildDay(d, day);

    // Into the baselines, in the replay's order: the night, then the day.
    const NightReport& rp = night.report;
    if (rp.found) {
        if (mS.asleepN < TrackerState::kDebt) {
            mS.asleep[mS.asleepN++] = rp.asleepMin;
        } else {
            for (size_t j = 1; j < TrackerState::kDebt; ++j) {
                mS.asleep[j - 1] = mS.asleep[j];
            }
            mS.asleep[TrackerState::kDebt - 1] = rp.asleepMin;
        }
        mS.base.addNight(rp.lowest30X10, rp.asleepMin, rp.tempX10);
    }
    mS.base.addDay(day.restingX10);
    for (size_t j = TrackerState::kWindows - 1; j > 0; --j) {
        mS.windows[j] = mS.windows[j - 1];
    }
    mS.windows[0] = SettledWindow{d, rp.found, rp.startUtc, rp.endUtc};

    mS.openDay = d + 1;
    setBase(d + 1);
    mS.hist.clear();
    mS.spellCount = 0;
    mS.dayAny = false;
    mS.dayMin = mS.dayMax = mS.dayEnd = 0;

    // Tomorrow's minutes rest on today's resting rate: Energy again before reading the night's.
    recompute();
    if (rp.found) {
        night.energyBed = energyBefore(rp.startUtc - 60u);
        night.energyWake = energyBefore(rp.endUtc - 60u);
    }
    if (mSink != nullptr) {
        mSink->nightSettled(night);
        mSink->daySettled(day);
    }
}

// ---------------------------------------------------------------------------------------------
// The minute

bool Tracker::add(const Minute& in)
{
    if (mSpan.capacity == 0) {
        return false;
    }
    // One minute per UTC minute, as the ring keeps them: a second in the same minute (a restart
    // part way through it) is refused.
    if (mS.started && in.utc / 60u <= mS.lastUtc / 60u) {
        return false;
    }
    if (!mS.started) {
        mS.started = true;
        mS.openDay = in.day;
        mS.frontierUtc = in.utc;
        setBase(in.day);
    }
    // Nights whose 14:00 has passed are settled with the data they had.
    while (keyOf(in) >= keyOf(mS.openDay + 1, mP.nightTo)) {
        const bool spanBefore = mCount == 0 || keyOf(mSpan.minutes[mCount - 1]) < keyOf(mS.openDay, 0);
        if (spanBefore && in.day - mS.openDay > static_cast<int32_t>(kMaxEmptyDays)) {
            // Weeks with nothing: carry on from the day before this minute, without a record a day.
            mS.openDay = in.day - 1;
            setBase(mS.openDay);
            mS.hist.clear();
            mS.spellCount = 0;
            mS.dayAny = false;
            continue;
        }
        recompute();
        settle();
    }
    if (mCount >= mSpan.capacity) {
        forceRoom();
    }
    if (mCount >= mSpan.capacity) {
        return false;
    }
    mSpan.minutes[mCount++] = in;
    mS.lastUtc = in.utc;
    mS.lastDay = in.day;
    if (mCount == 1) {
        mS.frontierUtc = in.utc;
    }
    recompute();
    if (mP.earlySettle && earlySettleOk()) {
        settle();
    }
    advance(mP.minAdvance, true);
    return true;
}

void Tracker::settleAll()
{
    if (!mS.started) {
        return;
    }
    while (mS.openDay <= mS.lastDay) {
        recompute();
        settle();
    }
    if (mCount > 0) {
        finalize(mCount);
    }
}

uint8_t Tracker::energyNow() const
{
    return mCount > 0 ? mSpan.energy[mCount - 1] : points(mS.energyF);
}

void Tracker::openNight(NightRecord& out) const
{
    buildNight(out, mOpenReport, mOpenMotion);
    out.provisional = true;
}

void Tracker::openDay(DayRecord& out) const
{
    dayRecord(mS.openDay, out);
}

void Tracker::dayRecord(int32_t day, DayRecord& out) const
{
    buildDay(day, out);
    out.provisional = true;
}

void Tracker::restore(const TrackerState& s)
{
    mS = s;
    mCount = 0;
    // The span's minutes come again from the ring, from F on.
    // (The UTC minute before F's: F's own minute may have been keyed a few seconds late.)
    if (mS.started && mS.frontierUtc >= 60u) {
        mS.lastUtc = (mS.frontierUtc / 60u) * 60u - 1u;
    }
    recompute();
}

} // namespace XEnergy
