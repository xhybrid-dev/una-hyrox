/**
 ******************************************************************************
 * @file    Service.cpp
 * @brief   X Energy's service (see the header and x-energy/docs/NOTES.md "SL2").
 *
 * The loop waits for a message or the end of the minute, whichever comes first
 * (Docs/service-lifecycle.md 4.2: nothing paces a resident service). Minutes
 * follow the wall clock. The files are written every five minutes and at each
 * settle, the state with them, because a reset gives no notice (ibid. 7): a
 * restart loses at most the minutes since the last write.
 ******************************************************************************
 */

#include "Service.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>

#include "ActivityLink.hpp"
#include "AppConfigFields.hpp"
#include "CheckIn.hpp"
#include "CivilDate.hpp"
#include "History.hpp"
#include "Morning.hpp"
#include "NowFile.hpp"
#include "Record.hpp"
#include "SafeFile.hpp"

#include "SDK/Messages/CommandMessages.hpp"
#include "SDK/Messages/MessageGuard.hpp"
#include "SDK/Messages/SensorLayerMessages.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserAccelerometer.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserBatteryCharging.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserBatteryLevel.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserHeartRateEx.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserTemperature.hpp"

#define LOG_MODULE_PRX      "XEnergy"
#define LOG_MODULE_LEVEL    LOG_LEVEL_INFO
#include "SDK/UnaLogger/Logger.h"

using namespace XEnergy;
using SDK::Sensor::Type;

namespace
{

// The probe's watch-proven shapes (x-energy/docs/NOTES.md, Gate SL0), periods and latencies in ms.
constexpr float    kAccelPeriodMs  = 100.0f;   ///< 10 Hz
constexpr uint32_t kAccelLatencyMs = 1000;     ///< ten samples a message
constexpr float    kHeartPeriodMs  = 1000.0f;
constexpr uint32_t kHeartLatencyMs = 1000;
constexpr float    kBattPeriodMs   = 60000.0f;
constexpr uint32_t kSaneUtc        = 1577836800u;   ///< 2020-01-01: before this the clock is unset
constexpr uint32_t kMaxWaitMs      = 60000;
constexpr uint8_t  kSaveEvery      = 5;        ///< minutes between writes (SL0: ten lost too much)
constexpr uint8_t  kZonesDefault[5] = {95, 114, 133, 152, 171};   ///< X Run's, if the watch has none
constexpr uint32_t kBucketSec      = 600;      ///< the curve's ten minutes
constexpr uint8_t  kRegularityDays = 7;
constexpr uint16_t kMorningFromMin = 4 * 60;    ///< readiness shows from 04:00 ...
constexpr uint16_t kMorningToMin   = 12 * 60;   ///< ... and on Home until noon

uint8_t clampPoint(int32_t thousandths)
{
    const int32_t p = (thousandths + 500) / 1000;
    return static_cast<uint8_t>(p < 0 ? 0 : (p > 100 ? 100 : p));
}

void fillNight(const NightBrief& b, CustomMessage::NightData& d)
{
    d.day = b.day;
    d.startMinute = b.startMinute;
    d.endMinute = b.endMinute;
    d.asleepMin = b.asleepMin;
    d.wasoMin = b.wasoMin;
    d.sleepHrX10 = b.sleepHrX10;
    d.lowest30X10 = b.lowest30X10;
    d.normalX10 = b.baselineSleepX10;
    d.floorMin = b.floorMin;
    d.tempX10 = b.tempX10;
    d.debt7 = b.debt7;
    d.awakenings = b.awakenings;
    d.efficiencyPct = b.efficiencyPct;
    d.readiness = b.readiness;
    d.driver = b.driver;
    d.energyBed = b.found() ? b.energyBed : CustomMessage::kNoPoint;
    d.energyWake = b.found() ? b.energyWake : CustomMessage::kNoPoint;
    d.flags = CustomMessage::kNightAny;
    d.flags |= (b.flags & kBriefFound) ? CustomMessage::kNightFound : 0;
    d.flags |= (b.flags & kBriefReadiness) ? CustomMessage::kNightReadiness : 0;
    d.flags |= (b.flags & kBriefHeartKnown) ? CustomMessage::kNightHeartKnown : 0;
    d.flags |= (b.flags & kBriefMotion) ? CustomMessage::kNightMotion : 0;
}

} // namespace

// ---------------------------------------------------------------------------------------------
// Construction and the loop
// ---------------------------------------------------------------------------------------------

Service::Service(SDK::Kernel& kernel)
    : mKernel(SDK::KernelProviderService::GetInstance().getKernel())
    , mAccel(Type::ACCELEROMETER, kAccelPeriodMs, kAccelLatencyMs)
    , mHeart(Type::HEART_RATE_EX, kHeartPeriodMs, kHeartLatencyMs)
    , mTemp(Type::AMBIENT_TEMPERATURE, 0, 0)
    , mBattLevel(Type::BATTERY_LEVEL, kBattPeriodMs, 0)
    , mBattCharge(Type::BATTERY_CHARGING, kBattPeriodMs, 0)
    , mIo(mKernel.fs)
    , mRec(mIo)
    , mTracker(mSpan.span(), this)
{
    (void)kernel;
    std::memset(mCurve, CustomMessage::kNoPoint, sizeof(mCurve));
}

void Service::run()
{
    LOG_INFO("X Energy service started\n");
    start();

    while (true) {
        // Wait until the minute ends (by the UTC clock), at most a minute.
        uint32_t waitMs = kMaxWaitMs;
        const uint32_t utc = static_cast<uint32_t>(std::time(nullptr));
        if (mMinuteEndUtc > utc) {
            const uint32_t s = mMinuteEndUtc - utc;
            waitMs = s * 1000u < kMaxWaitMs ? s * 1000u : kMaxWaitMs;
        } else {
            waitMs = 0;
        }

        SDK::MessageBase* msg = nullptr;
        if (waitMs > 0 && mKernel.comm.getMessage(msg, waitMs)) {
            bool leave = false;
            switch (msg->getType()) {
                case SDK::MessageType::COMMAND_APP_STOP:
                    LOG_INFO("COMMAND_APP_STOP: saving and leaving\n");
                    leave = true;
                    break;

                case SDK::MessageType::COMMAND_APP_NOTIF_GUI_RUN:
                    mGuiStarted = true;
                    // The phone may have changed the settings, and the wearer their zones.
                    readConfig();
                    readZones();
                    sendAll();
                    break;

                case SDK::MessageType::COMMAND_APP_NOTIF_GUI_STOP:
                    // The screen closed. The logger stays: that is the point of it.
                    mGuiStarted = false;
                    break;

                case SDK::MessageType::EVENT_SENSOR_LAYER_DATA: {
                    auto* e = static_cast<SDK::Message::Sensor::EventData*>(msg);
                    SDK::Sensor::DataBatch batch(e->data, static_cast<uint16_t>(e->count),
                                                 static_cast<uint16_t>(e->stride));
                    onSensor(static_cast<uint16_t>(e->handle), batch);
                } break;

                case CustomMessage::CHECK_IN: {
                    auto* c = static_cast<CustomMessage::CheckIn*>(msg);
                    onCheckIn(c->feel, c->tags);
                } break;
                case CustomMessage::SET_SAVER:
                    onSaver(static_cast<CustomMessage::SetSaver*>(msg)->on != 0);
                    break;
                case CustomMessage::SET_NEED:
                    onNeed(static_cast<CustomMessage::SetNeed*>(msg)->minutes);
                    break;
                case CustomMessage::REFRESH:
                    sendAll();
                    break;

                default:
                    break;   // not ours: ignore, and release below
            }
            mKernel.comm.releaseMessage(msg);
            if (leave) {
                stop();
                return;
            }
        }

        const Clock c = clockNow();
        if (c.utc >= mMinuteEndUtc || c.utc + 120u < mMinuteUtc) {   // the minute is over, or the clock went back
            closeMinute(c, false);
            beginMinute(c);
        }
    }
}

Service::Clock Service::clockNow() const
{
    Clock c;
    c.utc = static_cast<uint32_t>(std::time(nullptr));
    c.valid = c.utc >= kSaneUtc;
    const time_t t = static_cast<time_t>(c.utc);
    struct tm tm {};
    if (localtime_r(&t, &tm) != nullptr) {
        c.day = daysFromCivil(tm.tm_year + 1900, static_cast<uint32_t>(tm.tm_mon + 1),
                              static_cast<uint32_t>(tm.tm_mday));
        c.minuteOfDay = static_cast<uint16_t>((tm.tm_hour % 24) * 60 + tm.tm_min % 60);
    } else {
        c.day = static_cast<int32_t>(c.utc / 86400u);
        c.minuteOfDay = static_cast<uint16_t>((c.utc % 86400u) / 60u);
    }
    return c;
}

// ---------------------------------------------------------------------------------------------
// Start and stop
// ---------------------------------------------------------------------------------------------

void Service::start()
{
    mKernel.fs.mkdir("Data");
    readConfig();
    if (!mRec.openRing()) {
        LOG_ERROR("could not write Data/minutes.bin\n");
    }
    TrackerState s;
    const StateLoad load = mRec.loadState(s, mExtras);
    const Clock c = clockNow();
    if (load != StateLoad::Ok && load != StateLoad::Empty) {
        // Not readable: a fresh start. The ring's minutes stay for the host tools.
        mRec.event(c.utc, "state_lost", static_cast<int32_t>(load), 0);
        LOG_WARNING("state.bin unreadable (%u): a fresh start\n", static_cast<unsigned>(load));
    }
    readZones();
    mTracker.setNeedMin(mNeedMin);
    ++mExtras.starts;
    mRec.event(c.utc, "start", mExtras.starts, static_cast<int32_t>(mKernel.sys.getTimeMs() / 1000u));
    if (load == StateLoad::Ok) {
        reloadSpan(s);
    }
    mRec.flush();
    mRec.saveState(mTracker.state(), mExtras);
    fillCurve();
    regularity();

    connectSensors();
    mBuilder.resetAll();
    beginMinute(c);
    LOG_INFO("start %u: %u minutes open, %u nights\n", static_cast<unsigned>(mExtras.starts),
             static_cast<unsigned>(mTracker.count()), static_cast<unsigned>(mRec.history().nights()));
}

void Service::stop()
{
    // The minute so far, so nothing is lost; then everything written.
    closeMinute(clockNow(), true);
    mRec.event(static_cast<uint32_t>(std::time(nullptr)), "stop", static_cast<int32_t>(mTracker.count()), 0);
    save();
    mAccel.disconnect();
    if (mHeartOn) {
        mHeart.disconnect();
        mHeartOn = false;
    }
    mTemp.disconnect();
    mBattLevel.disconnect();
    mBattCharge.disconnect();
}

void Service::readConfig()
{
    // AppConfig is read here rather than in the constructor: in the simulator the logger does not
    // exist yet at construction time (as HybridX Streak). Again on each open, as the phone may
    // have changed the file (Docs/app-config-fields.md 7.2).
    mConfig.reset(new SDK::AppConfig(mKernel, XEnergyConfig::kFileName, XEnergyConfig::kFields,
                                     XEnergyConfig::kFieldCount));
    const int32_t need = mConfig->getInt(XEnergyConfig::kSleepNeedMin);
    mNeedMin = static_cast<uint16_t>(need < XEnergyConfig::kNeedMin   ? XEnergyConfig::kNeedMin
                                     : need > XEnergyConfig::kNeedMax ? XEnergyConfig::kNeedMax
                                                                      : need);
    mSaver = mConfig->getBool(XEnergyConfig::kBatterySaver);
    mTracker.setNeedMin(mNeedMin);
}

void Service::writeConfig()
{
    if (!mConfig) {
        readConfig();
    }
    mConfig->setInt(XEnergyConfig::kSleepNeedMin, mNeedMin);
    mConfig->setBool(XEnergyConfig::kBatterySaver, mSaver);
    if (!mConfig->save()) {
        LOG_ERROR("Could not save the settings\n");
    }
}

void Service::readZones()
{
    // The watch's own heart-rate zones, for effort (padded as X Run does). Kept from the state
    // file if the watch gives none; X Run's defaults if neither has any.
    uint8_t th[5] = {};
    bool have = false;
    if (auto msg = SDK::make_msg<SDK::Message::RequestSystemSettings>(mKernel)) {
        if (msg.send(100) && msg.ok() && msg->heartRateCount > 0) {
            const uint8_t n = msg->heartRateCount < 5 ? msg->heartRateCount : 5;
            uint8_t i = 0;
            for (; i < n; ++i) {
                th[i] = msg->heartRateTh[i];
            }
            for (; i < 5; ++i) {
                th[i] = static_cast<uint8_t>(th[i - 1] + 20 < 255 ? th[i - 1] + 20 : 255);
            }
            have = th[0] > 0;
        }
    }
    if (!have) {
        bool saved = false;
        for (uint8_t z : mExtras.zones) {
            saved = saved || z > 0;
        }
        std::memcpy(th, saved ? mExtras.zones : kZonesDefault, sizeof(th));
    }
    std::memcpy(mExtras.zones, th, sizeof(th));
    mTracker.setZones(th);
}

void Service::reloadSpan(const TrackerState& s)
{
    // The minutes from F to the last one written, read back from the ring in runs of slots.
    mTracker.restore(s);
    if (!s.started || s.lastUtc < s.frontierUtc) {
        return;
    }
    constexpr uint32_t kChunk = 32;
    uint8_t buf[kChunk * kRecordBytes];
    uint32_t utc = s.frontierUtc - s.frontierUtc % 60u;
    size_t added = 0;
    while (utc <= s.lastUtc) {
        const uint32_t slot = Ring::slotOf(utc);
        uint32_t n = Ring::kSlots - slot;
        n = n < kChunk ? n : kChunk;
        const uint32_t left = (s.lastUtc - utc) / 60u + 1u;
        n = n < left ? n : left;
        if (mIo.readAt(DataPath::kRing, Ring::offsetOf(utc), buf, n * kRecordBytes)) {
            for (uint32_t k = 0; k < n; ++k) {
                Stored st;
                if (decodeRecord(buf + k * kRecordBytes, st) && Ring::isMinute(st, utc + k * 60u) &&
                    mTracker.add(st.minute)) {
                    mPlan.observe(st.minute);
                    mLastMinuteUtc = st.minute.utc;
                    ++added;
                }
            }
        }
        utc += n * 60u;
    }
    mSettled = false;
    LOG_INFO("reloaded %u minutes from the ring\n", static_cast<unsigned>(added));
}

void Service::fillCurve()
{
    // The curve's settled part from the ring: the last known minute of each ten-minute bucket
    // in the 24 hours before the last minute (after a restart the cache is empty).
    const uint32_t last = mLastMinuteUtc;
    if (last < 86400u) {
        return;
    }
    constexpr uint32_t kChunk = 32;
    uint8_t buf[kChunk * kRecordBytes];
    uint32_t utc = (last / kBucketSec - (CustomMessage::kCurvePoints - 1u)) * kBucketSec;
    while (utc <= last) {
        const uint32_t slot = Ring::slotOf(utc);
        uint32_t n = Ring::kSlots - slot;
        n = n < kChunk ? n : kChunk;
        const uint32_t left = (last - utc) / 60u + 1u;
        n = n < left ? n : left;
        if (mIo.readAt(DataPath::kRing, Ring::offsetOf(utc), buf, n * kRecordBytes)) {
            for (uint32_t k = 0; k < n; ++k) {
                Stored st;
                if (decodeRecord(buf + k * kRecordBytes, st) && Ring::isMinute(st, utc + k * 60u) && st.settled &&
                    st.label != Label::Unknown && st.energy != kNoEnergy) {
                    const uint32_t b = st.minute.utc / kBucketSec;
                    mCurve[b % CustomMessage::kCurvePoints] = st.energy;
                    mCurveBucket[b % CustomMessage::kCurvePoints] = b;
                }
            }
        }
        utc += n * 60u;
    }
}

// ---------------------------------------------------------------------------------------------
// Sensors
// ---------------------------------------------------------------------------------------------

void Service::connectSensors()
{
    const uint32_t utc = static_cast<uint32_t>(std::time(nullptr));
    if (!mAccel.connect()) {
        mRec.event(utc, "connect_failed", static_cast<int32_t>(Type::ACCELEROMETER), 0);
    }
    if (!mTemp.connect()) {
        mRec.event(utc, "connect_failed", static_cast<int32_t>(Type::AMBIENT_TEMPERATURE), 0);
    }
    if (!mBattLevel.connect()) {
        mRec.event(utc, "connect_failed", static_cast<int32_t>(Type::BATTERY_LEVEL), 0);
    }
    if (!mBattCharge.connect()) {
        mRec.event(utc, "connect_failed", static_cast<int32_t>(Type::BATTERY_CHARGING), 0);
    }
}

void Service::heartForMinute(const Clock& c)
{
    // Every second, unless Battery saver turns it down by day (HeartPlan).
    const bool on = mPlan.heartOn(mSaver, c.minuteOfDay);
    mHeartPlanOff = !on;
    if (on && !mHeartOn) {
        mHeartOn = mHeart.connect();
        if (!mHeartOn) {
            mRec.event(c.utc, "connect_failed", static_cast<int32_t>(Type::HEART_RATE_EX), 0);
        }
    } else if (!on && mHeartOn) {
        mHeart.disconnect();
        mHeartOn = false;
    }
}

void Service::onSensor(uint16_t handle, SDK::Sensor::DataBatch& batch)
{
    const uint16_t n = batch.size();
    if (n == 0) {
        return;
    }
    const uint32_t offsetMs = static_cast<uint32_t>(mKernel.sys.getTimeMs() - mMinuteStartMs);   // unsigned: wraps

    if (mAccel.matchesDriver(handle)) {
        for (uint16_t i = 0; i < n; ++i) {
            SDK::SensorDataParser::Accelerometer p(batch[i]);
            if (p.isDataValid()) {
                mBuilder.accel(offsetMs, p.getX(), p.getY(), p.getZ());
            }
        }
    } else if (mHeart.matchesDriver(handle)) {
        for (uint16_t i = 0; i < n; ++i) {
            SDK::SensorDataParser::HeartRateEx p(batch[i]);
            if (p.isDataValid()) {
                mBuilder.heart(p.getBpm(), p.getTrustLevel());
            }
        }
    } else if (mTemp.matchesDriver(handle)) {
        for (uint16_t i = 0; i < n; ++i) {
            SDK::SensorDataParser::Temperature p(batch[i]);
            if (p.isDataValid()) {
                mBuilder.temperature(p.getTemperature());
            }
        }
    } else if (mBattCharge.matchesDriver(handle)) {
        SDK::SensorDataParser::BatteryCharging p(batch[n - 1]);
        if (p.isDataValid()) {
            // On the charger counts as charging even when full: it is off the wrist either way.
            const bool on = p.isCharging() || p.isUsbConnected();
            if (on != mCharging) {
                mCharging = on;
                mRec.event(static_cast<uint32_t>(std::time(nullptr)), "charging", on ? 1 : 0, mBattPct);
                if (mGuiStarted) {
                    sendHome();
                }
            }
        }
    } else if (mBattLevel.matchesDriver(handle)) {
        SDK::SensorDataParser::BatteryLevel p(batch[n - 1]);
        if (p.isDataValid()) {
            const float pct = p.getCharge();
            mBattPct = static_cast<int16_t>(pct < 0.0f ? 0 : (pct > 100.0f ? 100 : static_cast<int>(pct + 0.5f)));
        }
    }
}

// ---------------------------------------------------------------------------------------------
// The minute
// ---------------------------------------------------------------------------------------------

void Service::beginMinute(const Clock& c)
{
    const uint32_t start = c.utc - c.utc % 60u;
    // After a gap the last arm angle means nothing.
    if (mLastMinuteUtc == 0 || start > mLastMinuteUtc + 60u || start <= mLastMinuteUtc) {
        mBuilder.resetAll();
    }
    mMinuteUtc = start;
    mMinuteEndUtc = start + 60u;
    mMinuteStartMs = mKernel.sys.getTimeMs() - (c.utc - start) * 1000u;
    mMinuteDay = c.day;
    mMinuteOfDay = c.minuteOfDay;
    mClockOk = c.valid;
    mBuilder.begin(start, c.day, c.minuteOfDay);
    heartForMinute(c);
    mMinuteOpen = true;
}

void Service::closeMinute(const Clock& c, bool stopping)
{
    if (!mMinuteOpen) {
        return;
    }
    mMinuteOpen = false;
    // The minute is kept only if the clock had a date and has not gone back since.
    if (!mClockOk || c.utc + 120u < mMinuteUtc) {
        return;
    }
    if (mCharging) {
        mBuilder.charging(true);
    }
    if (mHeartPlanOff) {
        mBuilder.heartOff();
    }
#ifdef SIMULATOR
    simMotion();
#endif
    const Minute m = mBuilder.finish();
    mSettled = false;
    if (!mTracker.add(m)) {
        return;
    }
    mRec.minuteAdded(m);
    mPlan.observe(m);
    mLastMinuteUtc = m.utc;
    ++mSinceSave;
    if (mExtras.firstUtc == 0) {
        mExtras.firstUtc = m.utc;
        mRec.event(m.utc, "first_minute", m.minuteOfDay, 0);
    }

    // The battery, once an hour.
    const uint32_t hour = m.utc / 3600u;
    if (hour != mBattHour) {
        mBattHour = hour;
        mRec.event(m.utc, "battery", mBattPct, mCharging ? 1 : 0);
    }

    if (mSettled || mSinceSave >= kSaveEvery || stopping) {
        save();
    }
    if (mSettled) {
        regularity();
    }
    if (!stopping) {
        writeNowFile();
    }
    if (mGuiStarted && !stopping) {
        sendHome();
        sendNight();
        sendToday();
        if (mSettled) {
            sendTrends();
            sendRegularity();
        }
    }
}

#ifdef SIMULATOR
void Service::simMotion()
{
    enum class Motion : uint8_t { Still, Moving, Off };
    Motion motion = (mMinuteOfDay >= 23 * 60 || mMinuteOfDay < 7 * 60) ? Motion::Still : Motion::Moving;
    auto f = mKernel.fs.file("sim_motion");
    if (f && f->open(false, false)) {
        char text[16] = {};
        size_t got = 0;
        f->read(text, sizeof(text) - 1, got);
        f->close();
        if (std::strncmp(text, "still", 5) == 0) {
            motion = Motion::Still;
        } else if (std::strncmp(text, "moving", 6) == 0) {
            motion = Motion::Moving;
        } else if (std::strncmp(text, "off", 3) == 0) {
            motion = Motion::Off;
        }
    }
    // One gravity vector a 5-second bucket, at an arm angle of theta: still sways half a
    // degree (over the frozen 0.2 a minute, under the 5-degree step), moving swings 20.
    for (uint32_t b = 0; b < MinuteBuilder::kBuckets; ++b) {
        float theta = 30.0f;
        if (motion == Motion::Still) {
            theta += (b % 2u) ? 0.5f : 0.0f;
        } else if (motion == Motion::Moving) {
            theta += (b % 2u) ? 20.0f : -20.0f;
        }
        const float r = theta * 3.14159265f / 180.0f;
        mBuilder.accel(b * MinuteBuilder::kBucketMs + 100u, 9.81f * std::cos(r), 0.0f, 9.81f * std::sin(r));
    }
}
#endif

void Service::save()
{
    mRec.flush();
    mRec.saveState(mTracker.state(), mExtras);
    mSinceSave = 0;
}

void Service::regularity()
{
    // Over the last seven whole days behind the frontier, two days at a time (Recorder::dayStates):
    // the ring is read a day at a time, never held whole.
    mRec.flush();   // dayStates reads the ring
    CustomMessage::RegularityData r;
    r.needMin = mNeedMin;
    const TrackerState& s = mTracker.state();
    if (s.started && mLastMinuteUtc > 0) {
        const int16_t off = offsetMin();
        const int32_t lastDay = s.openDay - 1;
        SriSum sum;
        uint8_t* prev = mDayA;
        uint8_t* cur = mDayB;
        bool havePrev = false;
        for (int32_t d = lastDay - (kRegularityDays - 1); d <= lastDay; ++d) {
            mRec.dayStates(d, off, cur);
            const bool known = maskSparseDay(cur);
            r.sriDays = static_cast<uint8_t>(r.sriDays + (known ? 1 : 0));
            if (havePrev) {
                sriAddDays(prev, cur, sum);
            }
            havePrev = true;
            uint8_t* t = prev;
            prev = cur;
            cur = t;
        }
        r.sri = sriValue(sum);
    }
    // Bed and wake times, and the debt, over the last seven nights found: the readiness's own
    // debt (Tracker::buildNight), so Last night and Regularity agree when nights are missing.
    const History& h = mRec.history();
    uint16_t beds[7], wakes[7], asleep[7];
    uint8_t n = 0;
    for (size_t k = 0; k < h.nights() && n < 7; ++k) {
        const NightBrief& b = h.night(k);
        if (b.found()) {
            beds[n] = b.startMinute;
            wakes[n] = b.endMinute;
            asleep[n] = b.asleepMin;
            ++n;
        }
    }
    r.nights = n;
    r.bedMean = clockMeanMin(beds, n);
    r.wakeMean = clockMeanMin(wakes, n);
    r.bedSpread = clockSpreadMin(beds, n);
    r.wakeSpread = clockSpreadMin(wakes, n);
    const int32_t debt = sleepDebt(asleep, n, mNeedMin);
    r.debt7 = static_cast<int16_t>(debt > INT16_MAX ? INT16_MAX : debt);
    r.valid = 1;
    mReg = r;
}

// ---------------------------------------------------------------------------------------------
// TrackerSink
// ---------------------------------------------------------------------------------------------

void Service::minuteSettled(const Minute& m, Label label, int32_t energy)
{
    mRec.minuteSettled(m, label, energy);
    if (label != Label::Unknown) {
        const uint32_t b = m.utc / kBucketSec;
        mCurve[b % CustomMessage::kCurvePoints] = clampPoint(energy);
        mCurveBucket[b % CustomMessage::kCurvePoints] = b;
    }
}

void Service::nightSettled(const NightRecord& r)
{
    mRec.nightSettled(r);
    mSettled = true;
    LOG_INFO("night %lu settled: %u min asleep, readiness %u\n", static_cast<unsigned long>(yyyymmdd(r.day)),
             static_cast<unsigned>(r.report.asleepMin), static_cast<unsigned>(r.readiness.score));
}

void Service::daySettled(const DayRecord& r)
{
    mRec.daySettled(r);
}

void Service::forced(uint32_t fromUtc, uint32_t toUtc)
{
    mRec.forced(fromUtc, toUtc);
    LOG_WARNING("the span was full: %lu minutes settled as they stood\n",
                static_cast<unsigned long>((toUtc - fromUtc) / 60u));
}

// ---------------------------------------------------------------------------------------------
// The GUI
// ---------------------------------------------------------------------------------------------

uint8_t Service::learnNights() const
{
    const uint8_t n = mTracker.baselines().nights();
    return n;
}

int16_t Service::offsetMin() const
{
    if (mTracker.count() > 0) {
        return tzOffsetMin(mTracker.minute(mTracker.count() - 1));
    }
    const Clock c = clockNow();
    const int64_t local = static_cast<int64_t>(c.day) * 86400 + static_cast<int64_t>(c.minuteOfDay) * 60;
    return static_cast<int16_t>((local - static_cast<int64_t>(c.utc - c.utc % 60u)) / 60);
}

bool Service::lastNight(CustomMessage::NightData& out) const
{
    out = CustomMessage::NightData{};
    out.needMin = mNeedMin;
    out.learnNights = learnNights();
    out.tempNormX10 = mTracker.baselines().nightTempX10();
    out.valid = 1;
    const TrackerState& s = mTracker.state();
    NightRecord open;
    mTracker.openNight(open);
    if (s.started && s.lastDay > s.openDay && open.report.found) {
        fillNight(briefOf(open), out);
        out.flags |= CustomMessage::kNightSoFar;
        // A readiness worked out in the small hours is half a night's: shown from 04:00, as Home's.
        const size_t n = mTracker.count();
        if (n > 0 && mTracker.minute(n - 1).minuteOfDay < kMorningFromMin) {
            out.flags &= static_cast<uint8_t>(~CustomMessage::kNightReadiness);
        }
    } else if (mRec.history().nights() > 0) {
        fillNight(mRec.history().night(0), out);
    } else {
        return false;
    }
    if (out.normalX10 == 0) {
        out.normalX10 = mTracker.baselines().sleepingHrX10();
    }
    return true;
}

bool Service::nowFigures(HybridXLink::EnergyNow& out) const
{
    static_assert(static_cast<uint8_t>(HybridXLink::EnergyState::Awake) == static_cast<uint8_t>(Label::Awake) &&
                      static_cast<uint8_t>(HybridXLink::EnergyState::OffWrist) == static_cast<uint8_t>(Label::OffWrist) &&
                      static_cast<uint8_t>(HybridXLink::EnergyState::Nap) == static_cast<uint8_t>(Label::Nap),
                  "energy_now.json carries X Energy's Label codes");
    static_assert(static_cast<uint8_t>(HybridXLink::EnergyDriver::SleepDebt) == static_cast<uint8_t>(Driver::SleepDebt) &&
                      static_cast<uint8_t>(HybridXLink::EnergyDriver::ShortNight) == static_cast<uint8_t>(Driver::ShortNight),
                  "energy_now.json carries X Energy's Driver codes");
    out = HybridXLink::EnergyNow{};
    const size_t count = mTracker.count();
    if (count == 0) {
        return false;
    }
    const Minute& last = mTracker.minute(count - 1);
    out.utc = last.utc;
    out.day = last.day;
    out.minute = last.minuteOfDay;
    out.energyX10 = static_cast<uint16_t>(mTracker.energyNow() * 10u);
    out.state = static_cast<uint8_t>(mTracker.label(count - 1));
    out.charging = mCharging;
    out.learnNights = learnNights() > 3 ? 3 : learnNights();
    out.needMin = mNeedMin;   // the sleep need, for a reader's "short of need" (Hybrid Clock F5)

    CustomMessage::NightData n;
    if (lastNight(n) && (n.flags & CustomMessage::kNightFound)) {
        out.hasNight = true;
        out.nightDay = n.day;
        out.bedMinute = n.startMinute;
        out.wakeMinute = n.endMinute;
        out.asleepMin = n.asleepMin;
        out.wakeEnergyX10 = n.energyWake == CustomMessage::kNoPoint ? 0 : static_cast<uint16_t>(n.energyWake * 10u);
        out.nightSettled = (n.flags & CustomMessage::kNightSoFar) == 0;
        // Readiness is the morning's after the night, as Home shows it (from 04:00), all that day.
        if ((n.flags & CustomMessage::kNightReadiness) && n.day == last.day - 1 && last.minuteOfDay >= kMorningFromMin) {
            out.hasReadiness = true;
            out.readinessDay = last.day;
            out.readiness = n.readiness;
            out.driver = n.driver;
            out.soFar = !out.nightSettled;
        }
    }
    return true;
}

void Service::writeNowFile()
{
    HybridXLink::EnergyNow next;
    if (!nowFigures(next) || !nowFileDue(mHaveNowFile, mNowFile, mNowFileUtc, next)) {
        return;
    }
    char text[HybridXLink::kEnergyNowMaxBytes];
    const size_t len = HybridXLink::encodeEnergyNow(next, text, sizeof(text));
    if (len == 0 || !mKernel.fs.mkdir(HybridXLink::kSharedDir) ||
        !XEnergyApp::SafeFile::write(mKernel.fs, HybridXLink::kEnergyNowPath, text, len)) {
        // Tried again next minute (mNowFile keeps the last good write).
        mRec.event(next.utc, "now_file_error", static_cast<int32_t>(len), 0);
        LOG_WARNING("could not write %s\n", HybridXLink::kEnergyNowPath);
        return;
    }
    mNowFile = next;
    mNowFileUtc = next.utc;
    mHaveNowFile = true;
}

void Service::sendAll()
{
    // Six: the GUI's queue holds ten.
    sendHome();
    sendNight();
    sendToday();
    sendTrends();
    sendRegularity();
    sendSettings();
}

void Service::sendHome()
{
    auto m = SDK::make_msg<CustomMessage::Home>(mKernel);
    if (!m) {
        return;
    }
    CustomMessage::HomeData& d = m->d;
    d = CustomMessage::HomeData{};
    const Clock c = clockNow();
    d.flags |= c.valid ? CustomMessage::kHomeClockOk : 0;
    d.flags |= mCharging ? CustomMessage::kHomeCharging : 0;
    d.flags |= mSaver ? CustomMessage::kHomeSaver : 0;
    d.learnNights = learnNights();
    const size_t count = mTracker.count();
    if (count > 0) {
        const Minute& last = mTracker.minute(count - 1);
        d.flags |= CustomMessage::kHomeStarted;
        d.utc = last.utc;
        d.minuteOfDay = last.minuteOfDay;
        d.energy = mTracker.energyNow();
        d.label = static_cast<uint8_t>(mTracker.label(count - 1));

        // The curve: the cache behind F, then the span (the last known minute of each bucket).
        const uint32_t lastBucket = last.utc / kBucketSec;
        const uint32_t firstBucket = lastBucket - (CustomMessage::kCurvePoints - 1u);
        for (uint32_t k = 0; k < CustomMessage::kCurvePoints; ++k) {
            const uint32_t b = firstBucket + k;
            const uint32_t i = b % CustomMessage::kCurvePoints;
            d.curve[k] = mCurveBucket[i] == b ? mCurve[i] : CustomMessage::kNoPoint;
        }
        for (size_t i = 0; i < count; ++i) {
            const Minute& mi = mTracker.minute(i);
            const uint32_t b = mi.utc / kBucketSec;
            if (b >= firstBucket && b <= lastBucket && mTracker.label(i) != Label::Unknown) {
                d.curve[b - firstBucket] = mTracker.energyAt(i);
            }
        }

        // This morning's readiness, until noon.
        CustomMessage::NightData n;
        if (lastNight(n) && n.day == last.day - 1 && last.minuteOfDay >= kMorningFromMin && last.minuteOfDay < kMorningToMin &&
            (n.flags & CustomMessage::kNightReadiness)) {
            d.flags |= CustomMessage::kHomeMorning;
            d.flags |= (n.flags & CustomMessage::kNightSoFar) ? CustomMessage::kHomeSoFar : 0;
            d.readiness = n.readiness;
            d.driver = n.driver;
        }
    }
    d.valid = 1;
    m.send();
}

void Service::sendNight()
{
    auto m = SDK::make_msg<CustomMessage::Night>(mKernel);
    if (!m) {
        return;
    }
    lastNight(m->d);
    m.send();
}

void Service::sendToday()
{
    auto m = SDK::make_msg<CustomMessage::Today>(mKernel);
    if (!m) {
        return;
    }
    CustomMessage::TodayData& d = m->d;
    d = CustomMessage::TodayData{};
    d.learnNights = learnNights();
    d.restingNormX10 = mTracker.baselines().restingHrX10();
    const size_t count = mTracker.count();
    if (count > 0) {
        const Minute& last = mTracker.minute(count - 1);
        DayRecord r;
        mTracker.dayRecord(last.day, r);
        d.day = r.day;
        d.restingX10 = r.restingX10;
        d.napMin = r.napMin;
        d.restMin = r.restMin;
        d.raisedMin = r.raisedMin;
        d.energyNow = mTracker.energyNow();
        if (r.any) {
            d.flags |= CustomMessage::kTodayAny;
            d.energyMin = r.energyMin;
            d.energyMax = r.energyMax;
            sinceWaking(last, d);
        }
        // The newest spells, oldest first.
        d.spellTotal = r.spellCount;
        const uint8_t first = r.spellCount > CustomMessage::TodayData::kSpells
                                  ? static_cast<uint8_t>(r.spellCount - CustomMessage::TodayData::kSpells)
                                  : 0;
        for (uint8_t k = first; k < r.spellCount; ++k) {
            CustomMessage::TodaySpell& s = d.spells[d.spellCount++];
            s.startMinute = r.spells[k].startMinute;
            s.minutes = r.spells[k].minutes;
            s.kind = static_cast<uint8_t>(r.spells[k].kind);
            s.hr = r.spells[k].hr;
        }
        // Today's check-in, by the local clock.
        const CheckIn& ci = mExtras.lastCheckIn;
        if (ci.feel > 0 && ci.utc > 0) {
            const int64_t local = static_cast<int64_t>(ci.utc) + static_cast<int64_t>(tzOffsetMin(last)) * 60;
            if (local >= 0 && local / 86400 == last.day) {
                d.flags |= CustomMessage::kTodayCheckIn;
                d.feel = ci.feel;
                d.tags = ci.tags;
                d.checkInMinute = static_cast<uint16_t>((local % 86400) / 60);
            }
        }
    }
    d.valid = 1;
    m.send();
}

void Service::sinceWaking(const Minute& last, CustomMessage::TodayData& d) const
{
    // The day's range from midnight shows last night's bedtime low every morning: from waking
    // is what the day did. The night that ended this morning, ten minutes or more ago.
    CustomMessage::NightData n;
    if (!lastNight(n) || !(n.flags & CustomMessage::kNightFound) || n.day != last.day - 1) {
        return;
    }
    const int64_t wakeLocal = static_cast<int64_t>(last.day) * 86400 + static_cast<int64_t>(n.endMinute) * 60;
    const int64_t wake = wakeLocal - static_cast<int64_t>(offsetMin()) * 60;
    if (wake <= 0 || wake + 600 > static_cast<int64_t>(last.utc)) {
        return;
    }
    const uint32_t wakeUtc = static_cast<uint32_t>(wake);
    uint8_t lo = 255;
    uint8_t hi = 0;
    auto take = [&](uint8_t e) {
        if (e <= 100) {
            lo = e < lo ? e : lo;
            hi = e > hi ? e : hi;
        }
    };
    take(n.energyWake);   // the core's own, at the wake
    // Behind F: the curve's ten-minute points from the first whole bucket after the wake.
    const uint32_t lastBucket = last.utc / kBucketSec;
    for (size_t i = 0; i < CustomMessage::kCurvePoints; ++i) {
        const uint32_t b = mCurveBucket[i];
        if (b * kBucketSec >= wakeUtc && b <= lastBucket) {
            take(mCurve[i]);
        }
    }
    // In the span: every minute.
    for (size_t i = 0; i < mTracker.count(); ++i) {
        if (mTracker.minute(i).utc >= wakeUtc && mTracker.label(i) != Label::Unknown) {
            take(mTracker.energyAt(i));
        }
    }
    take(mTracker.energyNow());
    if (lo <= hi) {
        d.energyMin = lo;
        d.energyMax = hi;
        d.flags |= CustomMessage::kTodaySinceWake;
    }
}

void Service::sendTrends()
{
    auto m = SDK::make_msg<CustomMessage::Trends>(mKernel);
    if (!m) {
        return;
    }
    CustomMessage::TrendsData& d = m->d;
    d = CustomMessage::TrendsData{};
    d.needMin = mNeedMin;
    d.normalX10 = mTracker.baselines().sleepingHrX10();
    std::memset(d.energyWake, CustomMessage::kNoPoint, sizeof(d.energyWake));
    const History& h = mRec.history();
    const size_t n = h.nights() < CustomMessage::TrendsData::kNights ? h.nights() : CustomMessage::TrendsData::kNights;
    if (n > 0) {
        d.lastDay = h.night(0).day;
    }
    for (size_t back = 0; back < n; ++back) {
        const NightBrief& b = h.night(back);
        const size_t i = CustomMessage::TrendsData::kNights - 1 - back;
        const int32_t off = d.lastDay - b.day;
        d.dayOffset[i] = static_cast<uint8_t>(off < 0 ? 0 : (off > 254 ? 254 : off));
        if (b.found()) {
            d.asleepMin[i] = b.asleepMin;
            d.energyWake[i] = b.energyWake;
            d.lowest30X10[i] = b.lowest30X10;   // 0 when the night had no trusted heart rate
        }
    }
    d.nights = static_cast<uint8_t>(n);
    d.valid = 1;
    m.send();
}

void Service::sendRegularity()
{
    auto m = SDK::make_msg<CustomMessage::Regularity>(mKernel);
    if (!m) {
        return;
    }
    m->d = mReg;
    m->d.needMin = mNeedMin;
    m.send();
}

void Service::sendSettings()
{
    auto m = SDK::make_msg<CustomMessage::Settings>(mKernel);
    if (!m) {
        return;
    }
    CustomMessage::SettingsData& d = m->d;
    d = CustomMessage::SettingsData{};
    d.needMin = mNeedMin;
    d.saver = mSaver ? 1 : 0;
    d.clockOk = clockNow().valid ? 1 : 0;
    d.starts = mExtras.starts;
    d.writeErrors = mRec.writeErrors();
    if (mExtras.firstUtc > 0 && mLastMinuteUtc >= mExtras.firstUtc) {
        const uint32_t days = (mLastMinuteUtc - mExtras.firstUtc) / 86400u + 1u;
        d.daysRecorded = static_cast<uint16_t>(days > 65535u ? 65535u : days);
    }
    std::snprintf(d.version, sizeof(d.version), "%s", BUILD_VERSION);
    d.valid = 1;
    m.send();
}

void Service::onCheckIn(uint8_t feel, uint8_t tags)
{
    CheckIn c;
    c.utc = static_cast<uint32_t>(std::time(nullptr));
    c.feel = feel;
    c.tags = static_cast<uint8_t>(tags & kTagAll);
    if (c.feel < 1 || c.feel > 5) {
        return;
    }
    mRec.checkIn(c);
    mExtras.lastCheckIn = c;
    save();
    sendToday();
}

void Service::onSaver(bool on)
{
    if (on == mSaver) {
        sendSettings();
        return;
    }
    mSaver = on;
    writeConfig();
    mRec.event(static_cast<uint32_t>(std::time(nullptr)), "saver", on ? 1 : 0, 0);
    sendSettings();
    sendHome();
}

void Service::onNeed(uint16_t minutes)
{
    int32_t v = minutes;
    v = v < XEnergyConfig::kNeedMin ? XEnergyConfig::kNeedMin : (v > XEnergyConfig::kNeedMax ? XEnergyConfig::kNeedMax : v);
    v = (v + XEnergyConfig::kNeedStep / 2) / XEnergyConfig::kNeedStep * XEnergyConfig::kNeedStep;
    mNeedMin = static_cast<uint16_t>(v);
    mTracker.setNeedMin(mNeedMin);
    writeConfig();
    regularity();
    sendSettings();
    sendNight();
    sendRegularity();
}
