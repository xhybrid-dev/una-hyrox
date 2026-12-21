/**
 ******************************************************************************
 * @file    Service.cpp
 * @brief   Hybrid Clock's service (see the header).
 *
 * The loop reads the clock, handles the minute if it has turned, then waits for a message or the next
 * minute, whichever comes first (Docs/service-lifecycle.md 4.2: nothing paces a service). Elapsed time
 * comes from the clock or the OS tick, never from counting wake-ups.
 ******************************************************************************
 */

#include "Service.hpp"

#include <cstdio>
#include <cstring>
#include <ctime>

#include "CivilDate.hpp"
#include "FaceStore.hpp"
#include "LocalClock.hpp"

#include "SDK/Messages/CommandMessages.hpp"
#include "SDK/Messages/MessageGuard.hpp"
#include "SDK/Messages/SensorLayerMessages.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserActivity.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserBatteryCharging.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserBatteryLevel.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserStepCounter.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserWristMotion.hpp"

#define LOG_MODULE_PRX      "HybridClock"
#define LOG_MODULE_LEVEL    LOG_LEVEL_INFO
#include "SDK/UnaLogger/Logger.h"

using namespace HybridClock;
using SDK::Sensor::Type;

static_assert(sizeof(CustomMessage::FaceView) <= 256, "a message must fit the kernel's 256 bytes");
static_assert(sizeof(CustomMessage::FaceClock) <= 256, "a message must fit the kernel's 256 bytes");
static_assert(sizeof(CustomMessage::GuiReport) <= 256, "a message must fit the kernel's 256 bytes");
static_assert(sizeof(CustomMessage::GuiLife) <= 256, "a message must fit the kernel's 256 bytes");
static_assert(kStoreScratch <= kFamilyScratch, "the family scratch is also the store's");

namespace
{
#ifdef BUILD_VERSION
constexpr const char* kVersion = BUILD_VERSION;   // the build's own (clock-v* tags; the SDK passes it to the service)
#else
constexpr const char* kVersion = "dev";
#endif
constexpr uint32_t kBattPeriodMs   = 60000;
constexpr uint32_t kStartupGraceMs = 20000;          ///< a GUI that has not come up by then is not coming (counted from the end of start()):
                                                     ///< the first load of a 220 KB app is slow, and a service that left at 5 s took the face's
                                                     ///< data with it, leaving the GUI drawing "--:--" until it was loaded again (Jon, 2 Dec)
constexpr uint32_t kResumeReadGapMs = 20000;         ///< a resume re-reads the files at most this often
constexpr uint32_t kReadEveryMin   = 10;             ///< and every ten minutes whatever happens
constexpr uint16_t kMaxLightLogged = 150;            ///< light decisions written to the log a day
constexpr uint32_t kMaxLogBytes    = 98304;          ///< the log is moved aside past this and begun again
constexpr const char* kLogDir      = "Logs";
constexpr const char* kEventsPath  = "Logs/face_events.csv";
constexpr const char* kEventsOld   = "Logs/face_events.old";

int32_t toInt(uint32_t v)
{
    return v > 0x7FFFFFFFu ? 0x7FFFFFFF : static_cast<int32_t>(v);
}
} // namespace

// ---------------------------------------------------------------------------------------------
// Construction and the loop
// ---------------------------------------------------------------------------------------------

Service::Service(SDK::Kernel& kernel)
    : mKernel(SDK::KernelProviderService::GetInstance().getKernel())
    , mBattLevel(Type::BATTERY_LEVEL, kBattPeriodMs, 0)
    , mBattCharge(Type::BATTERY_CHARGING, kBattPeriodMs, 0)
    , mWrist(Type::WRIST_MOTION, 0, 0)
    , mSteps(Type::STEP_COUNTER_DAILY, 0, 0)
    , mActive(Type::ACTIVITY_TIME_DAILY, 0, 0)
{
    (void)kernel;
}

void Service::run()
{
    LOG_INFO("Hybrid Clock service started\n");
    mStartMs = mKernel.sys.getTimeMs();
    start();
    mGraceFromMs = mKernel.sys.getTimeMs();   // the grace is for the GUI to come up: it runs from when the service is ready

    while (true) {
        uint32_t utc = 0;
        const ClockData c = clockNow(&utc);
        if (utc / 60u != mMinuteKey) {
            mMinuteKey = utc / 60u;
            onMinute(c);
        }

        // Wait for a message, or for the next minute: sized from this reading, so a late wake-up cannot add up to drift.
        uint32_t wait = (60u - utc % 60u) * 1000u;
        if (!mGuiStarted) {
            const uint32_t elapsed = static_cast<uint32_t>(mKernel.sys.getTimeMs() - mGraceFromMs);
            if (elapsed >= kStartupGraceMs) {
                LOG_INFO("no GUI came up: leaving\n");
                stop("no GUI");
                return;
            }
            if (kStartupGraceMs - elapsed < wait) {
                wait = kStartupGraceMs - elapsed;
            }
        }

        SDK::MessageBase* msg = nullptr;
        if (!mKernel.comm.getMessage(msg, wait)) {
            continue;
        }
        const char* leaveWhy = nullptr;
        switch (msg->getType()) {
            case SDK::MessageType::COMMAND_APP_STOP:
                leaveWhy = "COMMAND_APP_STOP";
                break;

            case SDK::MessageType::COMMAND_APP_NOTIF_GUI_STOP:
                leaveWhy = "GUI stopped";   // a face's service is its GUI's: when the GUI goes, so does it
                break;

            case SDK::MessageType::COMMAND_APP_NOTIF_GUI_RUN: {
                mGuiStarted = true;
                event("gui", "run");
                // The time first, with the 12-hour setting start() read: the face draws it before the slower
                // work below (NOTES "Loading faster"). Then the settings again, the family's files (the only
                // read of a cold start), and the view.
                sendClock();
                LOG_INFO("gui run: the clock sent first\n");   // before the read below (docs/experiments/load_check.sh)
                const bool is12h = mIs12h, monthFirst = mMonthFirst;
                refreshSettings();
                readFamilyNow("gui run", 0);
                if (mIs12h != is12h || mMonthFirst != monthFirst) {
                    sendClock();
                }
                sendView(true);
            } break;

            case SDK::MessageType::EVENT_SENSOR_LAYER_DATA: {
                auto* e = static_cast<SDK::Message::Sensor::EventData*>(msg);
                SDK::Sensor::DataBatch batch(e->data, static_cast<uint16_t>(e->count), static_cast<uint16_t>(e->stride));
                onSensor(static_cast<uint16_t>(e->handle), batch);
            } break;

            case CustomMessage::GUI_REFRESH: {
                // What the face already knows first (the time, the last view), then the slower checks: the
                // settings (Settings is where the wearer may have been) and, at most every 20 s, the files.
                sendClock();
                sendView(true);
                const bool is12h = mIs12h, monthFirst = mMonthFirst;
                refreshSettings();
                const bool read = readFamilyNow("resume", kResumeReadGapMs);
                if (mIs12h != is12h || mMonthFirst != monthFirst) {
                    sendClock();
                }
                if (read || mIs12h != is12h || mMonthFirst != monthFirst) {
                    sendView(false);   // only if what the screen shows has changed
                }
            } break;

            case CustomMessage::GUI_REPORT: {
                const auto* m = static_cast<CustomMessage::GuiReport*>(msg);
                mFrames.onReport(mKernel.sys.getTimeMs(), m->frames, m->resumes, m->suspends);
            } break;

            case CustomMessage::GUI_LIFE: {
                const auto* m = static_cast<CustomMessage::GuiLife*>(msg);
                char d[40];
                std::snprintf(d, sizeof(d), "frames=%lu", static_cast<unsigned long>(m->frames));
                event(m->kind == 1 ? "gui_resume" : "gui_suspend", d);
            } break;

            default:
                break;   // not ours: ignore, and release below
        }
        mKernel.comm.releaseMessage(msg);
        if (leaveWhy != nullptr) {
            stop(leaveWhy);
            return;
        }
    }
}

ClockData Service::clockNow(uint32_t* utcOut) const
{
    return readLocalClock(mIs12h, mMonthFirst, utcOut);   // the GUI reads the same clock the same way (LocalClock.hpp)
}

// ---------------------------------------------------------------------------------------------
// Start and stop
// ---------------------------------------------------------------------------------------------

void Service::start()
{
    mKernel.fs.mkdir(kLogDir);
    rotateLog();
    loadSettingsFiles();
    char d[96];
    std::snprintf(d, sizeof(d), "v%s light=%s days_kept=%u", kVersion, lightSettingName(mCfg.light.setting),
                  static_cast<unsigned>(mHistory.count()));
    event("start", d);
    refreshSettings();
    connectSensors();
}

void Service::stop(const char* why)
{
    event("stop", why, false);
    saveHistoryNow();
    flushEvents();
    applyWrist(false);
    mBattLevel.disconnect();
    mBattCharge.disconnect();
    mSteps.disconnect();
    mActive.disconnect();
}

void Service::loadSettingsFiles()
{
    bool found = false;
    mCfg = loadConfig(mKernel.fs, mScratch, sizeof(mScratch), &found);
    if (!loadHistory(mKernel.fs, mScratch, kStoreScratch, mHistory)) {
        mHistory.clear();
    }
    char d[96];
    std::snprintf(d, sizeof(d), "face.txt=%s high=%u low=%u floor=%u quiet=%u-%u", found ? "read" : "none",
                  static_cast<unsigned>(mCfg.highX100), static_cast<unsigned>(mCfg.lowX100),
                  static_cast<unsigned>(mCfg.floorX10), static_cast<unsigned>(mCfg.light.quietFrom),
                  static_cast<unsigned>(mCfg.light.quietTo));
    event("config", d);
}

void Service::saveHistoryNow()
{
    if (!saveHistory(mKernel.fs, mScratch, kStoreScratch, mHistory)) {
        ++mWriteErrors;
        event("history_write_failed", "history.txt");
    }
}

// ---------------------------------------------------------------------------------------------
// Time-driven work
// ---------------------------------------------------------------------------------------------

void Service::onMinute(const ClockData& c)
{
    if (c.valid && c.day != mDay) {
        onNewDay(c);
    }
    if (c.valid) {
        feedHistory(c);
        const int32_t hourKey = c.day * 24 + c.hour;
        if (hourKey != mHourKey) {
            // Not on the first minute: the history was loaded a moment ago and nothing has come in since, and
            // a cold start's first minute is on the way to the face's first frame (NOTES "Loading faster").
            const bool firstMinute = mHourKey < 0;
            mHourKey = hourKey;
            if (!firstMinute) {
                saveHistoryNow();
            }
        }
        if (c.minute % kReadEveryMin == 0 && mFamilyRead) {
            readFamilyNow("tick", 0);
        }
    }
    sendClock();
    sendView(false);
}

void Service::onNewDay(const ClockData& c)
{
    const bool first = mDay < 0;
    mDay          = c.day;
    mLightLogged  = 0;
    mLightLog.newDay();
    if (!first) {
        // The day turned while running: the settings may have been edited over USB, and the file log may be long.
        saveHistoryNow();
        bool found = false;
        mCfg = loadConfig(mKernel.fs, mScratch, sizeof(mScratch), &found);
        rotateLog();
    }
    applyWrist(mCfg.light.setting != LightSetting::Off);
    char d[64];
    std::snprintf(d, sizeof(d), "day=%ld light=%s wrist=%s", static_cast<long>(c.day),
                  lightOn(mCfg.light.setting, c.day) ? "on" : "off", mWristOn ? "on" : "off");
    event("day", d);
    if (!first || mGuiStarted) {
        readFamilyNow("new day", 0);
    }
    // else a cold start: the GUI's start (COMMAND_APP_NOTIF_GUI_RUN) reads the files once, after sending the
    // time; reading them here as well made the face wait for two reads (NOTES "Loading faster").
}

void Service::feedHistory(const ClockData& c)
{
    if (mActiveDay >= 0) {
        mHistory.onSensors(c.day, mStepsDay, mActiveDay);
    }
}

bool Service::readFamilyNow(const char* why, uint32_t minGapMs)
{
    const uint32_t nowMs = mKernel.sys.getTimeMs();
    if (mFamilyRead && minGapMs > 0 && static_cast<uint32_t>(nowMs - mFamilyMs) < minGapMs) {
        return false;   // a resume that follows another closely: nothing new to learn
    }
    mFamilyMs = nowMs;
    uint32_t utc = 0;
    const ClockData c = clockNow(&utc);
    readFamily(mKernel.fs, mScratch, sizeof(mScratch), c.valid ? c.day : -1, mFamily);
    mFamilyRead = true;
    char d[200];
    char formText[64];
    char energyText[40];
    if (mFamily.energyRead) {
        // whole points, and whether it is fresh now (a stale file draws nothing)
        std::snprintf(energyText, sizeof(energyText), "energy=%u%s need=%u",
                      static_cast<unsigned>(HybridXLink::energyPoints(mFamily.energy.energyX10)),
                      HybridXLink::energyFresh(mFamily.energy, utc) ? "" : "(stale)",
                      static_cast<unsigned>(mFamily.energy.needMin));
    } else {
        std::snprintf(energyText, sizeof(energyText), "energy=%s", mFamily.energyFound ? "bad" : "none");
    }
    if (mFamily.hasFigures) {
        // whole points, as Streak's own Training load screen shows them: the number to compare with it
        std::snprintf(formText, sizeof(formText), "fit=%lu fat=%lu form=%ld word=%u",
                      static_cast<unsigned long>(mFamily.figures.fitnessX100 / 100u),
                      static_cast<unsigned long>(mFamily.figures.fatigueX100 / 100u),
                      static_cast<long>(mFamily.figures.formX100 / 100), static_cast<unsigned>(mFamily.figures.word));
    } else {
        std::snprintf(formText, sizeof(formText), "form=none");
    }
    std::snprintf(d, sizeof(d), "%s: acts=%u/%u sessions=%u streak=%s plan=%s vo2=%s %s %s", why,
                  static_cast<unsigned>(mFamily.actRead), static_cast<unsigned>(mFamily.actFound),
                  static_cast<unsigned>(mFamily.entryCount), mFamily.streakRead ? "ok" : (mFamily.streakFound ? "bad" : "none"),
                  mFamily.hasPlan ? "ok" : (mFamily.planFound ? "bad" : "none"),
                  mFamily.vo2Ok ? "ok" : (mFamily.vo2Found ? "bad" : "none"), formText, energyText);
    event("read", d);
    return true;
}

// ---------------------------------------------------------------------------------------------
// Sensors and the light
// ---------------------------------------------------------------------------------------------

void Service::connectSensors()
{
    auto tryConnect = [&](SDK::Sensor::Connection& c, const char* name) {
        if (!c.connect()) {
            event("connect_failed", name);
        }
    };
    // Only what the face draws: the battery (the charger and a low battery speak), and the day's movement.
    tryConnect(mBattLevel, "BATTERY_LEVEL");
    tryConnect(mBattCharge, "BATTERY_CHARGING");
    tryConnect(mSteps, "STEP_COUNTER_DAILY");
    tryConnect(mActive, "ACTIVITY_TIME_DAILY");
    applyWrist(mCfg.light.setting != LightSetting::Off);
}

void Service::applyWrist(bool on)
{
    if (on) {
        if (!mWrist.isConnected() && !mWrist.connect()) {
            event("connect_failed", "WRIST_MOTION");
        }
    } else if (mWrist.isConnected()) {
        mWrist.disconnect();
    }
    mWristOn = on && mWrist.isConnected();   // honest: "on" only if the sensor really connected
}

void Service::onSensor(uint16_t handle, SDK::Sensor::DataBatch& batch)
{
    const uint16_t n = batch.size();
    if (n == 0) {
        return;
    }
    if (mBattLevel.matchesDriver(handle)) {
        SDK::SensorDataParser::BatteryLevel p(batch[n - 1]);
        if (p.isDataValid()) {
            const float pct = p.getCharge();
            if (pct >= 0.0f && pct <= 100.0f) {
                mBatteryPct = static_cast<int16_t>(pct + 0.5f);
            }
        }
    } else if (mBattCharge.matchesDriver(handle)) {
        SDK::SensorDataParser::BatteryCharging p(batch[n - 1]);
        if (p.isDataValid()) {
            const int8_t now = p.isCharging() ? 1 : 0;
            if (now != mCharging) {
                mCharging = now;
                event("charging", now ? "on" : "off");
                sendView(false);   // the charger speaks at once
            }
        }
    } else if (mWrist.matchesDriver(handle)) {
        for (uint16_t i = 0; i < n; ++i) {
            SDK::SensorDataParser::WristMotion p(batch[i]);
            if (p.isDataValid() && p.isWristMotion()) {
                maybeLight(mKernel.sys.getTimeMs());
            }
        }
    } else if (mSteps.matchesDriver(handle)) {
        SDK::SensorDataParser::StepCounter p(batch[n - 1]);
        if (p.isDataValid()) {
            mStepsDay = toInt(p.getStepCount());
        }
    } else if (mActive.matchesDriver(handle)) {
        SDK::SensorDataParser::Activity p(batch[n - 1]);
        if (p.isDataValid()) {
            mActiveDay = toInt(p.getDuration());
        }
    }
}

bool Service::backlightOn(uint32_t timeoutMs)
{
    auto bl = SDK::make_msg<SDK::Message::RequestBacklightSet>(mKernel);
    if (!bl) {
        return false;
    }
    bl->brightness       = 100;
    bl->autoOffTimeoutMs = timeoutMs;
    return bl.send();
}

void Service::maybeLight(uint32_t nowMs)
{
    const ClockData c = clockNow();
    LightInput in;
    in.lightToday     = lightOn(mCfg.light.setting, c.day);
    in.clockValid     = c.valid != 0;
    in.charging       = mCharging == 1;
    in.hour           = c.hour;
    in.guiReportAgeMs = mFrames.sinceReportMs(nowMs);   // the GUI reports every five seconds while it is on screen
    in.sinceLastMs    = mLightLog.sinceLastMs(nowMs);

    const LightDecision d = decideLight(mCfg.light, in);
    mLightLog.count(d);
    char detail[64];
    if (d == LightDecision::Send) {
        const bool sent = backlightOn(mCfg.light.timeoutMs);
        mLightLog.markLight(nowMs);
        if (sent) {
            sendWake();   // the screen is coming on: the rim draws in
        }
        std::snprintf(detail, sizeof(detail), "sent ok=%d ms=%u", sent ? 1 : 0, static_cast<unsigned>(mCfg.light.timeoutMs));
    } else {
        std::snprintf(detail, sizeof(detail), "skip=%s", lightDecisionName(d));
    }
    if (mLightLogged < kMaxLightLogged) {
        ++mLightLogged;
        event("light", detail);
    }
}

void Service::refreshSettings()
{
    auto msg = SDK::make_msg<SDK::Message::RequestSystemSettings>(mKernel);
    if (!msg) {
        return;
    }
    if (!(msg.send(100) && msg.ok())) {
        event("settings_failed", "RequestSystemSettings");
        return;
    }
    mIs12h      = msg->timeFormat;
    mMonthFirst = msg->dateMonthFirst;
    // The settings carry the day's movement too: a face that has only just started has it before the sensors speak.
    if (mActiveDay < 0) {
        mActiveDay = toInt(msg->activityMin);
        mStepsDay  = toInt(msg->steps);
    }
}

// ---------------------------------------------------------------------------------------------
// The GUI
// ---------------------------------------------------------------------------------------------

void Service::sendClock()
{
    if (!mGuiStarted) {
        return;
    }
    auto m = SDK::make_msg<CustomMessage::FaceClock>(mKernel);
    if (!m) {
        return;
    }
    m->d = clockNow();
    m.send();
}

void Service::sendView(bool force)
{
    if (!mGuiStarted) {
        return;
    }
    uint32_t utc = 0;
    FaceInputs in;
    in.clock    = clockNow(&utc);
    in.cfg      = mCfg;
    in.history  = &mHistory;
    in.battery  = mBatteryPct >= 0 ? static_cast<uint8_t>(mBatteryPct) : 255;
    in.charging = mCharging == 1;
    applyFamily(mFamily, utc, in);
    const FaceView v = buildFace(in);
    if (!force && mSentView && std::memcmp(&v, &mLastView, sizeof(v)) == 0) {
        return;   // nothing the screen shows has changed
    }
    auto m = SDK::make_msg<CustomMessage::FaceView>(mKernel);
    if (!m) {
        return;
    }
    m->d = v;
    if (m.send()) {
        mLastView = v;
        mSentView = true;
        // What the face said, and when: the wear week's record of the voice.
        if (v.mood != mLoggedMood || std::strcmp(v.head, mLoggedHead) != 0) {
            mLoggedMood = v.mood;
            std::memcpy(mLoggedHead, v.head, sizeof(mLoggedHead));
            char d[80];
            std::snprintf(d, sizeof(d), "%s head=%s line=%s", moodName(static_cast<Mood>(v.mood)), v.head, v.line);
            event("view", d);
        }
        // X Energy's part (F5), when what it shows changes kind: the gauge's level, the track alone, the bottom row.
        const uint8_t level = v.energy > 100 ? 255 : HybridXLink::energyLevel(v.energy);
        const uint32_t key  = (static_cast<uint32_t>(level) << 16) | (static_cast<uint32_t>(v.energyShown) << 8) | v.bottom;
        if (key != mLoggedEnergy) {
            mLoggedEnergy = key;
            char d[96];
            if (v.energy > 100) {
                std::snprintf(d, sizeof(d), "none bottom=%s", v.bottom == static_cast<uint8_t>(BottomRow::Morning) ? "morning" : "vo2");
            } else {
                std::snprintf(d, sizeof(d), "%u shown=%u bottom=%s ready=%d asleep=%u short=%d", static_cast<unsigned>(v.energy),
                              static_cast<unsigned>(v.energyShown),
                              v.bottom == static_cast<uint8_t>(BottomRow::Morning) ? "morning" : "vo2",
                              v.readiness > 100 ? -1 : static_cast<int>(v.readiness), static_cast<unsigned>(v.asleepMin),
                              v.shortMin == kNoShort ? 0 : static_cast<int>(v.shortMin));
            }
            event("energy", d);
        }
    }
}

void Service::sendWake()
{
    if (!mGuiStarted) {
        return;
    }
    auto m = SDK::make_msg<CustomMessage::FaceWake>(mKernel);
    if (m) {
        m.send();
    }
}

// ---------------------------------------------------------------------------------------------
// The log: Logs/face_events.csv, "utc,seconds since start,event,detail", written in batches
// ---------------------------------------------------------------------------------------------

void Service::event(const char* what, const char* detail, bool flushNow)
{
    // The detail is one CSV field: no comma or line break inside it ("100 min, 20 fast" becomes "100 min; 20 fast").
    char clean[200];
    std::snprintf(clean, sizeof(clean), "%s", detail != nullptr ? detail : "");
    for (char* p = clean; *p != '\0'; ++p) {
        if (*p == ',') {
            *p = ';';
        } else if (*p == '\n' || *p == '\r') {
            *p = ' ';
        }
    }
    char line[248];
    const int n = std::snprintf(line, sizeof(line), "%lu,%lu,%s,%s\n", static_cast<unsigned long>(std::time(nullptr)),
                                static_cast<unsigned long>(static_cast<uint32_t>(mKernel.sys.getTimeMs() - mStartMs) / 1000u),
                                what, clean);
    LOG_INFO("event %s %s\n", what, detail != nullptr ? detail : "");
    if (n <= 0) {
        return;
    }
    const size_t len = static_cast<size_t>(n) < sizeof(line) ? static_cast<size_t>(n) : sizeof(line) - 1;
    if (mEventsLen + len + 1 > kEventBuf) {
        flushEvents();
    }
    std::memcpy(mEvents + mEventsLen, line, len);
    mEventsLen += len;
    mEvents[mEventsLen] = '\0';
    if (flushNow || mEventsLen > kEventBuf - 200) {
        flushEvents();
    }
}

void Service::flushEvents()
{
    if (mEventsLen == 0) {
        return;
    }
    // Open for writing without truncating, then write at the end (as X Weigh-in's LogStore).
    auto file = mKernel.fs.file(kEventsPath);
    bool ok = file && file->open(true, false);
    if (ok) {
        const size_t size = file->size();
        ok = file->seek(size);
        size_t w = 0;
        if (ok && size == 0) {
            static const char kHeader[] = "utc,seconds,event,detail\n";
            ok = file->write(kHeader, sizeof(kHeader) - 1, w) && w == sizeof(kHeader) - 1;
        }
        if (ok) {
            ok = file->write(mEvents, mEventsLen, w) && w == mEventsLen;
        }
        ok = file->flush() && ok;
        file->close();
    }
    if (!ok) {
        ++mWriteErrors;
    }
    mEventsLen = 0;
    mEvents[0] = '\0';
}

void Service::rotateLog()
{
    SDK::Interface::IFileSystem::ObjectInfo info {};
    if (mKernel.fs.exist(kEventsPath) && mKernel.fs.objectInfo(kEventsPath, info) && info.size > kMaxLogBytes) {
        mKernel.fs.remove(kEventsOld);
        mKernel.fs.rename(kEventsPath, kEventsOld);
    }
}
