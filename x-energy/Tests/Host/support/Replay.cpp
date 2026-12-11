/**
 ******************************************************************************
 * @file    Replay.cpp
 * @brief   The probe's logs through X Energy's core (see the header).
 ******************************************************************************
 */

#include "Replay.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <dirent.h>
#include <fstream>
#include <map>
#include <sstream>

#include "Baselines.hpp"
#include "CivilDate.hpp"
#include "HostDataIo.hpp"
#include "Record.hpp"
#include "Recorder.hpp"
#include "TrainingLoad.hpp"

namespace XEnergyReplay
{

using namespace XEnergy;

namespace
{

std::vector<std::string> splitCsv(const std::string& line)
{
    std::vector<std::string> out;
    std::string cur;
    for (char c : line) {
        if (c == ',') {
            out.push_back(cur);
            cur.clear();
        } else if (c != '\r' && c != '\n') {
            cur += c;
        }
    }
    out.push_back(cur);
    return out;
}

bool num(const std::string& s, long& v)
{
    if (s.empty()) {
        return false;
    }
    char* end = nullptr;
    v = std::strtol(s.c_str(), &end, 10);
    return end != nullptr && *end == '\0';
}

/// "2026-11-24T22:59" to a day number and a minute of day.
bool localOf(const std::string& s, int32_t& day, uint16_t& minute)
{
    int y = 0, mo = 0, d = 0, h = 0, mi = 0;
    if (std::sscanf(s.c_str(), "%d-%d-%dT%d:%d", &y, &mo, &d, &h, &mi) != 5) {
        return false;
    }
    day = daysFromCivil(y, static_cast<uint32_t>(mo), static_cast<uint32_t>(d));
    minute = static_cast<uint16_t>(h * 60 + mi);
    return true;
}

std::string pct(uint8_t v)
{
    return std::to_string(v);
}

std::string tenths(int32_t x10)
{
    char t[24];
    const bool neg = x10 < 0;
    const int32_t a = neg ? -x10 : x10;
    std::snprintf(t, sizeof(t), "%s%d.%d", neg ? "-" : "", a / 10, a % 10);
    return t;
}

std::string hm(uint32_t minutes)
{
    char t[16];
    std::snprintf(t, sizeof(t), "%uh%02u", minutes / 60u, minutes % 60u);
    return t;
}

const char* driverText(Driver d)
{
    switch (d) {
        case Driver::None:       return "-";
        case Driver::NoNight:    return "no night";
        case Driver::ShortNight: return "short night";
        case Driver::HeartUp:    return "heart rate up";
        case Driver::SleepDebt:  return "sleep debt";
    }
    return "?";
}

const char* spellText(SpellKind k)
{
    switch (k) {
        case SpellKind::Nap:        return "nap";
        case SpellKind::Rest:       return "rest";
        case SpellKind::RaisedRest: return "raised HR at rest";
    }
    return "?";
}

} // namespace

std::string dateText(int32_t day)
{
    const CivilDate c = civilFromDays(day);
    char t[16];
    std::snprintf(t, sizeof(t), "%04d-%02u-%02u", static_cast<int>(c.year), static_cast<unsigned>(c.month),
                  static_cast<unsigned>(c.day));
    return t;
}

std::string clockText(uint16_t minuteOfDay)
{
    char t[8];
    std::snprintf(t, sizeof(t), "%02u:%02u", (minuteOfDay / 60u) % 24u, minuteOfDay % 60u);
    return t;
}

Loaded loadProbeLogs(const std::string& dir)
{
    Loaded out;
    std::vector<std::string> files;
    if (DIR* d = opendir(dir.c_str())) {
        while (dirent* e = readdir(d)) {
            const std::string name = e->d_name;
            if (name.rfind("min_2", 0) == 0 && name.size() > 4 && name.substr(name.size() - 4) == ".csv") {
                files.push_back(dir + "/" + name);
            }
        }
        closedir(d);
    }
    std::sort(files.begin(), files.end());
    std::map<uint32_t, Minute> byUtc;
    std::map<int32_t, uint16_t> rhr;
    for (const std::string& f : files) {
        std::ifstream in(f);
        std::string line;
        if (!std::getline(in, line)) {
            continue;
        }
        const std::vector<std::string> head = splitCsv(line);
        std::map<std::string, size_t> col;
        for (size_t i = 0; i < head.size(); ++i) {
            col[head[i]] = i;
        }
        auto get = [&](const std::vector<std::string>& r, const char* k) -> std::string {
            const auto it = col.find(k);
            return it != col.end() && it->second < r.size() ? r[it->second] : std::string();
        };
        while (std::getline(in, line)) {
            const std::vector<std::string> r = splitCsv(line);
            long utc = 0;
            Minute m;
            if (!num(get(r, "utc"), utc) || !localOf(get(r, "local"), m.day, m.minuteOfDay)) {
                continue;
            }
            m.utc = static_cast<uint32_t>(utc);
            long v = 0;
            if (num(get(r, "charging"), v) && v == 1) {
                m.flags |= kFlagCharging;
            }
            long accN = 0;
            num(get(r, "acc_n"), accN);
            std::vector<long> angles;
            for (int i = 0; i < 12; ++i) {
                long a = 0;
                if (num(get(r, ("ang" + std::to_string(i)).c_str()), a)) {
                    angles.push_back(a);
                }
            }
            long change = 0;
            if (accN > 0 && angles.size() >= 2 && num(get(r, "ang_change_x10"), change)) {
                long step = 0;
                for (size_t i = 1; i < angles.size(); ++i) {
                    step = std::max(step, std::labs(angles[i] - angles[i - 1]));
                }
                m.maxStepX10 = static_cast<uint16_t>(std::min(step, 0xFFFEL));
                m.changeX10 = static_cast<uint16_t>(std::min(change, 0xFFFEL));
                m.flags |= kFlagHasMotion;
            }
            long ok = 0, meanX10 = 0, trustX10 = 0, hmin = 0, hmax = 0;
            if (num(get(r, "hr_ok"), ok) && ok > 0 && num(get(r, "hr_mean_x10"), meanX10)) {
                m.hrAny = static_cast<uint8_t>(std::min((meanX10 + 5) / 10, 255L));
                m.flags |= kFlagHasHeart;
                if (num(get(r, "trust_mean_x10"), trustX10) && trustX10 >= 15) {
                    m.hrGood = m.hrAny;
                    if (num(get(r, "hr_min"), hmin)) {
                        m.hrGoodMin = static_cast<uint8_t>(std::min(hmin, 255L));
                    }
                }
                if (num(get(r, "hr_max"), hmax)) {
                    out.maxHr = std::max(out.maxHr, static_cast<int>(hmax));
                }
            }
            long t = 0;
            if (num(get(r, "temp_x100"), t)) {
                m.tempX10 = static_cast<int16_t>(t / 10);
            }
            long rx = 0;
            if (num(get(r, "rhr_x10"), rx) && rx > 0) {
                rhr[m.day] = static_cast<uint16_t>(rx);
            }
            byUtc[m.utc] = m;   // a part-row and its restart: the later wins
        }
    }
    // One minute per UTC minute, as the app's ring keeps them (Record.hpp): where the probe wrote a
    // part-row and the row after a charge or a restart in the same minute, the later wins (SL2).
    for (const auto& kv : byUtc) {
        if (!out.minutes.empty() && out.minutes.back().utc / 60u == kv.first / 60u) {
            out.minutes.back() = kv.second;
        } else {
            out.minutes.push_back(kv.second);
        }
    }
    for (const auto& kv : rhr) {
        out.kernelRhr.push_back(kv);
    }
    return out;
}

Loaded loadAppData(const std::string& appDir)
{
    Loaded out;
    out.restarts = false;
    XEnergyHost::DirDataIo io(appDir);
    uint8_t head[Ring::kHeaderBytes];
    if (!io.readAt(DataPath::kRing, 0, head, sizeof(head)) || !Ring::headerOk(head)) {
        return out;
    }
    std::vector<uint8_t> ring(Ring::kSlots * kRecordBytes);
    if (!io.readAt(DataPath::kRing, Ring::kHeaderBytes, ring.data(), ring.size())) {
        return out;
    }
    std::vector<Stored> all;
    for (uint32_t slot = 0; slot < Ring::kSlots; ++slot) {
        Stored s;
        if (decodeRecord(ring.data() + slot * kRecordBytes, s) && Ring::slotOf(s.minute.utc) == slot) {
            all.push_back(s);
        }
    }
    std::sort(all.begin(), all.end(), [](const Stored& a, const Stored& b) { return a.minute.utc < b.minute.utc; });
    for (const Stored& s : all) {
        out.minutes.push_back(s.minute);
        out.stored.push_back(s.settled ? s.label : Label::Unknown);
    }
    Recorder rec(io);
    TrackerState t;
    AppExtras x;
    if (rec.loadState(t, x) == StateLoad::Ok) {
        for (int k = 0; k < 5; ++k) {
            out.zoneTh[k] = x.zones[k];
        }
    }
    return out;
}

Result run(const Loaded& in, const EnergyConstants& c)
{
    Result r;
    r.minutes = in.minutes;
    r.constants = c;
    r.maxHr = in.maxHr;
    r.restarts = in.restarts;
    const size_t n = r.minutes.size();
    r.worn.assign(n, 0);
    r.inactive.assign(n, 0);
    r.labels.assign(n, Label::Unknown);
    r.energy.assign(n, 0);
    r.zone.assign(n, 0);
    if (n == 0) {
        return r;
    }
    const Minute* m = r.minutes.data();
    markWear(m, n, r.worn.data());
    markInactive(m, n, r.worn.data(), r.inactive.data());
    labelBase(n, r.worn.data(), r.labels.data());

    // Edwards' zones are 50-60, 60-70, 70-80, 80-90 and 90-100 % of maximum heart rate. The app
    // uses the watch's own thresholds; the replay takes the week's highest sample as the maximum.
    const bool watchZones = in.zoneTh[0] > 0;
    for (int k = 0; k < 5; ++k) {
        r.zoneTh[k] = watchZones ? in.zoneTh[k] : static_cast<uint8_t>((in.maxHr * (50 + 10 * k) + 50) / 100);
    }

    const int32_t first = m[0].day;
    const int32_t last = m[n - 1].day;
    auto lowerUtcIndex = [&](int32_t day, uint16_t minute) {
        size_t i = 0;
        while (i < n && (m[i].day < day || (m[i].day == day && m[i].minuteOfDay < minute))) {
            ++i;
        }
        return i;
    };

    Baselines base;
    std::vector<uint16_t> asleepHistory;
    std::map<int32_t, uint8_t> restingByDay;
    for (int32_t d = first; d <= last; ++d) {
        // The night that starts this evening: 18:00 to 14:00 tomorrow.
        const size_t a = lowerUtcIndex(d, 18 * 60);
        const size_t b = lowerUtcIndex(d + 1, 14 * 60);
        NightOut night;
        night.day = d;
        night.restingUsed = base.restingHr();
        night.baselineSleepX10 = base.sleepingHrX10();
        // Movement data in the small hours: without it there is nothing to find a night in.
        for (size_t i = a; i < b; ++i) {
            if (m[i].hasMotion() && m[i].day == d + 1 && m[i].minuteOfDay < 6 * 60) {
                night.motion = true;
                break;
            }
        }
        if (b > a) {
            const SleepWindow w = findMainSleep(m + a, b - a, r.worn.data() + a, r.inactive.data() + a,
                                                night.restingUsed);
            night.report = reportNight(m + a, b - a, r.worn.data() + a, r.inactive.data() + a, w);
            labelNight(m + a, b - a, r.worn.data() + a, r.inactive.data() + a, w, r.labels.data() + a);
        }
        if (night.report.found) {
            asleepHistory.push_back(night.report.asleepMin);
            const size_t k = asleepHistory.size() > 7 ? asleepHistory.size() - 7 : 0;
            night.debt7 = sleepDebt(asleepHistory.data() + k, asleepHistory.size() - k, 480);
            ReadinessInput ri;
            ri.night = true;
            ri.asleepMin = night.report.asleepMin;
            ri.lowest30X10 = night.report.lowest30X10;
            ri.baselineX10 = night.baselineSleepX10;
            ri.debt7Min = night.debt7;
            night.readiness = readiness(ri);
        } else {
            night.readiness = readiness(ReadinessInput{});
        }
        r.nights.push_back(night);

        // The day: its naps and rest, then its resting rate for tomorrow's baselines. Its nap
        // rule uses the sleeping baseline through last night, not tonight's: the app settles
        // the day with tonight, but cannot have known tonight while the day ran (SL2).
        const size_t da = lowerUtcIndex(d, 0);
        const size_t db = lowerUtcIndex(d + 1, 0);
        DayOut day;
        day.day = d;
        if (db > da) {
            Spell spells[32];
            const size_t ns = findSpells(m + da, db - da, r.worn.data() + da, r.inactive.data() + da,
                                         r.labels.data() + da, base.sleepingHr(), base.restingHr(), spells, 32);
            labelSpells(spells, ns, nullptr, r.labels.data() + da);
            for (size_t k = 0; k < ns; ++k) {
                Spell s = spells[k];
                s.first += da;
                s.last += da;
                day.spells.push_back(s);
            }
            day.restingX10 = dayRestingHrX10(m + da, db - da, r.worn.data() + da, r.labels.data() + da);
        }
        if (night.report.found) {
            base.addNight(night.report.lowest30X10, night.report.asleepMin, night.report.tempX10);
        }
        base.addDay(day.restingX10);
        restingByDay[d] = base.restingHr();
        r.days.push_back(day);
    }

    // Energy, minute by minute, with the resting baseline each day had. The probe's Off, Heart
    // and Heart 1 in 5 nights had no movement, so no sleep could charge it: the replay (not the
    // app) restarts Energy at its starting value at 08:00 after such a night.
    std::map<int32_t, bool> restartDay;
    for (const NightOut& night : r.nights) {
        if (!night.motion && in.restarts) {
            restartDay[night.day + 1] = true;
        }
    }
    EnergyModel model(c);
    uint8_t resting = 0;
    int32_t restartedFor = INT32_MIN;
    for (size_t i = 0; i < n; ++i) {
        const auto it = restingByDay.find(m[i].day - 1);
        resting = it != restingByDay.end() ? it->second : resting;
        if (restartDay.count(m[i].day) != 0 && m[i].minuteOfDay >= 8 * 60 && restartedFor != m[i].day) {
            model.set(c.start);
            restartedFor = m[i].day;
        }
        r.zone[i] = HybridXLink::loadZoneOf(m[i].hrAny, r.zoneTh, 5);
        model.step(r.labels[i], r.zone[i], m[i].hrGood, resting);
        r.energy[i] = model.thousandths();
    }
    // Energy at each night's ends, and each day's range.
    auto energyAt = [&](uint32_t utc) -> uint8_t {
        size_t i = 0;
        while (i + 1 < n && m[i + 1].utc <= utc) {
            ++i;
        }
        return static_cast<uint8_t>((r.energy[i] + 500) / 1000);
    };
    for (NightOut& night : r.nights) {
        if (night.report.found) {
            night.energyBed = energyAt(night.report.startUtc - 60u);
            night.energyWake = energyAt(night.report.endUtc - 60u);
        }
    }
    for (DayOut& day : r.days) {
        bool any = false;
        int32_t lo = 0, hi = 0, end = 0;
        for (size_t i = 0; i < n; ++i) {
            if (m[i].day != day.day || r.labels[i] == Label::Unknown) {
                continue;
            }
            if (!any) {
                lo = hi = r.energy[i];
                any = true;
            }
            lo = std::min(lo, r.energy[i]);
            hi = std::max(hi, r.energy[i]);
            end = r.energy[i];
        }
        day.any = any;
        day.energyMin = static_cast<uint8_t>((lo + 500) / 1000);
        day.energyMax = static_cast<uint8_t>((hi + 500) / 1000);
        day.energyEnd = static_cast<uint8_t>((end + 500) / 1000);
    }

    // Regularity over every whole day there is, and the spread of bed and wake times. A day
    // enters only if 80 % of its minutes are known (maskSparseDay).
    const size_t days = static_cast<size_t>(last - first + 1);
    std::vector<uint8_t> states(days * 1440u, kStateUnknown);
    for (size_t i = 0; i < n; ++i) {
        const size_t slot = static_cast<size_t>(m[i].day - first) * 1440u + m[i].minuteOfDay;
        if (slot < states.size()) {
            states[slot] = stateOf(r.labels[i]);
        }
    }
    for (size_t d = 0; d < days; ++d) {
        maskSparseDay(states.data() + d * 1440u);
    }
    r.sri = sleepRegularityIndex(states.data(), days);
    std::vector<uint16_t> beds, wakes;
    for (const NightOut& night : r.nights) {
        if (night.report.found) {
            beds.push_back(night.report.startMinute);
            wakes.push_back(night.report.endMinute);
        }
    }
    r.bedSpread = clockSpreadMin(beds.data(), beds.size());
    r.wakeSpread = clockSpreadMin(wakes.data(), wakes.size());
    return r;
}

Agreement storedAgreement(const Loaded& in, const Result& r)
{
    Agreement a;
    for (size_t i = 0; i < in.stored.size() && i < r.labels.size(); ++i) {
        if (in.stored[i] != Label::Unknown) {
            ++a.settled;
            a.same += in.stored[i] == r.labels[i] ? 1u : 0u;
        }
    }
    return a;
}

std::string markdown(const Result& r, const char* appFolder)
{
    std::ostringstream o;
    if (appFolder != nullptr) {
        o << "# X Energy: an app's Data folder through the core\n\n";
        o << "Generated by `energy_replay --data` from `" << appFolder
          << "` (the app's minutes.bin, replayed as the batch core reads it).\n\n";
    } else {
        o << "# X Energy: the probe week through the SL1 core\n\n";
        o << "Generated by `energy_replay` from `Tests/Host/fixtures/probe-week` (Jon's Energy Probe logs, "
             "24 November to 5 December 2026). Golden: a change here is a change in what the app would say.\n\n";
    }
    if (r.maxHr > 0) {
        o << "Heart-rate zones (Edwards: 50/60/70/80/90 % of the week's highest sample, " << r.maxHr << " bpm): ";
    } else {
        o << "Heart-rate zones (the watch's own): ";
    }
    for (int k = 0; k < 5; ++k) {
        o << static_cast<int>(r.zoneTh[k]) << (k < 4 ? ", " : ".\n\n");
    }
    const EnergyConstants& c = r.constants;
    o << "Energy constants, a minute: asleep or napping, " << c.sleepRate << " + " << c.sleepRatePerBpm
      << " per bpm below resting (cap " << c.sleepBpmCap << ", " << c.sleepNoHrBpm
      << " assumed without HR) hundred-thousandths of the gap to 100; in thousandths of a point, rest +"
      << c.restCharge << "; awake -" << c.awakeDrain << "; awake in the night -" << c.nightAwakeDrain
      << "; effort -" << c.zoneDrain << " per zone; raised HR at rest -" << c.raisedDrain << " more; below "
      << c.drainKnee / 1000 << ", every drain scaled by Energy / " << c.drainKnee / 1000 << "; start "
      << c.start / 1000 << ".\n\n";

    o << "## Nights\n\n";
    o << "| Night | Asleep | Woke | Time asleep | Awake in night | Wakings | Efficiency | Sleeping HR | Lowest 30 min | "
         "On 40 bpm | Temp | Energy bed > wake | Readiness | Driver |\n";
    o << "|---|---|---|---|---|---|---|---|---|---|---|---|---|---|\n";
    for (const NightOut& nt : r.nights) {
        o << "| " << dateText(nt.day) << " | ";
        if (!nt.report.found) {
            o << (nt.motion ? "no sleep found"
                            : (r.restarts ? "no movement data (Energy restarts at 50 at 08:00)" : "no movement data"))
              << " | | | | | | | | | | | | |\n";
            continue;
        }
        const NightReport& rp = nt.report;
        o << clockText(rp.startMinute) << " | " << clockText(rp.endMinute) << " | " << hm(rp.asleepMin) << " | "
          << rp.wasoMin << " min | " << static_cast<int>(rp.awakenings) << " | " << pct(rp.efficiencyPct) << " % | "
          << (rp.sleepHrX10 ? tenths(rp.sleepHrX10) : "-") << " | "
          << (rp.lowest30X10 ? tenths(rp.lowest30X10) : "-") << " | " << rp.floorMin << " min | "
          << (rp.tempX10 != kNoTemp ? tenths(rp.tempX10) : "-") << " | " << static_cast<int>(nt.energyBed) << " > "
          << static_cast<int>(nt.energyWake) << " | "
          << (nt.readiness.valid ? std::to_string(nt.readiness.score) : "-") << " | "
          << driverText(nt.readiness.driver) << " |\n";
    }
    o << "\n## Days\n\n";
    o << "| Day | Resting HR | Energy low / high / at midnight | Naps, rest and raised heart rate (20 min or more shown) |\n";
    o << "|---|---|---|---|\n";
    for (const DayOut& d : r.days) {
        o << "| " << dateText(d.day) << " | " << (d.restingX10 ? tenths(d.restingX10) : "-") << " | ";
        if (d.any) {
            o << static_cast<int>(d.energyMin) << " / " << static_cast<int>(d.energyMax) << " / "
              << static_cast<int>(d.energyEnd);
        } else {
            o << "-";
        }
        o << " | ";
        bool firstSpell = true;
        for (const Spell& s : d.spells) {
            if (s.kind == SpellKind::Rest && s.minutes < 20) {
                continue;
            }
            o << (firstSpell ? "" : "; ") << spellText(s.kind) << " " << clockText(r.minutes[s.first].minuteOfDay)
              << " " << s.minutes << " min at " << static_cast<int>(s.hr);
            firstSpell = false;
        }
        o << " |\n";
    }
    o << "\n## Regularity\n\n";
    o << "Sleep Regularity Index over the whole period: "
      << (r.sri == INT16_MIN ? std::string("-") : std::to_string(r.sri))
      << " (Phillips 2017; only days with 80 % of their minutes known, so the probe's nights without movement "
         "leave few pairs). Spread of sleep onsets "
      << r.bedSpread << " min, of wake times " << r.wakeSpread << " min.\n";
    return o.str();
}

std::string minutesCsv(const Result& r)
{
    std::ostringstream o;
    o << "utc,local,label,worn,inactive,hr_good,hr_any,max_step_x10,zone,energy_x10\n";
    for (size_t i = 0; i < r.minutes.size(); ++i) {
        const Minute& m = r.minutes[i];
        o << m.utc << "," << dateText(m.day) << "T" << clockText(m.minuteOfDay) << "," << labelCode(r.labels[i]) << ","
          << static_cast<int>(r.worn[i]) << "," << static_cast<int>(r.inactive[i]) << ","
          << static_cast<int>(m.hrGood) << "," << static_cast<int>(m.hrAny) << ","
          << (m.maxStepX10 == kNone16 ? std::string() : std::to_string(m.maxStepX10)) << ","
          << static_cast<int>(r.zone[i]) << "," << (r.energy[i] + 50) / 100 << "\n";
    }
    return o.str();
}

} // namespace XEnergyReplay
