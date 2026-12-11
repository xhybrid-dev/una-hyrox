/**
 ******************************************************************************
 * @file    Service.hpp
 * @brief   X Energy's service (x-energy/docs/NOTES.md, "SL2"): a resident
 *          logger that runs from boot. Each minute it sums the sensors into a
 *          Minute (MinuteBuilder), hands it to the Tracker, which keeps Energy,
 *          the night and the day live, and writes the files through the
 *          Recorder. It never exits because its screen closed.
 ******************************************************************************
 */

#ifndef XENERGY_SERVICE_HPP
#define XENERGY_SERVICE_HPP

#include <cstddef>
#include <cstdint>
#include <memory>

#include "Commands.hpp"
#include "EnergyNow.hpp"
#include "HeartPlan.hpp"
#include "MinuteBuilder.hpp"
#include "Recorder.hpp"
#include "ServiceDataIo.hpp"
#include "Tracker.hpp"

#include "SDK/AppConfig/AppConfig.hpp"
#include "SDK/Kernel/KernelProviderService.hpp"
#include "SDK/SensorLayer/SensorConnection.hpp"
#include "SDK/SensorLayer/SensorDataBatch.hpp"
#include "SDK/SensorLayer/SensorTypes.hpp"

class Service : public XEnergy::TrackerSink
{
public:
    explicit Service(SDK::Kernel& kernel);
    virtual ~Service() = default;

    void run();

    // TrackerSink: the Recorder's, and the 24-hour curve.
    void minuteSettled(const XEnergy::Minute& m, XEnergy::Label label, int32_t energy) override;
    void nightSettled(const XEnergy::NightRecord& r) override;
    void daySettled(const XEnergy::DayRecord& r) override;
    void forced(uint32_t fromUtc, uint32_t toUtc) override;

private:
    struct Clock {
        uint32_t utc         = 0;
        int32_t  day         = 0;   ///< local date
        uint16_t minuteOfDay = 0;   ///< local
        bool     valid       = false;   ///< the clock has a real date
    };
    Clock clockNow() const;

    // --- start and stop ---
    void start();
    void stop();
    void readConfig();
    void writeConfig();
    void readZones();
    void reloadSpan(const XEnergy::TrackerState& s);
    void fillCurve();

    // --- sensors ---
    void connectSensors();
    void heartForMinute(const Clock& c);
    void onSensor(uint16_t handle, SDK::Sensor::DataBatch& batch);

    // --- the minute ---
    void beginMinute(const Clock& c);
    void closeMinute(const Clock& c, bool stopping);
    void save();
    void regularity();
#ifdef SIMULATOR
    /// The simulator has no accelerometer: Software/Output/sim_motion says "still", "moving" or
    /// "off", and the minute gets arm angles to match (none: still from 23:00 to 07:00, else moving).
    void simMotion();
#endif

    // --- the GUI ---
    void sendAll();
    void sendHome();
    void sendNight();
    void sendToday();
    /// Today's Energy range from this morning's waking (NightData's end) to now, if there is one.
    void sinceWaking(const XEnergy::Minute& last, CustomMessage::TodayData& d) const;
    void sendTrends();
    void sendRegularity();
    void sendSettings();
    void onCheckIn(uint8_t feel, uint8_t tags);
    void onSaver(bool on);
    void onNeed(uint16_t minutes);

    /// The night Last night shows: the open one once it is past midnight and a sleep is found,
    /// else the last settled. False if there is none.
    bool lastNight(CustomMessage::NightData& out) const;
    uint8_t learnNights() const;
    int16_t offsetMin() const;   ///< local minus UTC, from the last minute

    // --- the family (NOTES "SL3") ---
    /// The family's figures as they stand: false before the first minute.
    bool nowFigures(HybridXLink::EnergyNow& out) const;
    /// Rewrites ../SharedData/HybridX/energy_now.json when NowFile.hpp says it is due.
    void writeNowFile();

    SDK::Kernel& mKernel;

    SDK::Sensor::Connection mAccel;
    SDK::Sensor::Connection mHeart;
    SDK::Sensor::Connection mTemp;
    SDK::Sensor::Connection mBattLevel;
    SDK::Sensor::Connection mBattCharge;
    bool mHeartOn     = false;
    bool mHeartPlanOff = false;   ///< Battery saver has heart rate off this minute

    // The core. The span is a member: the SDK keeps the service in static storage.
    XEnergyApp::ServiceDataIo     mIo;
    XEnergy::Recorder             mRec;
    XEnergy::TrackerStorage<1440> mSpan;
    XEnergy::Tracker              mTracker;
    XEnergy::MinuteBuilder        mBuilder;
    XEnergy::HeartPlan            mPlan;
    XEnergy::AppExtras            mExtras;
    std::unique_ptr<SDK::AppConfig> mConfig;

    // Settings.
    bool     mSaver   = false;
    uint16_t mNeedMin = 480;

    // The minute being built.
    bool     mClockOk        = false;
    uint32_t mMinuteUtc      = 0;   ///< its start (a whole minute)
    uint32_t mMinuteEndUtc   = 0;
    uint32_t mMinuteStartMs  = 0;
    int32_t  mMinuteDay      = 0;
    uint16_t mMinuteOfDay    = 0;
    bool     mMinuteOpen     = false;
    uint32_t mLastMinuteUtc  = 0;   ///< the last minute handed to the Tracker
    uint8_t  mSinceSave      = 0;
    bool     mSettled        = false;   ///< a night settled during the last add

    // Battery.
    bool     mCharging     = false;
    int16_t  mBattPct      = -1;
    uint32_t mBattHour     = 0;

    // The GUI.
    bool mGuiStarted = false;

    // energy_now.json as last written (NowFile.hpp decides when to write again).
    HybridXLink::EnergyNow mNowFile;
    uint32_t               mNowFileUtc  = 0;
    bool                   mHaveNowFile = false;

    // The 24-hour curve: Energy at the last known minute of each ten-minute bucket behind F.
    uint8_t  mCurve[CustomMessage::kCurvePoints] = {};
    uint32_t mCurveBucket[CustomMessage::kCurvePoints] = {};

    // Regularity over the last seven days, worked out at each settle (two days at a time).
    CustomMessage::RegularityData mReg;
    uint8_t mDayA[1440] = {};
    uint8_t mDayB[1440] = {};
};

#endif // XENERGY_SERVICE_HPP
