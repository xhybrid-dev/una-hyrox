/**
 ******************************************************************************
 * @file    Recorder.cpp
 * @brief   X Energy's files (see the header).
 ******************************************************************************
 */

#include "Recorder.hpp"

#include <cstdio>
#include <cstring>

#include "CivilDate.hpp"
#include "Morning.hpp"

namespace XEnergy
{

const char* const kEventsCsvHeader   = "utc,event,a,b\n";
const char* const kCheckInsCsvHeader = "utc,feel,tags\n";

namespace
{
bool follows(uint32_t prevUtc, uint32_t utc)
{
    return utc / 60u == prevUtc / 60u + 1u;
}
} // namespace

bool Recorder::openRing()
{
    uint8_t head[Ring::kHeaderBytes];
    if (mIo.readAt(DataPath::kRing, 0, head, sizeof(head)) && Ring::headerOk(head)) {
        return true;
    }
    // New, or not ours: every slot empty, then the header.
    std::memset(mSettled, 0, sizeof(mSettled));
    bool ok = true;
    for (uint32_t off = Ring::kHeaderBytes; ok && off < Ring::kFileBytes; off += sizeof(mSettled)) {
        const uint32_t left = Ring::kFileBytes - off;
        ok = mIo.writeAt(DataPath::kRing, off, mSettled, left < sizeof(mSettled) ? left : sizeof(mSettled));
    }
    Ring::writeHeader(head);
    ok = ok && mIo.writeAt(DataPath::kRing, 0, head, sizeof(head));
    mSettledN = 0;
    if (!ok) {
        error(kFileRing);
    }
    return ok;
}

bool Recorder::writeRecords(uint32_t firstUtc, const uint8_t* bytes, size_t count)
{
    // A run of minutes in consecutive slots, split where the ring wraps.
    const uint32_t slot = Ring::slotOf(firstUtc);
    const size_t first = Ring::kSlots - slot < count ? Ring::kSlots - slot : count;
    bool ok = mIo.writeAt(DataPath::kRing, Ring::offsetOf(firstUtc), bytes, first * kRecordBytes);
    if (ok && first < count) {
        ok = mIo.writeAt(DataPath::kRing, Ring::kHeaderBytes, bytes + first * kRecordBytes,
                         (count - first) * kRecordBytes);
    }
    return ok;
}

void Recorder::minuteAdded(const Minute& m)
{
    if (mRawN >= kRawMax) {
        flush();
    }
    if (mRawN < kRawMax) {
        mRaw[mRawN++] = m;
    }
    mLastUtc = m.utc;
}

bool Recorder::flushSettled()
{
    if (mSettledN == 0) {
        return true;
    }
    const bool ok = writeRecords(mSettledFirst, mSettled, mSettledN);
    mSettledN = 0;
    if (!ok) {
        error(kFileRing);
    }
    return ok;
}

bool Recorder::flush()
{
    bool ok = flushSettled();
    // Raw minutes, in runs of consecutive slots; any already written settled is skipped.
    uint8_t run[kRawMax * kRecordBytes];
    size_t i = 0;
    while (i < mRawN) {
        if (mRaw[i].utc <= mLastSettledUtc) {
            ++i;
            continue;
        }
        size_t n = 0;
        const uint32_t firstUtc = mRaw[i].utc;
        uint32_t prev = 0;
        while (i < mRawN && (n == 0 || follows(prev, mRaw[i].utc))) {
            Stored s;
            s.minute = mRaw[i];
            encodeRecord(s, run + n * kRecordBytes);
            prev = mRaw[i].utc;
            ++n;
            ++i;
        }
        if (!writeRecords(firstUtc, run, n)) {
            ok = false;
            error(kFileRing);
        }
    }
    mRawN = 0;
    if (mEventsLen > 0) {
        if (mIo.append(DataPath::kEvents, kEventsCsvHeader, mEvents, mEventsLen)) {
            mEventsLen = 0;
        } else {
            ok = false;
            ++mErrors;   // kept, and tried again next time
        }
    }
    return ok;
}

void Recorder::minuteSettled(const Minute& m, Label label, int32_t energy)
{
    if (mSettledN > 0 && (mSettledN >= kSettledMax || !follows(mSettledNext - 60u, m.utc))) {
        flushSettled();
    }
    Stored s;
    s.minute = m;
    s.label = label;
    s.energy = static_cast<uint8_t>((energy + 500) / 1000);
    s.settled = true;
    if (mSettledN == 0) {
        mSettledFirst = m.utc;
    }
    encodeRecord(s, mSettled + mSettledN * kRecordBytes);
    ++mSettledN;
    mSettledNext = m.utc + 60u;
    mLastSettledUtc = m.utc;
    mLastUtc = m.utc > mLastUtc ? m.utc : mLastUtc;
}

void Recorder::nightSettled(const NightRecord& r)
{
    mHistory.add(briefOf(r));
    char line[256];
    const size_t n = nightCsvLine(r, line, sizeof(line));
    if (n == 0 || !mIo.append(DataPath::kNights, kNightsCsvHeader, line, n)) {
        error(kFileNights);
    }
    event(mLastUtc, "night", static_cast<int32_t>(yyyymmdd(r.day)), r.report.found ? r.report.asleepMin : -1);
}

void Recorder::daySettled(const DayRecord& r)
{
    mHistory.add(briefOf(r));
    char line[640];
    const size_t n = dayCsvLine(r, line, sizeof(line));
    if (n == 0 || !mIo.append(DataPath::kDays, kDaysCsvHeader, line, n)) {
        error(kFileDays);
    }
}

void Recorder::forced(uint32_t fromUtc, uint32_t toUtc)
{
    event(toUtc, "forced", static_cast<int32_t>((toUtc - fromUtc) / 60u), 0);
}

void Recorder::event(uint32_t utc, const char* kind, int32_t a, int32_t b)
{
    char line[80];
    const int n = std::snprintf(line, sizeof(line), "%lu,%s,%ld,%ld\n", static_cast<unsigned long>(utc),
                                kind != nullptr ? kind : "", static_cast<long>(a), static_cast<long>(b));
    if (n <= 0 || static_cast<size_t>(n) >= sizeof(line)) {
        return;
    }
    if (mEventsLen + static_cast<size_t>(n) >= kEventBuf) {
        if (mIo.append(DataPath::kEvents, kEventsCsvHeader, mEvents, mEventsLen)) {
            mEventsLen = 0;
        } else {
            mEventsLen = 0;   // the oldest lines go rather than the newest
            ++mErrors;
        }
    }
    std::memcpy(mEvents + mEventsLen, line, static_cast<size_t>(n));
    mEventsLen += static_cast<size_t>(n);
}

bool Recorder::checkIn(const CheckIn& c)
{
    char line[48];
    const size_t n = formatCheckIn(c, line, sizeof(line));
    if (n == 0) {
        return false;
    }
    if (!mIo.append(DataPath::kCheckIns, kCheckInsCsvHeader, line, n)) {
        error(kFileCheckIns);
        return false;
    }
    return true;
}

bool Recorder::saveState(const TrackerState& t, const AppExtras& x)
{
    const size_t n = encodeState(t, mHistory, x, mState, sizeof(mState));
    if (n == 0 || !mIo.replace(DataPath::kState, mState, n)) {
        error(kFileState);
        return false;
    }
    return true;
}

StateLoad Recorder::loadState(TrackerState& t, AppExtras& x)
{
    size_t len = 0;
    if (!mIo.readAll(DataPath::kState, mState, sizeof(mState), len)) {
        len = 0;
    }
    const StateLoad primary = decodeState(mState, len, t, mHistory, x);
    if (primary == StateLoad::Ok) {
        return primary;
    }
    // A reset between the safe replace's renames leaves only the previous copy.
    len = 0;
    if (mIo.readAll(DataPath::kStateBak, mState, sizeof(mState), len) &&
        decodeState(mState, len, t, mHistory, x) == StateLoad::Ok) {
        event(mLastUtc, "state_backup", static_cast<int32_t>(primary), 0);
        return StateLoad::Ok;
    }
    decodeState(nullptr, 0, t, mHistory, x);   // empty again
    return primary;
}

bool Recorder::readMinute(uint32_t utc, Stored& out)
{
    uint8_t buf[kRecordBytes];
    return mIo.readAt(DataPath::kRing, Ring::offsetOf(utc), buf, sizeof(buf)) && decodeRecord(buf, out) &&
           Ring::isMinute(out, utc);
}

size_t Recorder::dayStates(int32_t day, int16_t offsetMin, uint8_t* states)
{
    std::memset(states, kStateUnknown, 1440);
    if (day < 0) {
        return 0;
    }
    // Local midnight in UTC, less two hours; then 28 hours of slots.
    const int64_t midnight = static_cast<int64_t>(day) * 86400 - static_cast<int64_t>(offsetMin) * 60;
    const int64_t from = midnight - 7200;
    if (from < 0 || from + 28 * 3600 > static_cast<int64_t>(UINT32_MAX)) {
        return 0;
    }
    uint32_t utc = static_cast<uint32_t>(from) / 60u * 60u;
    uint32_t left = 28u * 60u;
    size_t found = 0;
    constexpr size_t kChunk = 32;
    uint8_t buf[kChunk * kRecordBytes];
    while (left > 0) {
        const uint32_t slot = Ring::slotOf(utc);
        uint32_t n = Ring::kSlots - slot;
        n = n < kChunk ? n : static_cast<uint32_t>(kChunk);
        n = n < left ? n : left;
        if (mIo.readAt(DataPath::kRing, Ring::offsetOf(utc), buf, n * kRecordBytes)) {
            for (uint32_t k = 0; k < n; ++k) {
                Stored s;
                const uint32_t at = utc + k * 60u;
                if (decodeRecord(buf + k * kRecordBytes, s) && Ring::isMinute(s, at) && s.settled &&
                    s.minute.day == day && s.minute.minuteOfDay < 1440) {
                    states[s.minute.minuteOfDay] = stateOf(s.label);
                    ++found;
                }
            }
        }
        utc += n * 60u;
        left -= n;
    }
    return found;
}

void Recorder::error(int32_t file)
{
    ++mErrors;
    event(mLastUtc, "write_error", file, static_cast<int32_t>(mErrors));
}

} // namespace XEnergy
