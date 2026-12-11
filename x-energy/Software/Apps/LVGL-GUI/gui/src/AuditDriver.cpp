/**
 ******************************************************************************
 * @file    AuditDriver.cpp
 * @brief   The simulator's text-fit audit run (see the header).
 ******************************************************************************
 */

#include "gui/AuditDriver.hpp"

#if defined(SIMULATOR)

#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unistd.h>

#include "lvgl.h"

#include "CheckIn.hpp"
#include "Day.hpp"
#include "Minute.hpp"
#include "Morning.hpp"

#include "SDK/GUI/Button.hpp"

#include "gui/Audit.hpp"
#include "gui/model/Model.hpp"
#include "gui/screens/Screen.hpp"
#include "gui/screens/ScreenManager.hpp"

namespace AuditDriver
{

namespace
{
using namespace CustomMessage;
using XEnergy::Driver;
using XEnergy::Label;
using XEnergy::SpellKind;

constexpr uint32_t kTickMs  = 250;
constexpr int32_t  kWideDay = 22427;   ///< Wed 28 May 2031: the widest date

Model* sModel    = nullptr;
int    sStep     = 0;
int    sProblems = 0;

namespace Btn = SDK::GUI::Button;

void key(uint8_t code)
{
    Screen* s = ScreenManager::instance().screen();
    if (s) {
        s->onKey(code);
    }
}

void go(ScreenId id)
{
    ScreenManager::instance().goTo(id);
}

// ---- Home ----

HomeData home(uint8_t flags, uint8_t energy, Label label, uint8_t learn)
{
    HomeData h;
    h.valid = 1;
    h.flags = flags;
    h.energy = energy;
    h.label = static_cast<uint8_t>(label);
    h.learnNights = learn;
    h.minuteOfDay = 23 * 60 + 59;
    for (uint8_t i = 0; i < kCurvePoints; ++i) {
        h.curve[i] = (i % 37 == 5) ? kNoPoint : static_cast<uint8_t>((i * 7) % 101);
    }
    return h;
}

constexpr uint8_t kOk = kHomeStarted | kHomeClockOk;

// ---- Last night ----

NightData night(uint8_t flags, uint16_t asleep, uint16_t need, uint8_t learn, Driver driver)
{
    NightData n;
    n.valid = 1;
    n.day = kWideDay;
    n.flags = flags;
    n.startMinute = 23 * 60 + 59;
    n.endMinute = 23 * 60 + 58;
    n.asleepMin = asleep;
    n.needMin = need;
    n.wasoMin = 23 * 60 + 59;
    n.sleepHrX10 = 2550;
    n.lowest30X10 = 2550;
    n.normalX10 = 2550;
    n.floorMin = 23 * 60 + 59;
    n.tempX10 = -255;
    n.tempNormX10 = 255;
    n.debt7 = 69 * 60 + 59;
    n.awakenings = 255;
    n.efficiencyPct = 100;
    n.readiness = 100;
    n.driver = static_cast<uint8_t>(driver);
    n.energyBed = 100;
    n.energyWake = 100;
    n.learnNights = learn;
    return n;
}

// ---- Today ----

TodayData today(uint8_t learn, uint8_t feel, uint8_t spells)
{
    TodayData t;
    t.valid = 1;
    t.day = kWideDay;
    t.flags = kTodayAny | kTodaySinceWake | (feel ? kTodayCheckIn : 0);
    t.energyMin = 100;
    t.energyMax = 100;
    t.restingX10 = 2550;
    t.restingNormX10 = 2550;
    t.napMin = 23 * 60 + 59;
    t.restMin = 23 * 60 + 59;
    t.raisedMin = 23 * 60 + 59;
    t.learnNights = learn;
    t.feel = feel;
    t.tags = XEnergy::kTagAll;
    t.checkInMinute = 23 * 60 + 59;
    t.spellCount = spells;
    t.spellTotal = spells;
    for (uint8_t i = 0; i < spells && i < TodayData::kSpells; ++i) {
        t.spells[i].startMinute = 23 * 60 + 59;
        t.spells[i].minutes = 23 * 60 + 59;
        t.spells[i].kind = static_cast<uint8_t>(i % 3 == 2 ? SpellKind::RaisedRest
                                                            : (i % 3 == 1 ? SpellKind::Rest : SpellKind::Nap));
        t.spells[i].hr = 255;
    }
    return t;
}

// ---- Trends ----

TrendsData trends(uint8_t nights)
{
    TrendsData t;
    t.valid = 1;
    t.lastDay = kWideDay;
    t.needMin = 9 * 60 + 45;
    t.normalX10 = 2550;
    t.nights = nights;
    const uint8_t from = static_cast<uint8_t>(TrendsData::kNights - nights);
    for (uint8_t i = 0; i < nights; ++i) {
        t.asleepMin[from + i] = static_cast<uint16_t>(i % 4 == 3 ? 0 : 23 * 60 + 59 - i * 60);
        t.lowest30X10[from + i] = static_cast<uint16_t>(i % 5 == 4 ? 0 : 2550 - i * 10);
        t.energyWake[from + i] = static_cast<uint8_t>(i % 6 == 5 ? kNoPoint : 100 - i * 7);
        t.dayOffset[from + i] = static_cast<uint8_t>(nights - 1 - i);
    }
    return t;
}

RegularityData regularity(bool known)
{
    RegularityData r;
    r.valid = 1;
    if (known) {
        r.sri = -100;
        r.bedMean = 23 * 60 + 59;
        r.wakeMean = 23 * 60 + 58;
        r.bedSpread = 23 * 60 + 59;
        r.wakeSpread = 23 * 60 + 59;
        r.debt7 = 69 * 60 + 59;
        r.nights = 7;
        r.sriDays = 7;
    }
    return r;
}

SettingsData settings(bool saver)
{
    SettingsData s;
    s.valid = 1;
    s.needMin = 9 * 60 + 45;
    s.daysRecorded = 65535;
    s.starts = 65535;
    s.saver = saver ? 1 : 0;
    s.clockOk = 1;
    std::strncpy(s.version, "10.10.10-sim", sizeof(s.version) - 1);
    return s;
}

// One step: something to do, or a check of what is on show.
struct Step {
    const char* name;   ///< Non-null: check, and log under this name
    void (*run)();      ///< Non-null: do this
};

const Step kSteps[] = {
    // Home: every state and the widest words.
    { nullptr, [] { sModel->setHome(HomeData()); } },
    { "home, starting", nullptr },
    { nullptr, [] { sModel->setHome(home(0, kNoPoint, Label::Unknown, 0)); } },
    { "home, set the time", nullptr },
    { nullptr, [] { sModel->setHome(home(kHomeClockOk, kNoPoint, Label::Unknown, 0)); } },
    { "home, first minute soon", nullptr },
    { nullptr, [] { sModel->setHome(home(kOk, 100, Label::RaisedRest, 0)); } },
    { "home, 100, still heart rate up, learning", nullptr },
    { nullptr, [] { sModel->setHome(home(kOk, 8, Label::AwakeInNight, 3)); } },
    { "home, very low, awake in the night", nullptr },
    { nullptr, [] {
          HomeData h = home(kOk | kHomeMorning | kHomeSoFar, 88, Label::OffWrist, 3);
          h.readiness = 100;
          h.driver = static_cast<uint8_t>(Driver::HeartUp);
          sModel->setHome(h);
      } },
    { "home, morning readiness 100, off the wrist", nullptr },
    { nullptr, [] { sModel->setHome(home(kOk | kHomeCharging, 0, Label::Asleep, 3)); } },
    { "home, charging, 0", nullptr },
    // Last night: none, none found, found with every figure at its widest.
    { nullptr, [] { sModel->setNight(night(0, 0, 480, 0, Driver::None)); go(ScreenId::Night); } },
    { "night, none yet, learning", nullptr },
    { nullptr, [] { sModel->setNight(night(kNightAny, 0, 480, 0, Driver::NoNight)); } },
    { "night, no sleep found, no movement data", nullptr },
    { nullptr, [] { sModel->setNight(night(kNightAny | kNightMotion | kNightReadiness, 0, 480, 3, Driver::NoNight)); } },
    { "night, no sleep found, readiness", nullptr },
    { nullptr, [] {
          sModel->setNight(night(kNightAny | kNightFound | kNightReadiness | kNightSoFar | kNightHeartKnown, 1,
                                 9 * 60 + 45, 3, Driver::HeartUp));
      } },
    { "night, so far, 9h 44m short, heart up", nullptr },
    { nullptr, [] {
          sModel->setNight(night(kNightAny | kNightFound | kNightReadiness | kNightHeartKnown, 23 * 60 + 59,
                                 9 * 60 + 45, 3, Driver::SleepDebt));
      } },
    { "night, 23h 59m, need met, debt", nullptr },
    { nullptr, [] {
          sModel->setNight(night(kNightAny | kNightFound | kNightReadiness, 23 * 60 + 59, 480, 2, Driver::ShortNight));
      } },
    { "night, learning", nullptr },
    // Its detail, both pages.
    { nullptr, [] { sModel->detailPage = 0; go(ScreenId::NightDetail); } },
    { nullptr, [] {} },
    { "night detail, sleep", nullptr },
    { nullptr, [] { key(Btn::L2); } },
    { "night detail, heart, temperature against normal", nullptr },
    { nullptr, [] {
          NightData n = night(kNightAny | kNightFound, 600, 480, 3, Driver::None);
          n.tempNormX10 = INT16_MIN;
          n.normalX10 = 0;
          sModel->setNight(n);
      } },
    { "night detail, heart, temperature alone", nullptr },
    // Today: learning, and with a check-in.
    { nullptr, [] { sModel->setToday(today(0, 0, 0)); go(ScreenId::Today); } },
    { nullptr, [] {} },
    { "today, learning", nullptr },
    { nullptr, [] { sModel->setToday(today(3, 1, 0)); } },
    { "today, felt very stressed", nullptr },
    { nullptr, [] {
          TodayData t = today(3, 0, 0);
          t.restingNormX10 = 0;
          sModel->setToday(t);
      } },
    { "today, resting heart rate alone", nullptr },
    // Its list: full pages, the check-in row, empty.
    { nullptr, [] { sModel->listPage = 0; sModel->setToday(today(3, 1, TodayData::kSpells)); go(ScreenId::TodayList); } },
    { nullptr, [] {} },
    { "today list, page 1", nullptr },
    { nullptr, [] { key(Btn::L2); key(Btn::L2); key(Btn::L2); } },
    { "today list, last page, check-in", nullptr },
    { nullptr, [] { sModel->setToday(today(0, 0, 0)); } },
    { "today list, empty, learning", nullptr },
    { nullptr, [] { sModel->setToday(today(3, 0, 0)); } },
    { "today list, empty", nullptr },
    // The menu, with each tip.
    { nullptr, [] { sModel->setToday(today(3, 1, 0)); sModel->setSettings(settings(true)); go(ScreenId::Menu); } },
    { nullptr, [] {} },
    { "menu", nullptr },
    // Trends: every page, full and empty.
    { nullptr, [] { sModel->trendsPage = 0; sModel->setTrends(trends(TrendsData::kNights)); sModel->setRegularity(regularity(true)); go(ScreenId::Trends); } },
    { nullptr, [] {} },
    { "trends, time asleep", nullptr },
    { nullptr, [] { key(Btn::L2); } },
    { "trends, night heart", nullptr },
    { nullptr, [] { key(Btn::L2); } },
    { "trends, on waking", nullptr },
    { nullptr, [] { key(Btn::L2); } },
    { "trends, regularity", nullptr },
    { nullptr, [] { sModel->setRegularity(regularity(false)); } },
    { "trends, regularity unknown", nullptr },
    { nullptr, [] { sModel->setTrends(trends(0)); key(Btn::L2); } },
    { "trends, time asleep, none", nullptr },
    { nullptr, [] { key(Btn::L2); } },
    { "trends, night heart, none", nullptr },
    { nullptr, [] { key(Btn::L2); } },
    { "trends, on waking, none", nullptr },
    { nullptr, [] {
          TrendsData t = trends(2);
          t.normalX10 = 0;
          sModel->setTrends(t);
          key(Btn::L1);
      } },
    { "trends, night heart, two nights, learning", nullptr },
    // The check-in, both steps.
    { nullptr, [] { sModel->checkFeel = 1; go(ScreenId::CheckIn); } },
    { nullptr, [] {} },
    { "check-in, feel", nullptr },
    { nullptr, [] { sModel->checkTags = XEnergy::kTagAll; go(ScreenId::CheckInTags); } },
    { nullptr, [] {} },
    { "check-in, tags", nullptr },
    // Settings, the need and About.
    { nullptr, [] { sModel->settingsAt = 0; go(ScreenId::Settings); } },
    { nullptr, [] {} },
    { "settings", nullptr },
    { nullptr, [] { sModel->needDraft = 9 * 60 + 45; go(ScreenId::Need); } },
    { nullptr, [] {} },
    { "sleep need, 9h 45m", nullptr },
    { nullptr, [] { go(ScreenId::About); } },
    { nullptr, [] {} },
    { "about", nullptr },
};
constexpr int kStepCount = static_cast<int>(sizeof(kSteps) / sizeof(kSteps[0]));

void tick(lv_timer_t*)
{
    if (sStep >= kStepCount) {
        std::printf("AUDIT: %d problem%s\n", sProblems, sProblems == 1 ? "" : "s");
        std::fflush(stdout);
        _exit(sProblems == 0 ? 0 : 1);
    }
    sModel->resetIdleTimer();
    const Step& st = kSteps[sStep++];
    if (st.run) {
        st.run();
    }
    if (st.name) {
        const int n = Audit::check(st.name);
        std::printf("AUDIT: %-52s %s\n", st.name, n == 0 ? "ok" : "PROBLEMS");
        sProblems += n;
    }
}
} // namespace

void startIfRequested(Model& model)
{
    if (std::getenv("XENERGY_AUDIT") == nullptr) {
        return;
    }
    sModel = &model;
    sModel->ignoreService = true;   // the service's own minutes would replace the worst cases
    lv_timer_create(&tick, kTickMs, nullptr);
}

} // namespace AuditDriver

#endif // SIMULATOR
