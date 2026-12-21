/**
 ******************************************************************************
 * @file    Service.hpp
 * @brief   Hybrid Clock's service. A face's service, as the SDK's faces have it: it lives as long as
 *          its GUI does (it leaves on COMMAND_APP_NOTIF_GUI_STOP, or after a five second grace if no
 *          GUI ever comes up), reads the clock once a turn round the loop and sizes its wait from that
 *          reading (Docs/writing-a-clockface.md, step 3).
 *
 * What it does, all of it decided by the pure core (Libs/Core, host-tested):
 *   - reads the family's shared files (FamilyReader) at start, on each GUI resume, every ten minutes
 *     and at midnight, and builds the face from them (FaceBuilder);
 *   - keeps the watch's own movement, a fortnight, in history.txt (DayHistory, FaceStore);
 *   - lights the screen on a wrist raise (LightPolicy) and tells the GUI to play its flourish;
 *   - sends the GUI snapshots, never deltas: the local time once a minute, the view whenever it changes.
 * It subscribes to nothing the face does not draw: the battery, the day's steps and active minutes, and
 * the wrist. Everything it learns about itself goes to Logs/face_events.csv in the app's folder.
 *
 * The GUI keeps its own clock (FaceClock), so nothing here stands between the wearer and the time.
 ******************************************************************************
 */

#ifndef HYBRID_CLOCK_SERVICE_HPP
#define HYBRID_CLOCK_SERVICE_HPP

#include <cstddef>
#include <cstdint>

#include "Commands.hpp"
#include "DayHistory.hpp"
#include "FaceBuilder.hpp"
#include "FaceClock.hpp"
#include "FaceConfig.hpp"
#include "FamilyReader.hpp"
#include "FrameWatch.hpp"
#include "LightLog.hpp"
#include "LightPolicy.hpp"

#include "SDK/Kernel/KernelProviderService.hpp"
#include "SDK/SensorLayer/SensorConnection.hpp"
#include "SDK/SensorLayer/SensorDataBatch.hpp"
#include "SDK/SensorLayer/SensorTypes.hpp"

class Service
{
public:
    explicit Service(SDK::Kernel& kernel);
    virtual ~Service() = default;

    void run();

private:
    /// The local time now, with the watch's display preferences.
    HybridClock::ClockData clockNow(uint32_t* utc = nullptr) const;

    // --- start and stop ---
    void start();
    void stop(const char* why);

    // --- time-driven work ---
    void onMinute(const HybridClock::ClockData& c);
    void onNewDay(const HybridClock::ClockData& c);

    // --- sensors and the light ---
    void connectSensors();
    void applyWrist(bool on);
    void onSensor(uint16_t handle, SDK::Sensor::DataBatch& batch);
    void maybeLight(uint32_t nowMs);
    bool backlightOn(uint32_t timeoutMs);
    void refreshSettings();

    // --- the family's files and the face ---
    /// Read the family's files now, unless the last read was under @p minGapMs ago; true if it read.
    bool readFamilyNow(const char* why, uint32_t minGapMs);
    void feedHistory(const HybridClock::ClockData& c);
    void saveHistoryNow();
    void loadSettingsFiles();

    // --- the GUI ---
    void sendClock();
    void sendView(bool force);
    void sendWake();

    // --- the log ---
    void event(const char* what, const char* detail, bool flushNow = false);
    void flushEvents();
    void rotateLog();

    SDK::Kernel& mKernel;

    SDK::Sensor::Connection mBattLevel;
    SDK::Sensor::Connection mBattCharge;
    SDK::Sensor::Connection mWrist;
    SDK::Sensor::Connection mSteps;
    SDK::Sensor::Connection mActive;

    // What the sensors last said (-1 until they have).
    int32_t mStepsDay   = -1;
    int32_t mActiveDay  = -1;
    int16_t mBatteryPct = -1;
    int8_t  mCharging   = -1;

    // The face.
    HybridClock::FaceConfig mCfg;
    HybridClock::DayHistory mHistory;
    HybridClock::FamilyData mFamily;
    bool                    mFamilyRead  = false;
    uint32_t                mFamilyMs    = 0;
    HybridClock::FaceView   mLastView;
    bool                    mSentView    = false;
    uint8_t                 mLoggedMood  = 255;   ///< the voice last written to the log, so it is written when it changes
    char                    mLoggedHead[HybridClock::kHeadChars] = {};
    uint32_t                mLoggedEnergy = 0xFFFFFFFFu;   ///< X Energy's part last written to the log (F5)

    // The GUI and the light.
    bool                     mGuiStarted = false;
    bool                     mWristOn    = false;
    HybridClock::FrameWatch  mFrames;
    HybridClock::LightLog    mLightLog;
    uint16_t                 mLightLogged = 0;   ///< light decisions written to the log today (capped; the counts go on)

    // The watch's display preferences, and the loop's place in time.
    bool     mIs12h       = false;
    bool     mMonthFirst  = false;
    int32_t  mDay         = -1;    ///< the local day the loop is in
    uint32_t mMinuteKey   = 0;     ///< utc / 60 of the last minute handled
    int32_t  mHourKey     = -1;    ///< day * 24 + hour of the last history save
    uint32_t mStartMs     = 0;
    uint32_t mGraceFromMs = 0;   ///< when start() finished: the GUI's startup grace runs from here

    // Fixed buffers: no allocation in the loop.
    static constexpr size_t kEventBuf = 1024;
    char     mScratch[HybridClock::kFamilyScratch] = {};
    char     mEvents[kEventBuf] = {};
    size_t   mEventsLen   = 0;
    uint32_t mWriteErrors = 0;
};

#endif // HYBRID_CLOCK_SERVICE_HPP
