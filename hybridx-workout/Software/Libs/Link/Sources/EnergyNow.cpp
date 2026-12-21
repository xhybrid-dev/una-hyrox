/**
 ******************************************************************************
 * @file    EnergyNow.cpp
 * @brief   X Energy's figures for the family (see the header).
 ******************************************************************************
 */

#include "EnergyNow.hpp"

#include <cstring>

#include "SDK/JSON/JsonStreamReader.hpp"
#include "SDK/JSON/JsonStreamWriter.hpp"

namespace HybridXLink
{

namespace
{

constexpr int64_t kMaxDay    = 50000;   // days since 1970: 2100 is about 47,500
constexpr int64_t kMinutes   = 1440;

bool readInt(const SDK::JsonStreamReader& r, const char* query, int64_t min, int64_t max, int64_t& out)
{
    int64_t v = 0;
    if (!r.get(query, v) || v < min || v > max) {
        return false;
    }
    out = v;
    return true;
}

bool inRange(const EnergyNow& e)
{
    if (e.day < 0 || e.day > kMaxDay || e.minute >= kMinutes || e.energyX10 > 1000 ||
        e.state >= kEnergyStateCount || e.learnNights > 3) {
        return false;
    }
    if (e.needMin != 0 && (e.needMin < kEnergyNeedMinMin || e.needMin > kEnergyNeedMinMax)) {
        return false;
    }
    if (e.hasNight && (e.nightDay < 0 || e.nightDay > kMaxDay || e.bedMinute >= kMinutes ||
                       e.wakeMinute >= kMinutes || e.asleepMin > kMinutes || e.wakeEnergyX10 > 1000)) {
        return false;
    }
    if (e.hasReadiness && (e.readinessDay < 0 || e.readinessDay > kMaxDay || e.readiness > 100 ||
                           e.driver >= kEnergyDriverCount)) {
        return false;
    }
    return true;
}

}  // namespace

size_t encodeEnergyNow(const EnergyNow& e, char* buf, size_t cap)
{
    if (buf == nullptr || cap == 0) {
        return 0;
    }
    buf[0] = '\0';
    if (!inRange(e)) {
        return 0;
    }
    SDK::JsonStreamWriter w(buf, cap);
    w.startMap();
    w.add("v", static_cast<uint8_t>(1));
    w.add("utc", e.utc);
    w.add("day", static_cast<uint32_t>(e.day));
    w.add("min", e.minute);
    w.add("e", e.energyX10);
    w.add("lab", e.state);
    w.add("chg", static_cast<uint8_t>(e.charging ? 1 : 0));
    w.add("ln", e.learnNights);
    if (e.needMin != 0) {
        w.add("need", e.needMin);
    }
    if (e.hasNight) {
        w.startArray("n");
        w.add(static_cast<uint32_t>(e.nightDay));
        w.add(e.bedMinute);
        w.add(e.wakeMinute);
        w.add(e.asleepMin);
        w.add(e.wakeEnergyX10);
        w.add(static_cast<uint8_t>(e.nightSettled ? 1 : 0));
        w.endArray();
    }
    if (e.hasReadiness) {
        w.startArray("r");
        w.add(static_cast<uint32_t>(e.readinessDay));
        w.add(e.readiness);
        w.add(e.driver);
        w.add(static_cast<uint8_t>(e.soFar ? 1 : 0));
        w.endArray();
    }
    w.endMap();
    if (w.isError()) {
        buf[0] = '\0';
        return 0;
    }
    return std::strlen(buf);
}

bool decodeEnergyNow(const char* text, size_t len, EnergyNow& out)
{
    out = EnergyNow{};
    if (text == nullptr || len == 0) {
        return false;
    }
    SDK::JsonStreamReader r(text, len);
    if (!r.validate()) {
        return false;
    }
    EnergyNow e;
    int64_t v = 0;
    if (!readInt(r, "v", 1, 1, v)) {
        return false;
    }
    bool ok = readInt(r, "utc", 0, 0xFFFFFFFFll, v);
    e.utc = static_cast<uint32_t>(v);
    ok = ok && readInt(r, "day", 0, kMaxDay, v);
    e.day = static_cast<int32_t>(v);
    ok = ok && readInt(r, "min", 0, kMinutes - 1, v);
    e.minute = static_cast<uint16_t>(v);
    ok = ok && readInt(r, "e", 0, 1000, v);
    e.energyX10 = static_cast<uint16_t>(v);
    ok = ok && readInt(r, "lab", 0, kEnergyStateCount - 1, v);
    e.state = static_cast<uint8_t>(v);
    ok = ok && readInt(r, "chg", 0, 1, v);
    e.charging = v != 0;
    ok = ok && readInt(r, "ln", 0, 3, v);
    e.learnNights = static_cast<uint8_t>(v);
    if (!ok) {
        return false;
    }

    // Each optional part is all or nothing, on its own.
    if (readInt(r, "need", kEnergyNeedMinMin, kEnergyNeedMinMax, v)) {
        e.needMin = static_cast<uint16_t>(v);
    }
    size_t n = 0;
    if (r.getArrayLength("n", n) && n == 6) {
        int64_t day = 0, bed = 0, wake = 0, asleep = 0, ew = 0, settled = 0;
        if (readInt(r, "n[0]", 0, kMaxDay, day) && readInt(r, "n[1]", 0, kMinutes - 1, bed) &&
            readInt(r, "n[2]", 0, kMinutes - 1, wake) && readInt(r, "n[3]", 0, kMinutes, asleep) &&
            readInt(r, "n[4]", 0, 1000, ew) && readInt(r, "n[5]", 0, 1, settled)) {
            e.hasNight      = true;
            e.nightDay      = static_cast<int32_t>(day);
            e.bedMinute     = static_cast<uint16_t>(bed);
            e.wakeMinute    = static_cast<uint16_t>(wake);
            e.asleepMin     = static_cast<uint16_t>(asleep);
            e.wakeEnergyX10 = static_cast<uint16_t>(ew);
            e.nightSettled  = settled != 0;
        }
    }
    size_t rn = 0;
    if (r.getArrayLength("r", rn) && rn == 4) {
        int64_t day = 0, value = 0, driver = 0, soFar = 0;
        if (readInt(r, "r[0]", 0, kMaxDay, day) && readInt(r, "r[1]", 0, 100, value) &&
            readInt(r, "r[2]", 0, kEnergyDriverCount - 1, driver) && readInt(r, "r[3]", 0, 1, soFar)) {
            e.hasReadiness = true;
            e.readinessDay = static_cast<int32_t>(day);
            e.readiness    = static_cast<uint8_t>(value);
            e.driver       = static_cast<uint8_t>(driver);
            e.soFar        = soFar != 0;
        }
    }
    out = e;
    return true;
}

bool energyNowDiffers(const EnergyNow& a, const EnergyNow& b)
{
    if (a.energyX10 != b.energyX10 || a.state != b.state || a.charging != b.charging ||
        a.learnNights != b.learnNights || a.needMin != b.needMin || a.hasNight != b.hasNight ||
        a.hasReadiness != b.hasReadiness) {
        return true;
    }
    if (a.hasNight && (a.nightDay != b.nightDay || a.bedMinute != b.bedMinute || a.wakeMinute != b.wakeMinute ||
                       a.asleepMin != b.asleepMin || a.wakeEnergyX10 != b.wakeEnergyX10 ||
                       a.nightSettled != b.nightSettled)) {
        return true;
    }
    if (a.hasReadiness && (a.readinessDay != b.readinessDay || a.readiness != b.readiness ||
                           a.driver != b.driver || a.soFar != b.soFar)) {
        return true;
    }
    return false;
}

bool energyFresh(const EnergyNow& e, uint32_t nowUtc)
{
    if (nowUtc == 0 || e.utc == 0) {
        return false;
    }
    if (e.utc > nowUtc) {
        return e.utc - nowUtc <= kEnergyNowAheadSec;
    }
    return nowUtc - e.utc <= kEnergyNowMaxAgeSec;
}

EnergyFigures energyFigures(const EnergyNow& e, uint32_t nowUtc, int32_t today)
{
    EnergyFigures f;
    if (!energyFresh(e, nowUtc)) {
        return f;
    }
    f.hasEnergy = true;
    f.energy    = energyPoints(e.energyX10);
    f.state     = e.state;
    f.charging  = e.charging;
    if (e.hasReadiness && e.readinessDay == today) {
        f.hasReadiness = true;
        f.readiness    = e.readiness;
        f.driver       = e.driver;
    }
    return f;
}

EnergyFigures energyFiguresFromText(const char* text, size_t len, uint32_t nowUtc, int32_t today)
{
    EnergyNow e;
    if (text == nullptr || !decodeEnergyNow(text, len, e)) {
        return EnergyFigures{};
    }
    return energyFigures(e, nowUtc, today);
}

void energyAtStart(const EnergyFigures& f, EnergySession& s)
{
    s = EnergySession{};
    if (f.hasEnergy) {
        s.energyStart = f.energy;
    }
    if (f.hasReadiness) {
        s.readiness = f.readiness;
    }
}

void energyAtEnd(const EnergyFigures& f, EnergySession& s)
{
    s.energyEnd = f.hasEnergy ? f.energy : kEnergyFieldNone;
    if (s.readiness == kEnergyFieldNone && f.hasReadiness) {
        s.readiness = f.readiness;
    }
}

const char* energyStateWord(uint8_t state, bool charging)
{
    if (charging) {
        return "Charging";
    }
    switch (static_cast<EnergyState>(state)) {
        case EnergyState::Unknown:      return "No data";
        case EnergyState::OffWrist:     return "Off the wrist";
        case EnergyState::Asleep:       return "Asleep";
        case EnergyState::AwakeInNight: return "Awake";
        case EnergyState::Nap:          return "Napping";
        case EnergyState::Rest:         return "Resting";
        case EnergyState::RaisedRest:   return "Heart rate up";
        case EnergyState::Awake:        return "Awake";
    }
    return "";
}

const char* energyDriverWord(uint8_t driver)
{
    switch (static_cast<EnergyDriver>(driver)) {
        case EnergyDriver::None:       return "";
        case EnergyDriver::NoNight:    return "No night found";
        case EnergyDriver::ShortNight: return "Short night";
        case EnergyDriver::HeartUp:    return "Sleep heart rate up";
        case EnergyDriver::SleepDebt:  return "Sleep debt";
    }
    return "";
}

}  // namespace HybridXLink
