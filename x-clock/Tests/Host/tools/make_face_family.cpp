/**
 * make_face_family: writes a pretend watch's shared folder for Hybrid Clock's simulator, in the real
 * formats (the link's encoder, X Training's TodayFile writer), dated to this machine's clock so the rim
 * always shows the current week.
 *
 *   make_face_family <SharedData dir> [scenario]
 *
 *   full    sessions Monday to yesterday, Streak at 4 a week with a training load, X Training's plan with a
 *           tempo session today, X Run's VO2max (last run five days ago)
 *   banked  as full, and a run today that counts (X Training has it done): the face says DONE
 *   plan    as full, no session yet: the plan's tempo is today's headline
 *   rest    as full, but today is a rest day in the plan and the next session is tomorrow
 *   ease    fatigue well above fitness, no plan
 *   easeplan fatigue well above fitness, and the plan has a tempo due today: the plan's session is the word
 *   status  as full but no plan: the week's count and form are the word
 *   engine  no plan, X Run's VO2max rose an hour ago
 *   race    the plan ends in three days
 *   closed  the week's goal (two sessions) is met
 *   fresh   fitness well above fatigue, no plan
 *   morning as status, and X Energy woke the wearer an hour ago: the gauge, and last night in the bottom row (F5)
 *   drained as status, and X Energy says Energy is 14: TIME FOR REST
 *   stale   as drained, but X Energy's file is two hours old: nothing of X Energy's is drawn
 *   charging as drained, but the watch was charging when X Energy wrote: the gauge's track only, no word
 *   empty   no shared folder at all (a watch where no HybridX app has run)
 *   bad     every family file is there and none of them reads
 *
 * The simulator and this tool must see the same TZ, or the days will not agree.
 */

#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <string>

#include "../Face/FaceFixtures.hpp"

namespace fs = std::filesystem;
using HybridXLink::Sport;
using XTraining::Kind;
using XTraining::TodayStatus;

namespace
{
void write(const fs::path& p, const std::string& text)
{
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary) << text;
}

int32_t localToday()
{
    const time_t now = std::time(nullptr);
    struct tm tm {};
    localtime_r(&now, &tm);
    return HybridClock::daysFromCivil(tm.tm_year + 1900, static_cast<uint32_t>(tm.tm_mon + 1),
                                      static_cast<uint32_t>(tm.tm_mday));
}

/// Sessions on every day of this week before @p today: a gym day, a short run, a long run, round again.
std::vector<HybridXLink::Entry> weekSoFar(int32_t monday, int32_t today)
{
    std::vector<HybridXLink::Entry> v;
    for (int32_t d = monday; d < today; ++d) {
        switch ((d - monday) % 3) {
            case 0:  v.push_back(Fx::session(d, Sport::Strength, 80, 35, 7 * 3600)); break;
            case 1:  v.push_back(Fx::session(d, Sport::Run, 40, 55, 6 * 3600 + 30 * 60)); break;
            default: v.push_back(Fx::session(d, Sport::Run, 60, 130, 17 * 3600)); break;
        }
    }
    return v;
}

Kind kindFor(int wday)
{
    switch (wday) {
        case 1: return Kind::Tempo;
        case 3: return Kind::Intervals;
        case 5: return Kind::Long;
        case 6: return Kind::Easy;
        default: return Kind::Rest;
    }
}

XTraining::TodayData plan(int32_t monday, int32_t today, bool sessionToday, bool restToday, int32_t endDay, bool doneToday)
{
    XTraining::TodayData d = Fx::planFile();
    d.start = HybridClock::yyyymmdd(monday - 28);
    d.end   = HybridClock::yyyymmdd(endDay);
    d.first = HybridClock::yyyymmdd(monday);
    d.last  = HybridClock::yyyymmdd(monday + 13);
    for (int32_t day = monday; day <= monday + 13 && day <= endDay; ++day) {   // the file holds no row past the plan's end
        Kind k = kindFor(HybridClock::weekdayOfDay(day));
        TodayStatus st = (day < today || (day == today && doneToday)) ? TodayStatus::Done : TodayStatus::ToCome;
        if (day == today) {
            k = restToday ? Kind::Rest : (sessionToday ? Kind::Tempo : k);
        }
        if (restToday && day == today + 1) {
            k = Kind::Long;
        }
        const char* what = k == Kind::Rest ? "" : (k == Kind::Tempo ? "20 min" : (k == Kind::Intervals ? "4 x 4 min" : "60 min"));
        const char* pace = k == Kind::Rest ? "" : (k == Kind::Tempo ? "4:16/km" : (k == Kind::Intervals ? "4:02/km" : "5:30/km"));
        Fx::addDay(d, day, k, st, what, pace);
    }
    return d;
}
} // namespace

int main(int argc, char** argv)
{
    if (argc < 2) {
        std::fprintf(stderr, "usage: make_face_family <SharedData dir> [full|banked|plan|rest|ease|easeplan|status|engine|race|closed|fresh|morning|drained|stale|charging|empty|bad]\n");
        return 2;
    }
    const fs::path root = argv[1];
    const std::string scen = argc > 2 ? argv[2] : "full";
    const fs::path hx = root / "HybridX";
    if (scen == "empty") {
        return 0;   // no folder at all
    }
    fs::create_directories(hx);
    if (scen == "bad") {
        for (const char* n : {"act_run.json", "act_workout.json", "streak_now.json", "training_today.json", "vo2max.json"}) {
            write(hx / n, "{\"garbage\":");
        }
        return 0;
    }

    const int32_t today  = localToday();
    const int32_t monday = today - HybridClock::weekdayOfDay(today);
    const uint32_t nowUtc = static_cast<uint32_t>(std::time(nullptr));

    auto entries = weekSoFar(monday, today);
    if (scen == "banked") {
        entries.push_back(Fx::session(today, Sport::Run, 35, 45, 0));   // at midnight: always "already happened"
    }
    // Run's sessions and the gym's, each in its own app's file.
    std::vector<HybridXLink::Entry> runs, gym;
    for (const auto& e : entries) {
        (e.sport == Sport::Strength ? gym : runs).push_back(e);
    }
    if (!runs.empty()) write(hx / "act_run.json", Fx::actText("HybridXRun", runs));
    if (!gym.empty())  write(hx / "act_workout.json", Fx::actText("HybridXWorkout", gym));

    uint8_t target = scen == "closed" ? 2 : 4;
    const bool figures = true;
    // The training load window: what Streak kept before its last save. A steady block (40 a day) keeps form near
    // zero; a heavy one (110 a day) leaves fatigue well above fitness; none leaves the legs fresh.
    uint32_t fit = 4000, fat = 4000;
    uint16_t daily = 40;
    if (scen == "ease" || scen == "easeplan") { daily = 110; fat = 6000; }
    if (scen == "fresh") { daily = 0; fat = 4000; }
    {
        HybridXLink::StreakNow s;
        s.day        = today;
        s.weekStart  = monday;
        s.target     = target;
        s.minMinutes = 10;
        s.streak     = 5;
        if (figures) {
            s.hasLoad = true;
            s.at      = static_cast<uint32_t>(monday) * 86400u;
            s.load.started     = true;
            s.load.firstDay    = today - 60;
            s.load.openStart   = today - 13;
            s.load.fitnessX100 = fit;
            s.load.fatigueX100 = fat;
            s.load.seeded      = true;
            // This week's days are left empty: its sessions are the ones Streak has not counted, and the face adds them.
            for (uint8_t i = 0; i < Streak::kOpenDays; ++i) {
                s.load.daily[i] = (s.load.openStart + i < monday) ? daily : 0;
            }
        }
        char buf[HybridXLink::kStreakNowMaxBytes + 64];
        const size_t n = HybridXLink::encodeStreakNow(s, buf, sizeof(buf));
        write(hx / "streak_now.json", std::string(buf, n));
    }

    const bool wantPlan = scen == "full" || scen == "banked" || scen == "plan" || scen == "rest" || scen == "race" || scen == "easeplan";
    if (wantPlan) {
        const int32_t endDay = scen == "race" ? today + 3 : today + 6 * 7;
        const bool sessionToday = scen != "rest";
        write(hx / "training_today.json", Fx::planText(plan(monday, today, sessionToday, scen == "rest", endDay, scen == "banked")));
    }

    const bool engine = scen == "engine";
    const uint32_t runUtc = engine ? nowUtc - 3600u : nowUtc - 5u * 86400u;
    char vo2[200];
    std::snprintf(vo2, sizeof(vo2), "{\"v\":2,\"vo2maxX10\":%d,\"runs\":5,\"utc\":%lu,\"beforeX10\":%d,\"trend\":[498,505,507,%d]}",
                  engine ? 517 : 507, static_cast<unsigned long>(runUtc), engine ? 507 : 505, engine ? 517 : 507);
    write(hx / "vo2max.json", vo2);

    // X Energy (F5), as its own encoder writes it, a minute ago (two hours ago when stale).
    if (scen == "morning" || scen == "drained" || scen == "stale" || scen == "charging") {
        const std::time_t t = static_cast<std::time_t>(nowUtc);
        std::tm lt{};
        localtime_r(&t, &lt);
        const int nowMin = lt.tm_hour * 60 + lt.tm_min;
        const uint32_t at = scen == "stale" ? nowUtc - 7200u : nowUtc - 60u;
        const int wake = scen == "morning" ? (nowMin >= 60 ? nowMin - 60 : 0) : 6 * 60 + 40;
        HybridXLink::EnergyNow e = Fx::energyNow(at, today, static_cast<uint16_t>(nowMin), scen == "morning" ? 84 : 14,
                                                 static_cast<uint16_t>(wake), 392, 480);
        e.charging = scen == "charging";
        e.hasNight = scen == "morning";   // the others: no night yet, so the bottom row is VO2max at any hour
        write(hx / "energy_now.json", Fx::energyText(e));
    }
    return 0;
}
