
#include "Service.hpp"

#include <algorithm>
#include <ctime>
#include <cmath>
#include <memory>
#include <new>
#include <cstring>
#include <cstdio>
#include <utility>

#include "Settings.hpp"
#include "ActivitySummary.hpp"
#include "Track.hpp"
#include "SDK/Tools/FirmwareVersion.hpp"
#include "SDK/Messages/SensorLayerMessages.hpp"
#include "SDK/Messages/AccessoryMessages.hpp"
#include "SDK/Messages/MessageGuard.hpp"
#include "SDK/Utils/Utils.hpp"
#include "SDK/Timer/Timer.hpp"

#include "SDK/SensorLayer/DataParsers/SensorDataParserGpsLocation.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserGpsSpeed.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserGpsDistance.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserPressure.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserHeartRateEx.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserBatteryLevel.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserBatteryMetrics.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserWristMotion.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserFusionRaw.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserRunningCadence.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserGrade.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserHeartRateMetrics.hpp"
#include "SDK/AppConfig/AppConfig.hpp"

// HybridX Run
#include "AppConfigFields.hpp"
#include "SafeFile.hpp"
#include "ActivityLink.hpp"
#include "StreakNow.hpp"
#include "TrainingLoad.hpp"
#include "Vo2TrailIngest.hpp"
#include "Treadmill.hpp"
#include "Vo2Rescore.hpp"
#include "Vo2WindowFile.hpp"

#include "SDK/Calibration/StrideMath.hpp"
#include "SDK/Workout/StepLabel.hpp"

#define LOG_MODULE_PRX      "Service"
#define LOG_MODULE_LEVEL    LOG_LEVEL_INFO
#include "SDK/UnaLogger/Logger.h"

namespace {

/** @brief Convert speed (m/s) to pace (s/m). Returns 0 if speed is below threshold. */
static float getPace(float speed, float threshold)
{
    return (speed > threshold) ? (1.0f / speed) : 0.0f;
}

// Average speed per the FIT definition: total distance / active timer time.
// This is NOT the mean of the instantaneous speed samples -- a sample mean
// drifts away from distance/time because sub-threshold samples are dropped
// from the average while their seconds still count toward the duration. Using
// the totals keeps distance, duration and the reported average pace mutually
// consistent on every lap and session.
static float speedFromTotals(float distanceM, float activeTimeS)
{
    return (activeTimeS > 0.0f) ? (distanceM / activeTimeS) : 0.0f;
}

// HybridX Run: where the VO2max history and its public copy live.
constexpr const char* kVo2File    = "vo2.json";
constexpr const char* kBestsFile  = "bests.json";   // HybridX Run: personal bests
constexpr const char* kSharedDir  = "../SharedData/HybridX";
constexpr const char* kSharedFile = "../SharedData/HybridX/vo2max.json";

// A latched HR or speed reading counts for the VO2max windows only while it is
// this recent (both sensors report once a second).
constexpr uint32_t kVo2FreshMs = 2500;
/// A cadence sample older than this is not shown, recorded or averaged (a stalled sensor
/// must not leave its last value on the screen). The same limit as the VO2max inputs.
constexpr uint32_t kFormFreshMs = kVo2FreshMs;

} // namespace

Service::Service(SDK::Kernel &kernel)
        : mKernel(kernel)
        , mGuiStarted(false)
        , mSettings{}
        , mSettingsSerializer(mKernel, "settings.json")
        , mSummary{}
        , mActivitySummarySerializer(mKernel, "Activity/summary.json")
        , mActivityWriter(mKernel, "Activity")
        , mTrackMapBuilder{}
        , mSensorGpsLocation(SDK::Sensor::Type::GPS_LOCATION, skSamplePeriod, skSampleLatency)
        , mSensorGpsSpeed(SDK::Sensor::Type::GPS_SPEED, skSamplePeriod, skSampleLatency)
        , mSensorGpsDistance(SDK::Sensor::Type::GPS_DISTANCE, skSamplePeriod, skSampleLatency)
        , mSensorPressure(SDK::Sensor::Type::PRESSURE, skSamplePeriod, skSampleLatency)
        , mSensorHr(SDK::Sensor::Type::HEART_RATE_EX, skSamplePeriod, skSampleLatency)
        , mSensorBatteryLevel(SDK::Sensor::Type::BATTERY_LEVEL)
        , mSensorBatteryMetrics(SDK::Sensor::Type::BATTERY_METRICS, skSamplePeriod, skSampleLatency)
        , mSensorWristMotion(SDK::Sensor::Type::WRIST_MOTION)
        , mSensorFusion(SDK::Sensor::Type::FUSION_RAW, 1000.0f / skFusionSampleRateHz, 100)
        , mSensorRunningCadence(SDK::Sensor::Type::RUNNING_CADENCE, skSamplePeriod, skSampleLatency)
        , mSensorGrade(SDK::Sensor::Type::GRADE, skSamplePeriod, skSampleLatency)
        // A daily figure: once a minute is plenty. With the default period 0
        // the simulator's sensor never reported (its timer needs a period).
        , mSensorHrMetrics(SDK::Sensor::Type::HEART_RATE_METRICS_DAILY, 60000)
        , mTimeTracker(kernel.sys)
        , mAltitudeFilter(0.8f)
        , mAltitudeCounter()
        , mBatterySoc(kernel.sys)
        , mBatteryVoltage(kernel.sys)
        , mWristTiltDetector()
        , mCalibrator(mKernel.fs)
        , mTreadModel(mKernel.fs)
        , mTreadEstimator(mTreadModel)
        , mSchedule(mKernel.fs)
        , mJournal(mKernel.fs)
{
    mTimeCounter.init();
    mDistanceCounter.init();
    mSpeedCounter.init(0.5f, 300.0f);
    mSpeedFilter.init(0.5f, 300.0f);    // same valid range as the raw counter
    mHrCounter.init(20.0f, 300.0f);
    mAltitudeCounter.init(2.0f);

    WristTiltDetector::Config config{};
    config.sampleRateHz = skFusionSampleRateHz;
    mWristTiltDetector.setConfig(config);

    mWristTiltDetector.setListener(this);

    std::memcpy(mHrThresholds, CustomMessage::kHrThresholdsDefault, sizeof(mHrThresholds));
}

Service::~Service()
{
    closeVo2Log(false);   // HybridX Run: keep what a stopped app had logged
    disconnect();   // Cleanup resources
}

void Service::run()
{
    LOG_INFO("Started\n");

    // Initialize time
    mTimeTracker.init();

    // Get settings
    if (!mSettingsSerializer.load(mSettings)) {
        LOG_WARNING("Failed to load settings\n");
    }

    // Get summary
    if (!mActivitySummarySerializer.load(mSummary)) {
        LOG_WARNING("Failed to load activity summary\n");
    }

    // HybridX Run: the athlete's numbers and the VO2max history, and the personal bests.
    loadVo2();
    loadBests();

    // Recover any activity a previous boot left unfinished (power loss /
    // crash mid-recording), before any new track can start.
    if (mActivityWriter.recoverInterrupted()) {
        LOG_INFO("Recovered an interrupted activity\n");
        notifyNewActivity();
    }

    // Resume later: a run parked last time is offered when the GUI starts.
    checkParked();

    SDK::Timer guiInitTimeout(TIMER_SECONDS(5));
    guiInitTimeout.start();

    bool firstFix = false;

    std::time_t processedUtc = 0;

    while (true) {
        SDK::MessageBase *msg;
        if (mKernel.comm.getMessage(msg, mReplaying ? 0 : 500)) {
            // Command handling
            switch (msg->getType()) {

                // Kernel messages
                case SDK::MessageType::COMMAND_APP_STOP:
                    LOG_INFO("Force exit from the application\n");
                    if (mReplaying) {
                        endReplay(false);   // a parked run being brought back stays parked
                    }
                    disconnect();   // Cleanup resources
                    if (mTrackState != Track::State::INACTIVE) {
                        stopTrack(false);
                    }
                    // HybridX Run: a treadmill run still waiting for its distance keeps the
                    // estimate, so its .fit is closed and nothing is lost.
                    if (mAwaitingDistance) {
                        finishTreadmill(0.0f);
                    }
                    // We must release message because this is the last event.
                    mKernel.comm.releaseMessage(msg);
                    return;

                case SDK::MessageType::COMMAND_APP_NOTIF_GUI_RUN:
                    LOG_INFO("GUI is now running\n");
                    onStartGUI();
                    break;

                case SDK::MessageType::COMMAND_APP_NOTIF_GUI_STOP:
                    LOG_INFO("GUI has stopped\n");
                    onStopGUI();
                    break;

                // Custom messages
                case CustomMessage::SETTINGS_SAVE:  {
                    LOG_DEBUG("SETTINGS_SAVE\n");
                    handleEvent(*static_cast<CustomMessage::SettingsSave*>(msg));
                } break;

                case CustomMessage::VO2_PROFILE_SAVE:  {   // HybridX Run
                    handleEvent(*static_cast<CustomMessage::Vo2ProfileSave*>(msg));
                } break;

                case CustomMessage::TRACK_START:  {
                    LOG_DEBUG("TRACK_START\n");
                    handleEvent(*static_cast<CustomMessage::TrackStart*>(msg));
                } break;

                case CustomMessage::TRACK_STOP:  {
                    LOG_DEBUG("TRACK_STOP\n");
                    handleEvent(*static_cast<CustomMessage::TrackStop*>(msg));
                } break;

                case CustomMessage::TRACK_PARK:  {   // Resume later
                    parkTrack();
                } break;

                case CustomMessage::PARKED_RUN_ANSWER:  {   // Resume later
                    handleEvent(*static_cast<CustomMessage::ParkedRunAnswer*>(msg));
                } break;

                case CustomMessage::TRACK_PAUSE:  {
                    LOG_DEBUG("TRACK_PAUSE\n");
                    handleEvent(*static_cast<CustomMessage::TrackPause*>(msg));
                } break;

                case CustomMessage::TRACK_RESUME:  {
                    LOG_DEBUG("TRACK_RESUME\n");
                    handleEvent(*static_cast<CustomMessage::TrackResume*>(msg));
                } break;

                case CustomMessage::MANUAL_LAP:  {
                    LOG_DEBUG("MANUAL_LAP\n");
                    handleEvent(*static_cast<CustomMessage::ManualLap*>(msg));
                } break;

                case CustomMessage::INTERVALS_NEXT_PHASE:  {
                    LOG_DEBUG("INTERVALS_NEXT_PHASE\n");
                    handleEvent(*static_cast<CustomMessage::IntervalsNextPhase*>(msg));
                } break;

                case CustomMessage::WORKOUT_DETAILS_REQUEST:  {
                    LOG_DEBUG("WORKOUT_DETAILS_REQUEST\n");
                    handleEvent(*static_cast<CustomMessage::WorkoutDetailsRequest*>(msg));
                } break;

                case CustomMessage::TREADMILL_DISTANCE:  {   // HybridX Run
                    handleEvent(*static_cast<CustomMessage::TreadmillDistance*>(msg));
                } break;

                case CustomMessage::WORKOUT_END:  {
                    LOG_DEBUG("WORKOUT_END\n");
                    handleEvent(*static_cast<CustomMessage::WorkoutEnd*>(msg));
                } break;

                // Sensors messages
                case SDK::MessageType::EVENT_SENSOR_LAYER_DATA: {
                    auto event = static_cast<SDK::Message::Sensor::EventData*>(msg);
                    SDK::Sensor::DataBatch batch(event->data, event->count, event->stride);
                    handleSensorsData(event->handle, batch);
                } break;

                // External accessory link status (WP-S4) -> forward to GUI for
                // the pre-activity HR indicator.
                case SDK::MessageType::EVENT_ACCESSORY_STATUS: {
                    auto* evt = static_cast<SDK::Message::Accessory::EventStatus*>(msg);
                    LOG_INFO("Accessory status: state %u\n", evt->state);
                    sendGui<CustomMessage::AccessoryStatusUpd>(evt->state, evt->name);
                } break;

                default:
                    break;
            }
            // Release message after processing
            mKernel.comm.releaseMessage(msg);
        }


        // Periodic process
        if (mGuiStarted) {
            // Update time every second
            std::time_t utc = mTimeTracker.getExpectedUTC();

            if (processedUtc != utc) {
                processedUtc = utc;

                // GPS_LOCATION is subscribed once at GUI start so acquisition
                // begins on the pre-activity screen. That first attempt can lose
                // a ~100 ms connect race during app startup, which would strand
                // position logging for the entire session (distance/speed still
                // record via the kernel's own GPS_LOCATION listener, so the run
                // looks complete but has no map). Retry until it takes.
                if (mGpsWanted && !mSensorGpsLocation.isConnected()) {
                    connectGps();
                    if (mGpsInitialConnectFailed && mSensorGpsLocation.isConnected()) {
                        mGpsInitialConnectFailed = false;
                        LOG_INFO("GPS location subscription recovered after a lost startup connect\n");
                    }
                }

                // Send to GUI real "local time" to display
                std::tm tmNow = mTimeTracker.getLocalTime(std::time(nullptr));
                sendGui<CustomMessage::Time>(tmNow);

                sendGui<CustomMessage::Battery>(static_cast<uint8_t>(mBatterySoc.get()));

                // Update GPS fix
                if (mPreviousGpsFixState != mGps.fix) {
                    mPreviousGpsFixState = mGps.fix;

                    if (!firstFix) {
                        notifyFirstFix();
                        firstFix = true;
                    }
                    sendGui<CustomMessage::GpsFix>(mGps.fix);
                }

                if (mTrackState != Track::State::INACTIVE && !mReplaying) {
                    journal(RunVo2::Journal::Type::Tick, utc);
                    mTimeCounter.add(utc);
                    processTrack();
                    // Resume later: the journal reaches the disk every so often, so a stopped app loses little.
                    if (utc - mJournalFlushUtc >= static_cast<std::time_t>(RunVo2::JournalFile::kFlushSec)) {
                        mJournalFlushUtc = utc;
                        mJournal.flush();
                    }
                }
            }
        } else {
            // Just wait some time to see if GUI starts
            if (guiInitTimeout.expired()) {
                LOG_INFO("No activities, exiting service\n");
                return; // Exit app
            }
        }

        // Resume later: a parked run being brought back, a slice at a time, so messages are still answered.
        if (mReplaying) {
            replaySlice();
        }

        // After the periodic update, so a step that changed on this pass has
        // already dropped the last step's repeat.
        sendAlertRepeat();
    }
}

void Service::connectGps()
{
    if (!mSensorGpsLocation.isConnected()) {
        LOG_DEBUG("Connect to GPS sensor...\n");
        mSensorGpsLocation.connect();
    }
}

void Service::connectSensors()
{
    // Idempotent + self-healing: connect only sensors not already connected,
    // so a subscribe that lost the ~100 ms ack race at track start is retried
    // (pumped from processTrack each tick) instead of dropped for the whole
    // session. Already-connected sensors are skipped, so there is no churn.
    // HybridX Run: a treadmill run takes no GPS, altitude or grade.
    if (!mSensorBatteryLevel.isConnected())   { mSensorBatteryLevel.connect(); }
    if (!mSensorBatteryMetrics.isConnected()) { mSensorBatteryMetrics.connect(); }
    if (!mTreadmill && !mSensorGpsSpeed.isConnected())    { mSensorGpsSpeed.connect(); }
    if (!mTreadmill && !mSensorGpsDistance.isConnected()) { mSensorGpsDistance.connect(); }
    if (!mTreadmill && !mSensorPressure.isConnected())    { mSensorPressure.connect(); }
    if (!mSensorHr.isConnected())             { mSensorHr.connect(); }
    if (!mSensorFusion.isConnected())         { mSensorFusion.connect(); }
    if (!mSensorRunningCadence.isConnected()) { mSensorRunningCadence.connect(); }
    if (!mTreadmill && !mSensorGrade.isConnected())       { mSensorGrade.connect(); }

    mIsSensorsConnected = true;
}

void Service::disconnect()
{
    if (mIsSensorsConnected) {
        LOG_DEBUG("Disconnect from sensors...\n");

        mSensorGrade.disconnect();
        mSensorFusion.disconnect();
        mSensorRunningCadence.disconnect();
        mSensorHr.disconnect();
        mSensorPressure.disconnect();
        mSensorGpsSpeed.disconnect();
        mSensorGpsDistance.disconnect();
        mSensorBatteryLevel.disconnect();
        mSensorBatteryMetrics.disconnect();

        mIsSensorsConnected = false;
    }

    // The activity is over (stopTrack) or the app is stopping: GPS is no longer
    // wanted, so the run() retry must not re-wake it. Release unconditionally --
    // disconnect() is a no-op if never subscribed, and firing it whenever a
    // handle is held is what releases a listener whose connect-ack timed out
    // (isConnected() would be false in exactly that case).
    mGpsWanted = false;
    LOG_DEBUG("Disconnect from GPS sensor...\n");
    mSensorGpsLocation.disconnect();
}


// -- Resume later: what each sample does to the run (live and replayed) ------------------------

void Service::applyLoc(bool fix, float lat, float lon, float alt, uint32_t ts)
{
    mGps.timestamp = ts;
    mGps.fix       = fix;
    if (fix) {   // Do not change position if no fix
        mGps.latitude  = lat;
        mGps.longitude = lon;
        mGps.altitude  = alt;
        mGpsPosFresh   = true;    // consumed by the speed filter each tick
    }
    mGpsCatchUp.onLocation(fix, ts);
}

void Service::applySpeed(float mps, bool valid, bool deadReckoning)
{
    mGpsSpeedMs       = mps;  // raw instantaneous speed
    mGpsSpeedValid    = valid;
    mGpsDeadReckoning = deadReckoning;
    mGpsSpeedFresh    = true;   // consumed by the speed filter each tick
    mSpeedLastMs      = nowMs();   // HybridX Run
    mSpeedSeen        = true;
    if (mGpsSpeedValid && mGpsSpeedMs > mGpsSpeedPeakMs &&
        mGpsSpeedMs <= mSpeedCounter.getMaxValid()) {
        mGpsSpeedPeakMs = mGpsSpeedMs;   // for the maxima; see processTrack()
    }
}

void Service::applyGrade(float pct, bool valid)
{
    mGradeData.gradePct   = pct;
    mGradeData.gradeValid = valid;
    mGradeLastMs          = nowMs();   // HybridX Run
    mGradeSeen            = true;
}

void Service::applyDist(float metres, uint32_t ts)
{
    mDistanceCounter.add(metres);
    mDistFed = metres;
    mGpsCatchUp.onDistance(ts);
}

void Service::applyPressure(float pressure, float p0)
{
    if (!mAltitudeCounter.isValid()) {
        mSeaLevelPressure = p0;
    }
    const float altitude = SDK::SensorDataParser::Pressure::getAltitude(pressure, mSeaLevelPressure);
    const float filtered = mAltitudeFilter.execute(altitude);
    mAltitudeCounter.add(filtered);
}

void Service::applyHr(float bpm, float trust, uint8_t src, uint8_t opt, uint8_t ext)
{
    mHrCounter.add(bpm);
    mTrackData.hrTrustLevel = trust;
    mHrSource      = src;
    mHrOpticalBpm  = opt;
    mHrExternalBpm = ext;
    mHrLastMs      = nowMs();   // HybridX Run
    mHrSeen        = true;
}

void Service::applyCadence(float spm, bool valid)
{
    mRunningCadence.cadenceSpm   = spm;
    mRunningCadence.cadenceValid = valid;
    mCadenceLastMs               = nowMs();   // HybridX Run: for the freshness test
    mCadenceSeen                 = true;
}

void Service::applyBattery(float soc)
{
    mBatterySoc.set(soc);
}

void Service::applyBatteryVoltage(float volts)
{
    mBatteryVoltage.set(volts);
}

void Service::handleSensorsData(uint16_t handle, SDK::Sensor::DataBatch& data)
{
    // Resume later: while a parked run replays, the journal is the only source of samples.
    if (mReplaying) {
        return;
    }

    if (mSensorGpsLocation.matchesDriver(handle)) {
        SDK::SensorDataParser::GpsLocation parser(data[0]);
        if (parser.isDataValid()) {
            const bool fix = parser.isCoordinatesValid();
            float lat = mGps.latitude;   // no fix: the position stays
            float lon = mGps.longitude;
            float alt = mGps.altitude;
            if (fix) {
                parser.getCoordinates(lat, lon, alt);
            }
            const uint32_t ts = static_cast<uint32_t>(parser.getTimestamp());
            journal(RunVo2::Journal::Type::Loc, ts, lat, lon, alt, fix ? 1u : 0u);
            applyLoc(fix, lat, lon, alt, ts);
        }
    } else if (mSensorGpsSpeed.matchesDriver(handle)) {
        SDK::SensorDataParser::GpsSpeed parser(data[0]);
        if (parser.isDataValid()) {
            const float v = parser.getSpeed();  // raw instantaneous speed
            const bool valid = parser.isSpeedValid();
            const bool dr    = parser.isDeadReckoning();
            journal(RunVo2::Journal::Type::Speed, 0, v, 0.0f, 0.0f, valid ? 1u : 0u, dr ? 1u : 0u);
            applySpeed(v, valid, dr);
        }
    } else if (mSensorGrade.matchesDriver(handle)) {
        SDK::SensorDataParser::Grade parser(data[0]);
        if (parser.isDataValid()) {
            const float pct  = parser.getGradePct();
            const bool valid = parser.isGradeValid();
            journal(RunVo2::Journal::Type::Grade, 0, pct, 0.0f, 0.0f, valid ? 1u : 0u);
            applyGrade(pct, valid);
        }
    } else if (mSensorGpsDistance.matchesDriver(handle)) {
        SDK::SensorDataParser::GpsDistance parser(data[0]);
        if (parser.isDataValid()) {
            // The odometer may start again from nothing when the app is reopened: the first
            // sample after a resume sets the offset, so a resumed run goes on from where it was.
            if (mDistRebase) {
                mDistOffset  = mDistFed - parser.getDistance();
                mDistRebase  = false;
            }
            const float fed = parser.getDistance() + mDistOffset;
            const uint32_t ts = static_cast<uint32_t>(parser.getTimestamp());
            journal(RunVo2::Journal::Type::Dist, ts, fed);   // what the counter was given
            applyDist(fed, ts);
        }
    } else if (mSensorPressure.matchesDriver(handle)) {
        SDK::SensorDataParser::Pressure parser(data[0]);
        if (parser.isDataValid()) {
            const float pa = parser.getPressure();
            const float p0 = parser.getP0();
            journal(RunVo2::Journal::Type::Pressure, 0, pa, p0);
            applyPressure(pa, p0);
        }
    } else if (mSensorHr.matchesDriver(handle)) {
        SDK::SensorDataParser::HeartRateEx parser(data[0]);
        if (parser.isDataValid()) {
            const float bpm   = parser.getBpm();           // arbitrated (kernel's choice)
            const float trust = parser.getTrustLevel();
            const uint8_t src = static_cast<uint8_t>(parser.getSource());
            const uint8_t opt = static_cast<uint8_t>(parser.getOpticalBpm());
            const uint8_t ext = static_cast<uint8_t>(parser.getExternalBpm());
            journal(RunVo2::Journal::Type::Hr, 0, bpm, trust, 0.0f, src, opt, ext);
            applyHr(bpm, trust, src, opt, ext);
        }
    } else if (mSensorHrMetrics.matchesDriver(handle)) {
        // HybridX Run: the watch's daily resting HR, for the VO2max estimate.
        SDK::SensorDataParser::HeartRateMetrics parser(data[0]);
        if (parser.isDataValid()) {
            // Only a plausible figure replaces the last one: the daily value
            // reads 0 after midnight until today's exists, and a run that
            // crosses midnight must not lose it. Kept in vo2.json too, for a
            // run that ends before the sensor first reports.
            const float   rhr = parser.getRhr();
            const uint8_t bpm = (rhr > 0.0f && rhr < 255.0f) ? static_cast<uint8_t>(rhr + 0.5f) : 0;
            if (RunVo2::plausibleRestHr(bpm)) {
                if (bpm != mVo2Input.watchRestHr) {
                    LOG_INFO("Resting HR from the watch: %u\n", bpm);
                }
                mVo2Input.watchRestHr = bpm;
                mVo2History.setWatchRestHr(bpm);
            } else {
                LOG_DEBUG("Resting HR from the watch ignored: %u\n", bpm);
            }
        }
    } else if (mSensorBatteryLevel.matchesDriver(handle)) {
        SDK::SensorDataParser::BatteryLevel parser(data[0]);
        if (parser.isDataValid()) {
            const float soc = parser.getCharge();
            journal(RunVo2::Journal::Type::Battery, 0, soc);
            applyBattery(soc);
        }
    } else if (mSensorBatteryMetrics.matchesDriver(handle)) {
        SDK::SensorDataParser::BatteryMetrics parser(data[0]);
        if (parser.isDataValid()) {
            const float volts = parser.getVoltage();
            journal(RunVo2::Journal::Type::BatteryV, 0, volts);
            applyBatteryVoltage(volts);
        }
    } else if (mSensorWristMotion.matchesDriver(handle)) {
        SDK::SensorDataParser::WristMotion parser(data[0]);
        if (parser.isDataValid()) {
            LOG_DEBUG("Wrist Motion detected\n");
            backlightOn();
        }
    } else if (mSensorRunningCadence.matchesDriver(handle)) {
        SDK::SensorDataParser::RunningCadence parser(data[0]);
        if (parser.isDataValid()) {
            const float spm  = parser.getCadenceSpm();
            const bool valid = parser.isCadenceValid();
            journal(RunVo2::Journal::Type::Cadence, 0, spm, 0.0f, 0.0f, valid ? 1u : 0u);
            applyCadence(spm, valid);
        }
    } else if (mSensorFusion.matchesDriver(handle)) {
        static constexpr uint16_t kBatchSize = 10u;
        TiltImuSample batch[kBatchSize];
        uint16_t batchLen = 0;

        for (uint16_t i = 0; i < data.size(); i++) {
            SDK::SensorDataParser::FusionRaw parser(data[i]);
            if (parser.isDataValid()) {
                SDK::SensorDataParser::FusionRaw::Data sample{};
                parser.getData(sample);
                batch[batchLen].ayLsb = sample.accel.y;
                batch[batchLen].azLsb = sample.accel.z;
                batch[batchLen].gxLsb = sample.gyro.x;
                batch[batchLen].timestampMs = parser.getTimestamp();
                //LOG_DEBUG("AY: %d, GX: %d\n", sample.accel.y, sample.gyro.x);
                ++batchLen;

                if (batchLen == kBatchSize) {
                    mWristTiltDetector.addBatch(batch, kBatchSize);
                    batchLen = 0;
                }
            }
        }

        if (batchLen > 0u) {
            mWristTiltDetector.addBatch(batch, batchLen);
        }
    }
}


void Service::onStartGUI()
{
    mGuiStarted = true;

    setCapabilities();
    requestAccessoryPrepare();   // pre-warm external HR while on the pre-activity screen

    // GPS stays wanted from the pre-activity screen until the activity ends
    // (cleared in disconnect()), so the run() loop keeps it connected during the
    // activity but never re-wakes the GNSS on the post-activity summary screen.
    mGpsWanted = true;

    // Subscribe to GPS to get fix. If this first attempt loses the ~100 ms
    // startup ack race, the run() loop retries; track the outcome so the retry
    // logs the recovery (and field logs reveal how often the race fires).
    connectGps();
    mGpsInitialConnectFailed = !mSensorGpsLocation.isConnected();
    if (mGpsInitialConnectFailed) {
        LOG_WARNING("GPS location subscribe lost the startup race; will retry\n");
    }

    mSensorWristMotion.connect();
    mSensorHrMetrics.connect();   // HybridX Run: resting HR

    sendInitialInfoToGui();
    scanWorkouts();
    sendWorkoutList();
}

void Service::onStopGUI()
{
    mGuiStarted = false;

    // HybridX Run: the app is closing while a treadmill run waits for its distance (the
    // service then exits without an APP_STOP of its own): keep the estimate, so the .fit is
    // closed and Streak hears of the run.
    if (mAwaitingDistance) {
        finishTreadmill(0.0f);
    }

    requestAccessoryRelease();
    mSensorWristMotion.disconnect();
    mSensorHrMetrics.disconnect();
}

void Service::handleEvent(const CustomMessage::TrackStart& event)
{
    // Resume later: a parked run waits for its answer first; starting would lose it.
    if (mParked || mReplaying) {
        LOG_WARNING("Start ignored: a parked run is waiting\n");
        return;
    }

    // We can synchronize the time because we haven't started the track yet,
    // and the GPS could have already updated the current time.
    mTimeTracker.init();

    // A treadmill run that never got its distance keeps its estimate before a new one starts.
    if (mAwaitingDistance) {
        finishTreadmill(0.0f);
    }

    // A workout from the list replaces any armed intervals.
    mWorkoutRequested = event.workout;
    mIntervalsMode    = event.intervalsMode && event.workout == CustomMessage::TrackStart::kNoWorkout;
    // HybridX Run: the treadmill setting applies to a plain run only, for now (NOTES, "Treadmill").
    mTreadmill        = mSettings.treadmill && !event.intervalsMode && event.workout == CustomMessage::TrackStart::kNoWorkout;

    startTrack(mTimeTracker.getExpectedUTC());
}

void Service::handleEvent(const CustomMessage::TrackStop& event)
{
    stopTrack(event.discard);
    // After a run, a completed workout is no longer today's to offer. The
    // list itself is left as it is: the GUI may be reading it.
    sendWorkoutList();
}

void Service::handleEvent(const CustomMessage::SettingsSave& event)
{
    bool updCaps = mSettings.phoneNotifEn != event.settings.phoneNotifEn;
    mSettings = event.settings;
    mSettingsSerializer.save(event.settings);

    if (updCaps) {
        setCapabilities();
    }
}

void Service::handleEvent(const CustomMessage::TrackPause& /*event*/)
{
    pauseTrack(true);
}

void Service::handleEvent(const CustomMessage::TrackResume& /*event*/)
{
    pauseTrack(false);
}

void Service::handleEvent(const CustomMessage::ManualLap& /*event*/)
{
    // In a workout each step is a lap: the lap button moves to the next.
    if (mWorkoutMode) {
        nextStep();
        return;
    }
    journal(RunVo2::Journal::Type::Lap, mTimeCounter.getCurrent());
    saveLap(LapEnd{});
    sendGui<CustomMessage::LapEnded>(mTrackData.lapNum);
    notifyLapEnd();
}

void Service::setCapabilities()
{
    auto *msg = mKernel.comm.allocateMessage<SDK::Message::RequestSetCapabilities>();
    if (msg) {
        msg->enPhoneNotification = mSettings.phoneNotifEn;
        msg->enUsbChargingScreen = false;
        msg->enMusicControl = true;
        mKernel.comm.sendMessage(msg);
        mKernel.comm.releaseMessage(msg);
    }
}

void Service::requestAccessoryPrepare()
{
    // Pre-acquire an external HR strap at the pre-activity screen (sent at
    // onStartGUI). No-op kernel-side unless external HR is enabled in Settings.
    auto *msg = mKernel.comm.allocateMessage<SDK::Message::Accessory::RequestPrepare>();
    if (msg) {
        msg->kinds = SDK::Accessory::Kind::HRM;
        mKernel.comm.sendMessage(msg);
        mKernel.comm.releaseMessage(msg);
    }
}

void Service::requestAccessoryRelease()
{
    auto *msg = mKernel.comm.allocateMessage<SDK::Message::Accessory::RequestRelease>();
    if (msg) {
        msg->kinds = 0;   // release everything we acquired
        mKernel.comm.sendMessage(msg);
        mKernel.comm.releaseMessage(msg);
    }
}


void Service::notifyFirstFix()
{
    backlightOn();
    playBuzzerPattern(150, 3);
    playVibroPattern(SDK::Message::RequestVibroPlay::Effect::STRONG_CLICK_100);
}

void Service::notifyLapEnd()
{
    backlightOn();
    playBuzzerPattern(150, 3);
    playVibroPattern(SDK::Message::RequestVibroPlay::Effect::ALERT_750MS_100);
}

void Service::notifyNewActivity()
{
    auto *msg = mKernel.comm.allocateMessage<SDK::Message::CommandAppNewActivity>();
    if (msg) {
        mKernel.comm.sendMessage(msg);
        mKernel.comm.releaseMessage(msg);
    }
}

void Service::backlightOn(uint32_t timeoutMs)
{
    if (mReplaying) {   // a replay is silent
        return;
    }
    auto bl = SDK::make_msg<SDK::Message::RequestBacklightSet>(mKernel);
    if (bl) {
        bl->brightness       = 100;
        bl->autoOffTimeoutMs = timeoutMs;
        bl.send();
    }
}

void Service::playBuzzerPattern(uint16_t beepMs, uint8_t count, uint16_t silenceMs, uint8_t volume)
{
    if (mReplaying) {   // a replay is silent
        return;
    }
    if (count == 0) {
        return;
    }

    // A series of N beeps needs 2*N-1 notes (beeps + silences between them).
    // Cap to what fits in skMaxNotes: max count = (skMaxNotes + 1) / 2 = 5.
    const uint8_t maxCount = (SDK::Message::RequestBuzzerPlay::skMaxNotes + 1u) / 2u;
    if (count > maxCount) {
        count = maxCount;
    }

    auto* msg = mKernel.comm.allocateMessage<SDK::Message::RequestBuzzerPlay>();
    if (msg) {
        uint8_t n = 0;
        for (uint8_t i = 0; i < count; ++i) {
            msg->notes[n].volume = volume;
            msg->notes[n].time = beepMs;
            ++n;
            if (i < count - 1u) {
                msg->notes[n].volume = 0;
                msg->notes[n].time = silenceMs;
                ++n;
            }
        }
        msg->notesCount = n;
        mKernel.comm.sendMessage(msg);
        mKernel.comm.releaseMessage(msg);
    }
}

void Service::playBuzzerNotes(const SDK::Message::RequestBuzzerPlay::Note notes[], uint8_t count)
{
    if (mReplaying) {   // a replay is silent
        return;
    }
    if (count > SDK::Message::RequestBuzzerPlay::skMaxNotes) {
        count = SDK::Message::RequestBuzzerPlay::skMaxNotes;
    }

    auto* msg = mKernel.comm.allocateMessage<SDK::Message::RequestBuzzerPlay>();
    if (msg) {
        for (uint8_t i = 0; i < count; ++i) {
            msg->notes[i] = notes[i];
        }
        msg->notesCount = count;
        mKernel.comm.sendMessage(msg);
        mKernel.comm.releaseMessage(msg);
    }
}

void Service::playVibroPattern(SDK::Message::RequestVibroPlay::Effect effect, uint8_t count, uint16_t silenceMs)
{
    if (mReplaying) {   // a replay is silent
        return;
    }
    if (count == 0) {
        return;
    }

    // A series of N effects needs 2*N-1 notes (effects + silences between them).
    // Cap to what fits in skMaxNotes: max count = (skMaxNotes + 1) / 2 = 4.
    const uint8_t maxCount = (SDK::Message::RequestVibroPlay::skMaxNotes + 1u) / 2u;
    if (count > maxCount) {
        count = maxCount;
    }

    auto* msg = mKernel.comm.allocateMessage<SDK::Message::RequestVibroPlay>();
    if (msg) {
        uint8_t n = 0;
        for (uint8_t i = 0; i < count; ++i) {
            msg->notes[n].effect = static_cast<uint8_t>(effect);
            msg->notes[n].pause = 0;
            ++n;
            if (i < count - 1u) {
                msg->notes[n].effect = static_cast<uint8_t>(SDK::Message::RequestVibroPlay::Effect::NO_EFFECT);
                msg->notes[n].pause = silenceMs;
                ++n;
            }
        }
        msg->notesCount = n;
        mKernel.comm.sendMessage(msg);
        mKernel.comm.releaseMessage(msg);
    }
}


ActivityWriter::RecordData Service::prepareRecordData()
{
    ActivityWriter::RecordData fitRecord{};

    fitRecord.timestamp    = mTimeCounter.getCurrent();

    fitRecord.set(ActivityWriter::RecordData::Field::COORDS, mGps.fix);
    fitRecord.latitude     = mGps.latitude;
    fitRecord.longitude    = mGps.longitude;

    // The corrected speed of this tick rather than the display window, so the
    // records agree with max_speed. It is still the receiver's 10 s average.
    fitRecord.set(ActivityWriter::RecordData::Field::SPEED, mSpeedFilter.hasCurrentSample());
    fitRecord.speed        = mSpeedFilter.getInstantSpeed();
    if (mTreadmill) {
        // HybridX Run: the speed and distance worked out from cadence. The records keep the
        // estimate; only the session takes the athlete's correction (as the SDK's example).
        fitRecord.set(ActivityWriter::RecordData::Field::SPEED, mTreadEstimator.speedValid());
        fitRecord.speed    = mTreadEstimator.speedMps();
        fitRecord.set(ActivityWriter::RecordData::Field::DISTANCE, true);
        fitRecord.distance = mDistanceCounter.getValueActive();
    }

    fitRecord.set(ActivityWriter::RecordData::Field::ALTITUDE, mAltitudeCounter.isValid());
    fitRecord.altitude     = mAltitudeCounter.getCurrent();

    const bool hasHeartRate = hasTrustedHr();
    fitRecord.set(ActivityWriter::RecordData::Field::HEART_RATE, hasHeartRate);
    fitRecord.heartRate    = mHrCounter.getCurrent();
    // Tag each record with where the HR came from (none when no valid HR).
    fitRecord.hrSource     = hasHeartRate ? mHrSource : 0;
    fitRecord.hrOpticalBpm = mHrOpticalBpm;
    fitRecord.hrExternalBpm= mHrExternalBpm;

    // Both samples must be checked every call; evaluate separately to avoid short-circuit.
    const bool socReady     = mBatterySoc.isDue();
    const bool voltReady    = mBatteryVoltage.isDue();
    const bool batteryReady = socReady && voltReady;
    if (batteryReady) {
        mBatterySoc.consume();
        mBatteryVoltage.consume();
    }
    fitRecord.set(ActivityWriter::RecordData::Field::BATTERY, batteryReady);
    fitRecord.batteryLevel   = static_cast<uint8_t>(mBatterySoc.get());
    fitRecord.batteryVoltage = static_cast<uint16_t>(mBatteryVoltage.get() * 1000);

    // Cadence and step length are worked out once a tick, by updateForm(), so this record,
    // the screen and the averages all carry the same values: a cadence that is valid and
    // fresh, and the step length implied by it and the corrected GPS speed.
    fitRecord.set(ActivityWriter::RecordData::Field::CADENCE, mFormCadenceOk);
    fitRecord.cadenceSpm = mRunningCadence.cadenceSpm;
    fitRecord.set(ActivityWriter::RecordData::Field::STEP_LENGTH, mFormStepOk);
    fitRecord.stepLengthM = mFormStepM;

    return fitRecord;
}

void Service::sendInitialInfoToGui()
{
    // Settings
    uint8_t hrThresholds[CustomMessage::kHrThresholdsCount];
    memcpy(hrThresholds, CustomMessage::kHrThresholdsDefault, sizeof(hrThresholds));

    if (auto msg = SDK::make_msg<SDK::Message::RequestSystemSettings>(mKernel)) {
        if (msg.send(100) && msg.ok()) {
            mIsImperial = msg->imperialUnits;
            mTimeFormat12h = msg->timeFormat;

            // HybridX Run: the height sets a treadmill run's stride before any calibration
            // (the SDK's model clamps an implausible one). Kept at its default when unset.
            if (msg->heightCm > 0) {
                mHeightM = static_cast<float>(msg->heightCm) / 100.0f;
            }

            if (msg->heartRateCount > CustomMessage::kHrThresholdsCount) {
                msg->heartRateCount = CustomMessage::kHrThresholdsCount;
            }

            if (msg->heartRateCount > 0) {
                // Copy received elements
                uint8_t i = 0;
                for (; i < msg->heartRateCount; ++i) {
                    hrThresholds[i] = msg->heartRateTh[i];
                }

                // Complete the array elements to the full number
                for (; i < CustomMessage::kHrThresholdsCount; ++i) {
                    if (i > 0) {
                        hrThresholds[i] = hrThresholds[i - 1] + 20;
                    } else {
                        hrThresholds[i] = CustomMessage::kHrThresholdsDefault[0];
                    }
                }
            }
        }
    }

    std::memcpy(mHrThresholds, hrThresholds, sizeof(mHrThresholds));
    sendGui<CustomMessage::SettingsUpd>(mSettings, mIsImperial, mTimeFormat12h, hrThresholds, CustomMessage::kHrThresholdsCount);
    sendGui<CustomMessage::Summary>(&mSummary);
    sendGui<CustomMessage::Battery>(static_cast<uint8_t>(mBatterySoc.get()));
    sendVo2Info();
    sendBests(0);
    if (mParked && !mReplaying && mTrackState == Track::State::INACTIVE) {
        sendParkedInfo();   // Resume later: the GUI asks what to do with it
    }
}

void Service::startTrack(std::time_t utc)
{
    // Reset data
    mTrackData = {};
    // X Energy's Energy and this morning's readiness as the run starts (none without a fresh file).
    // A parked run being replayed keeps its first start's, from the journal (beginReplay).
    if (!mReplaying) {
        HybridXLink::energyAtStart(readEnergy(), mEnergy);
    }

    mTimeCounter.reset();
    mTimeCounter.add(utc);

    mDistanceCounter.reset();
    mSpeedCounter.reset();
    mSpeedFilter.reset();
    mHrCounter.reset();
    mHrSource = 0;  // don't carry a prior track's HR source/readings into the new session
    mHrOpticalBpm = 0;
    mHrExternalBpm = 0;
    mAltitudeFilter.reset();
    mAltitudeCounter.reset();
    mBatterySoc.reset(skBatteryLogPeriodMs);
    mBatteryVoltage.reset(skBatteryLogPeriodMs);
    mGps.reset();
    mRunningCadence = {};
    mCadenceSeen    = false;
    mFormCadenceOk  = false;
    mFormStepOk     = false;
    mFormStepM      = 0.0f;
    mForm.reset();
    if (!mRunStats) {
        mRunStats.reset(new (std::nothrow) RunVo2::RunStats());
        if (!mRunStats) {
            LOG_WARNING("No memory for the run detail page\n");
        }
    }
    if (mRunStats) {
        mRunStats->reset(mHrThresholds, CustomMessage::kHrThresholdsCount);
        mRunStats->setTreadmill(mTreadmill);
    }
    sendRunStats();   // a new run: the page starts from nothing
    sendBests(0);     // HybridX Run: and no best is this run's yet

    // Outdoor stride calibrator: reset latched inputs and load the stored LUT
    // for this session.
    mGradeData = {};
    mGpsSpeedValid    = false;
    mGpsSpeedFresh    = false;
    mGpsPosFresh      = false;
    mGpsSpeedPeakMs   = 0.0f;
    mGpsDeadReckoning = false;
    mGpsCatchUp.reset();
    mLastCalibUtc     = 0;
    mCalibrator.load();
    if (mSettings.calibTraceEn) {
        // Debug: per-tick CSV trace pulled over USB mass storage.
        mCalibrator.enableTrace("../SharedData/stride_trace.csv");
    }

    // HybridX Run: a treadmill run. The stride model reads the outdoor table and this app's
    // treadmill correction and fixes its tier for the run; the GPS is let go.
    mTrackData.treadmill = mTreadmill;
    mLastTreadUtc        = 0;
    if (mTreadmill) {
        mTreadModel.startSession(mHeightM);
        mTreadEstimator.startSession();
        mGpsWanted = false;
        mSensorGpsLocation.disconnect();
        LOG_INFO("Treadmill run: stride tier %u, height %u cm\n", static_cast<unsigned>(mTreadModel.phase()),
                 static_cast<unsigned>(mHeightM * 100.0f + 0.5f));
    }

    mSessionNotEmpty = false;
    mStartUtc = utc;
    mLapNotEmpty = false;
    mLapCarryMs = 0;

    // HybridX Run: a fresh VO2max run; the last run's figures leave the screens.
    mVo2Run.reset();
    mVo2Info.hasRun = false;
    mVo2Info.runTreadmill = false;
    sendVo2Info();
    if (!mTreadmill) {
        openVo2Log(utc);   // no tuning log for a treadmill run: it has no VO2max
        if (!mRunWin) {
            mRunWin.reset(new (std::nothrow) RunVo2::WindowRecord[RunVo2::kWindowFileMaxWindows]);
            if (!mRunWin) {
                LOG_WARNING("No memory to keep this run's windows: it cannot be re-scored\n");
            }
        }
    }
    mRunWinCount = 0;

    // Intervals mode initialization
    mIntervalsCompleted = false;
    mTrackData.intervalsMode = mIntervalsMode;
    if (mIntervalsMode) {
        startIntervals();
    }

    // A structured workout from the list
    mWorkoutMode       = false;
    mWorkoutReachedEnd = false;
    mWorkoutDate       = 0;
    mWorkoutFile[0]    = '\0';
    if (!mIntervalsMode && mWorkoutRequested >= 0) {
        mWorkoutMode = startWorkout(static_cast<uint16_t>(mWorkoutRequested));
    }
    mTrackData.workoutMode = mWorkoutMode;
    if (mWorkoutMode) {
        sendWorkoutSteps();
    }

    // Each workout step is a lap: reserve them all up front.
    std::size_t lapReserve = skLapReserve;
    if (mIntervalsMode || mWorkoutMode) {
        const uint64_t steps = SDK::Workout::totals(mProgram).stepsRun;
        lapReserve += static_cast<std::size_t>(
            std::min<uint64_t>(steps, skMaxWorkoutLapReserve));
    }
    mSummary = ActivitySummary{};
    mSummary.laps.reserve(lapReserve);

    // Configure TrackMapBuilder
    mTrackMapBuilder.reset();
    SDK::TrackMapBuilder::GpsPoint startGpsPoint{ mGps.latitude, mGps.longitude };
    mTrackMapBuilder.setDistanceThreshold(startGpsPoint, skMapDistanceThreshold);

    // Determine lap split source. In intervals mode each phase (warm up / run /
    // rest / cool down), and in a workout each step, is recorded as its own lap,
    // so the alert-based auto-lap is disabled to avoid splitting one across laps.
    mLapDivSource = (mIntervalsMode || mWorkoutMode) ? LapDivSource::OFF : getLapDivSource();

    mWristTiltDetector.reset();

    connectSensors();

    // Resume later: a plain run keeps a journal from its start. A run on a structured plan has none
    // (its engine's state is not replayed), so it cannot be parked.
    if (!mReplaying) {
        mDistOffset = 0.0f;
        mDistRebase = false;
        mDistFed    = 0.0f;
        mJournalFlushUtc = utc;
        if (!mIntervalsMode && !mWorkoutMode) {
            RunVo2::Journal::Header h;
            h.startUtc    = static_cast<uint32_t>(utc);
            h.treadmill   = mTreadmill;
            h.energyStart = mEnergy.energyStart;
            h.readiness   = mEnergy.readiness;
            if (!mJournal.begin(h)) {
                LOG_WARNING("No journal for this run: it cannot be parked\n");
            }
        } else {
            mJournal.end();
        }
    }

    ActivityWriter::AppInfo info{};
    info.timestamp = utc;
    info.appVersion = SDK::ParseVersion(BUILD_VERSION).u32;
    info.devID = DEV_ID;
    info.appID = APP_ID;
    mActivityWriter.start(info);

    if (mIntervalsMode || mWorkoutMode) {
        mActivityWriter.addWorkout(mProgram);
    }

    mTrackState = Track::State::ACTIVE;

    sendGui<CustomMessage::TrackStateUpd>(mTrackState);
}

void Service::processTrack()
{
    LOG_DEBUG("Time: %u / %u\n", static_cast<uint32_t>(mTimeCounter.getValueActive()), static_cast<uint32_t>(mTimeCounter.getValueTotal()));

    // Retry any track-sensor subscription that lost the connect-ack race at
    // track start. connectSensors() is idempotent, so this is a cheap no-op
    // once everything is connected, and it runs only while the track is active
    // (processTrack) so it never re-powers sensors after the track ends.
    connectSensors();

    // Creating map
    SDK::TrackMapBuilder::GpsPoint newPoint{ mGps.latitude, mGps.longitude };
    // Add point to the track map
    if (mGps.fix && mTrackState == Track::State::ACTIVE) {
        mTrackMapBuilder.addPoint(newPoint);
    }

    // Time, s
    mTrackData.totalTime = mTimeCounter.getValueActive();
    mTrackData.lapTime = mTimeCounter.getLapValueActive();

    // Distance, m
    mTrackData.distance = mDistanceCounter.getValueActive();
    mTrackData.lapDistance = mDistanceCounter.getLapValueActive();

    // Speed, m/s
    //
    // The live speed and pace shown to the user are the rolling-window mean of
    // the GPS speed, not the latest sample: a single sample's noise moves the
    // pace readout by tens of seconds per kilometre, which is unusable for
    // holding a target pace. Fed here rather than from the GPS_SPEED callback so
    // the window advances once per track tick even when a sample is missing,
    // which ages a lost fix out of the window instead of holding it forward.
    // Advanced only while ACTIVE, so the readout freezes for the duration of a
    // pause. That is a deliberate change: VariableCounter::add() latches its
    // current value before its own pause check, so the old readout went on
    // tracking the raw speed of a standing runner while the activity was paused.
    // The counter is fed from here rather than from the sensor callback so that
    // every statistic derives from the corrected speed, at a uniform 1 Hz. The
    // INSTANT value goes in, not the smoothed one, so a maximum keeps its peak.
    if (mTreadmill) {
        // HybridX Run: the speed and distance from cadence, as the SDK's Treadmill example
        // (its Service::processTrack). Integrated only while active, so a pause halts it.
        if (mTrackState == Track::State::ACTIVE) {
            const std::time_t nowUtc = mTimeCounter.getCurrent();
            const float dt = (mLastTreadUtc == 0) ? 1.0f : static_cast<float>(nowUtc - mLastTreadUtc);
            mLastTreadUtc  = nowUtc;
            // The cadence counts only while fresh, as for the Form face (updateForm).
            const uint32_t nowMs = this->nowMs();
            const bool fresh = mCadenceSeen && static_cast<uint32_t>(nowMs - mCadenceLastMs) <= kFormFreshMs;
            mTreadEstimator.tick(mRunningCadence.cadenceSpm, fresh && mRunningCadence.cadenceValid, dt);
            mDistanceCounter.add(mTreadEstimator.distanceM());   // cumulative, monotonic
            // Every tick: speedMps() is 0 once the hold-forward runs out, which updates only the
            // current value (below the counter's valid minimum), never the average or maximum.
            mSpeedCounter.add(mTreadEstimator.speedMps());
        }
    } else if (mTrackState == Track::State::ACTIVE) {
        mSpeedFilter.tick(mGpsSpeedMs, mGpsSpeedValid && mGpsSpeedFresh,
                          mGps.latitude, mGps.longitude, mGps.fix && mGpsPosFresh);
        if (mSpeedFilter.hasCurrentSample()) {
            // A tick can see two samples and the filter keeps the newest, so the
            // maxima take the higher of it and the tick's peak, on the same scale.
            const float peak = mGpsSpeedPeakMs * mSpeedFilter.getScale();
            mSpeedCounter.add(std::max(mSpeedFilter.getInstantSpeed(), peak));
        }
    }
    // Consumed every tick, paused or not, so a sample counts as fresh only on the
    // tick that follows it -- including the first tick after a resume.
    mGpsSpeedFresh  = false;
    mGpsPosFresh    = false;
    mGpsSpeedPeakMs = 0.0f;
    mTrackData.speed = mTreadmill ? mTreadEstimator.speedMps() : mSpeedFilter.getSpeed();

    mTrackData.avgSpeed    = speedFromTotals(mTrackData.distance, mTrackData.totalTime);
    mTrackData.maxSpeed    = mSpeedCounter.getMaximum();
    mTrackData.avgLapSpeed = speedFromTotals(mTrackData.lapDistance, mTrackData.lapTime);
    mTrackData.maxLapSpeed = mSpeedCounter.getLapMaximum();


    // Pace, s/m
    const float kMinSpeed = mSpeedCounter.getMinValid();
    mTrackData.pace = mTreadmill ? getPace(mTrackData.speed, kMinSpeed) : mSpeedFilter.getPace();
    mTrackData.avgPace = getPace(mTrackData.avgSpeed, kMinSpeed);
    mTrackData.lapPace = getPace(mTrackData.avgLapSpeed, kMinSpeed);


    // HR
    mTrackData.hr = mHrCounter.getCurrent();
    mTrackData.hrSource = mHrSource;  // for the in-activity source-driven HR icon
    mTrackData.avgHR = mHrCounter.getAverage();
    mTrackData.maxHR = mHrCounter.getMaximum();
    mTrackData.avgLapHR = mHrCounter.getLapAverage();
    mTrackData.maxLapHR = mHrCounter.getLapMaximum();


    // Altitude, m
    mTrackData.elevation = mAltitudeCounter.getCurrent();

    // HybridX Run: cadence and step length for this tick (screen, record, averages).
    updateForm();

    // HybridX Run: one second of the VO2max windows (a pause breaks a window).
    feedVo2();

    // Intervals state machine - only while actively running (not paused)
    if (mIntervalsMode && mTrackState == Track::State::ACTIVE) {
        processIntervals();
    }
    if (mWorkoutMode && mTrackState == Track::State::ACTIVE) {
        processWorkout();
    }

    // Update GUI
    sendGui<CustomMessage::TrackDataUpd>(mTrackData);


    if (mTrackState == Track::State::ACTIVE) {
        // Feed the outdoor stride calibrator from the latest latched values,
        // inline at the 1 Hz record-write point and before the FIT write.
        // HybridX Run: never from a treadmill run (it learns from GPS speed only).
        if (!mTreadmill) {
            SDK::Calibration::CalibratorSample cs;
            cs.gps_speed_ms           = mSpeedFilter.getInstantSpeed();
            cs.gps_speed_valid        = mSpeedFilter.hasCurrentSample();
            cs.gps_fix_dead_reckoning = mGpsDeadReckoning;
            cs.cadence_spm            = mRunningCadence.cadenceSpm;
            cs.cadence_valid          = mRunningCadence.cadenceValid;
            cs.grade_pct              = mGradeData.gradePct;
            cs.grade_valid            = mGradeData.gradeValid;

            const std::time_t nowUtc = mTimeCounter.getCurrent();
            cs.delta_t_s = (mLastCalibUtc == 0)
                ? 1.0f
                : static_cast<float>(nowUtc - mLastCalibUtc);
            mLastCalibUtc = nowUtc;

            mCalibrator.ingestSample(cs);
        }

        // Save record to the FIT file
        ActivityWriter::RecordData fitRecord = prepareRecordData();
        mActivityWriter.addRecord(fitRecord);

        mSessionNotEmpty = true;    // Session has at least one record
        mLapNotEmpty = true;        // Lap has at least one record

        // Next lap
        bool  switchLap        = false;
        float autoLapDistanceM = 0.0f;  // >0 marks a grid-aligned distance auto-lap
        switch (mLapDivSource) {
        case LapDivSource::DISTANCE: {
            const float target = Settings::Alerts::Distance::toMeters(mSettings.alertDistanceId, mIsImperial);
            if (mDistanceCounter.getLapValueActive() >= target) {
                switchLap        = true;
                autoLapDistanceM = target;
            }
            break;
        }
        case LapDivSource::TIME:
            switchLap = static_cast<uint32_t>(mTimeCounter.getLapValueActive()) >= Settings::Alerts::Time::toSeconds(mSettings.alertTimeId);
            break;

        case LapDivSource::OFF:
        default:
            break;
        }

        if (switchLap) {
            // A distance auto-lap is recorded at exactly the target distance,
            // with the overshoot carried into the next lap. Before saveLap()
            // (which increments lapNum and resets the lap counters), refresh the
            // lap fields the lap-alert popup reads so its pace is computed over
            // that same grid distance -- the live snapshot pushed earlier this
            // tick holds the small overshoot, whose pace would disagree with the
            // lap's whole-second duration. lapTime is still the completed lap's.
            if (autoLapDistanceM > 0.0f) {
                mTrackData.lapDistance = autoLapDistanceM;
                mTrackData.avgLapSpeed = speedFromTotals(autoLapDistanceM,
                                                         static_cast<float>(mTrackData.lapTime));
                mTrackData.lapPace     = getPace(mTrackData.avgLapSpeed, mSpeedCounter.getMinValid());
                sendGui<CustomMessage::TrackDataUpd>(mTrackData);
            }

            LapEnd end;
            end.trigger = mLapDivSource == LapDivSource::DISTANCE
                              ? SDK::Fit::LapTrigger::Distance
                              : SDK::Fit::LapTrigger::Time;
            saveLap(end, autoLapDistanceM);
            sendGui<CustomMessage::LapEnded>(mTrackData.lapNum);
            notifyLapEnd();
        }

    }

}

void Service::saveLap(const LapEnd& end, float autoLapDistanceM)
{
    // The time counter counts whole seconds. A workout step that ran out
    // ended between two of them: what came after its end (end.carryMs) goes
    // to the next lap, and this lap gets what the last one handed it.
    const uint32_t countedMs = static_cast<uint32_t>(mTimeCounter.getLapValueActive()) * 1000u + mLapCarryMs;
    const uint32_t lapMs     = countedMs > end.carryMs ? countedMs - end.carryMs : 0u;
    const float    lapTime   = static_cast<float>(lapMs) / 1000.0f;
    const int32_t  shiftMs   = static_cast<int32_t>(mLapCarryMs) - static_cast<int32_t>(end.carryMs);
    mLapCarryMs = end.carryMs;

    // A distance auto-lap (autoLapDistanceM > 0) is recorded as exactly the
    // target distance; the overshoot is carried into the next lap below. This
    // keeps lap boundaries on the km/mi grid and makes the reported lap pace
    // agree with the lap duration. A workout step that ran out does the same
    // with what was run beyond its end.
    const bool  gridLap     = autoLapDistanceM > 0.0f;
    const bool  stepLap     = end.ranOut;
    const float counted     = mDistanceCounter.getLapValueActive();
    const float lapDistance = gridLap ? autoLapDistanceM
                            : stepLap ? std::min(end.stepM, counted)
                                      : counted;
    const float lapSpeed    = speedFromTotals(lapDistance, lapTime);

    // Accumulate lap into summary. Its whole seconds are rounded, as the
    // summary rounds the pace, so a 1 km lap's time and pace read the same.
    mSummary.laps.push_back({
        static_cast<std::time_t>((lapMs + 500u) / 1000u),
        lapDistance,
        getPace(lapSpeed, mSpeedCounter.getMinValid())
    });

    // Save lap to the FIT file
    ActivityWriter::LapData fitLap{};

    // Every user stop pauses first -- the GUI pauses on entering the stop menu
    // and the confirm needs a hold -- so the span between that pause and the
    // save is UI time, not activity time. End at the pause instant and trim the
    // same tail from the elapsed span. A mid-activity lap is not paused, so both
    // calls are no-ops there -- though only the GUI guarantees that: the
    // ManualLap handler and the intervals phase advance do not check the state.
    const std::time_t endUtc  = mTimeCounter.getEndValue();
    const std::time_t tailSec = mTimeCounter.getTrailingPause();

    fitLap.timestamp = endUtc;
    fitLap.timeStart = mTimeCounter.getCurrent() - mTimeCounter.getLapValueTotal();
    fitLap.duration  = lapTime;
    fitLap.elapsed   = std::max(static_cast<float>(mTimeCounter.getLapValueTotal() - tailSec)
                                    + static_cast<float>(shiftMs) / 1000.0f,
                                0.0f);

    fitLap.distance  = lapDistance;

    fitLap.speedAvg  = lapSpeed;
    fitLap.speedMax  = mSpeedCounter.getLapMaximum();

    fitLap.hrAvg     = mHrCounter.getLapAverage();
    fitLap.hrMax     = mHrCounter.getLapMaximum();

    fitLap.ascent    = mAltitudeCounter.getLapAscent();
    fitLap.descent   = mAltitudeCounter.getLapDescent();

    fitLap.cadenceAvgSpm  = static_cast<float>(mForm.lapCadenceAvgX10()) / 10.0f;
    fitLap.stepLengthAvgM = static_cast<float>(mForm.lapStepAvgMm()) / 1000.0f;

    fitLap.wktStepIndex = end.wktStepIndex;
    fitLap.intensity    = end.intensity;
    fitLap.trigger      = end.trigger;

    mActivityWriter.addLap(fitLap);
    mTrackData.lapNum++;

    LOG_INFO("Lap_%u saved. UTC: %u\n", mTrackData.lapNum, static_cast<uint32_t>(mTimeCounter.getCurrent()));
    LOG_INFO("Time: %.3f / %u s\n", lapTime, static_cast<uint32_t>(mTimeCounter.getLapValueTotal()));
    LOG_INFO("Distance: %.3f m\n", lapDistance);
    LOG_INFO("Speed: %.3f / %.3f m/s\n", lapSpeed, mSpeedCounter.getLapMaximum());
    LOG_INFO("Heart rate: %.0f / %.0f bpm\n", mHrCounter.getLapAverage(), mHrCounter.getLapMaximum());
    LOG_INFO("Ascent/Descent: %.1f / %.1f m\n", mAltitudeCounter.getLapAscent(), mAltitudeCounter.getLapDescent());

    // Reset lap counters
    mTimeCounter.resetLap();
    if (gridLap || stepLap) {
        mDistanceCounter.advanceLap(lapDistance);
    } else {
        mDistanceCounter.resetLap();
    }
    mSpeedCounter.resetLap();
    mHrCounter.resetLap();
    mAltitudeCounter.resetLap();
    mForm.resetLap();

    // Clear track data
    mTrackData.lapTime = 0;
    mTrackData.lapDistance = 0.0f;
    mTrackData.maxLapSpeed = 0.0f;
    mTrackData.avgLapSpeed = 0.0f;
    mTrackData.avgLapHR = 0.0f;
    mTrackData.maxLapHR = 0.0f;

    mLapNotEmpty = false;
}

void Service::buildPartialSummary()
{
    // Same end instant as the FIT session, so the .json summary and the
    // .fit for one activity do not disagree by the trimmed tail.
    mSummary.utc       = mTimeCounter.getEndValue();
    mSummary.time      = mTimeCounter.getValueActive();
    mSummary.distance  = mDistanceCounter.getValueActive();
    mSummary.speedAvg  = speedFromTotals(mSummary.distance, mSummary.time);
    mSummary.elevation = mAltitudeCounter.getAscent();
    mSummary.paceAvg   = getPace(mSummary.speedAvg, mSpeedCounter.getMinValid());
    mSummary.hrMax     = mHrCounter.getMaximum();
    mSummary.hrAvg     = mHrCounter.getAverage();
    mSummary.cadenceAvgSpm   = static_cast<uint16_t>((mForm.cadenceAvgX10() + 5u) / 10u);
    mSummary.stepLengthAvgMm = mForm.stepAvgMm();
    mSummary.map       = mTrackMapBuilder.build(skMapMaxPoints);
}

void Service::stopTrack(bool discard)
{
    if (mTrackState == Track::State::INACTIVE) {
        return;
    }

    // HybridX Run: the run's training load (hybridx-link TrainingLoad.hpp), Edwards' TRIMP from
    // RunStats' time in each of the watch's zones. Taken now: a treadmill run is saved later,
    // after its distance is entered, when RunStats has gone.
    mLastLoad = 0;
    if (mRunStats) {
        const RunVo2::RunStatsResult r = mRunStats->result();
        if (r.zoneCount > 0) {
            mLastLoad = HybridXLink::edwardsLoad(r.zoneSec);
        }
    }

    if (!discard && mSessionNotEmpty) {

        if (mTrackState != Track::State::PAUSED) {
            mActivityWriter.pause(mTimeCounter.getCurrent());
        }

        if (mLapNotEmpty) {
            // The lap that ends the activity: a workout step's, if one is
            // still running.
            const LapEnd end = (mIntervalsMode || mWorkoutMode) && mEngine.status().running
                ? workoutLap(mEngine.status().step, SDK::Fit::LapTrigger::SessionEnd)
                : LapEnd{SDK::Fit::LapTrigger::SessionEnd};
            saveLap(end);
        }

        // No final record: the activity ends at the pause instant below, so a
        // record stamped at save time would fall outside the session. The
        // battery sample it used to carry goes with it.

        buildPartialSummary();

        // Save summary
        if (!mActivitySummarySerializer.save(mSummary)) {
            LOG_ERROR("Can't save activity summary\n");
        }
        sendGui<CustomMessage::Summary>(&mSummary);
        sendRunStats();

        // Save FIT file
        ActivityWriter::TrackData fitTrack{};

        // The activity ended when the user paused; see saveLap().
        const std::time_t endUtc  = mTimeCounter.getEndValue();
        const std::time_t tailSec = mTimeCounter.getTrailingPause();

        fitTrack.timestamp = endUtc;
        fitTrack.timeStart = mTimeCounter.getCurrent() - mTimeCounter.getValueTotal();
        fitTrack.duration  = mTimeCounter.getValueActive();
        fitTrack.elapsed   = mTimeCounter.getValueTotal() - tailSec;

        fitTrack.distance  = mDistanceCounter.getValueActive();

        fitTrack.speedAvg  = speedFromTotals(fitTrack.distance, fitTrack.duration);
        fitTrack.speedMax  = mSpeedCounter.getMaximum();

        fitTrack.hrAvg     = mHrCounter.getAverage();
        fitTrack.hrMax     = mHrCounter.getMaximum();

        fitTrack.ascent    = mAltitudeCounter.getAscent();
        fitTrack.descent   = mAltitudeCounter.getDescent();

        fitTrack.cadenceAvgSpm  = static_cast<float>(mForm.cadenceAvgX10()) / 10.0f;
        fitTrack.stepLengthAvgM = static_cast<float>(mForm.stepAvgMm()) / 1000.0f;

        // X Energy's figures (X Energy NOTES "SL3"): Energy now, beside the start's. Taken at the
        // stop, not after a treadmill run's distance is entered.
        HybridXLink::energyAtEnd(readEnergy(), mEnergy);
        fitTrack.energyStart = mEnergy.energyStart;
        fitTrack.energyEnd   = mEnergy.energyEnd;
        fitTrack.readiness   = mEnergy.readiness;

        if (mTreadmill) {
            // HybridX Run: a treadmill run. No VO2max; the session waits for the distance the
            // treadmill's console shows (the GUI asks; finishTreadmill() closes the file).
            fitTrack.treadmill = true;
            mPendingTrack      = fitTrack;
            mTreadEstimateM    = fitTrack.distance;
            const float* hist  = mTreadEstimator.stepHistogram();
            for (size_t i = 0; i < SDK::Calibration::StrideLut::kBinCount; ++i) {
                mTreadSteps[i] = hist[i];
            }
            mAwaitingDistance = true;
            mVo2Info.hasRun       = true;
            mVo2Info.runTreadmill = true;
            mVo2Info.runX10       = 0;
            mVo2Info.windowsUsed  = 0;
            mVo2Info.maxHr        = 0;   // nothing about this run's max is shown
            sendVo2Info();
            sendGui<CustomMessage::TreadmillAsk>(mTreadEstimateM);
            LOG_INFO("Treadmill run: waiting for the distance (estimate %lu m)\n",
                     static_cast<unsigned long>(mTreadEstimateM + 0.5f));
        } else {
            // HybridX Run: this run's VO2max, into the history, onto the summary
            // and into the FIT file (NOTES, R4).
            finishVo2(endUtc);
            fitTrack.vo2maxX10       = mVo2Info.runX10;
            fitTrack.vo2maxRecentX10 = mVo2Info.rollingX10;
            // HybridX Run: personal bests, from a GPS run only (a treadmill's distance is an
            // estimate). Offered before the file closes, as the splits are this run's whatever
            // the file does; mRunStats still holds them here.
            updateBests(static_cast<uint32_t>(mStartUtc));
            closeActivity(fitTrack);
        }
    } else {
        mActivityWriter.discard();
        closeVo2Log(true);   // HybridX Run: a discarded run's log goes too
    }

    mTrackState  = Track::State::INACTIVE;
    mWorkoutMode = false;
    mJournal.end();      // Resume later: saved or discarded, the run is no longer kept
    mRunStats.reset();   // the last message to the GUI carried its numbers; the 4 KB goes back
    LOG_INFO("Track stopped. UTC: %u\n", static_cast<uint32_t>(mTimeCounter.getEndValue()));
    LOG_INFO("Time: %u / %u s\n", static_cast<uint32_t>(mTimeCounter.getValueActive()), static_cast<uint32_t>(mTimeCounter.getValueTotal()));
    LOG_INFO("Distance: %.3f m\n", mDistanceCounter.getValueActive());
    LOG_INFO("Speed: %.3f / %.3f m/s\n", speedFromTotals(mDistanceCounter.getValueActive(), mTimeCounter.getValueActive()), mSpeedCounter.getMaximum());
    LOG_INFO("Heart rate: %.0f / %.0f bpm\n", mHrCounter.getAverage(), mHrCounter.getMaximum());
    LOG_INFO("Ascent/Descent: %.1f / %.1f m\n", mAltitudeCounter.getAscent(), mAltitudeCounter.getDescent());

    sendGui<CustomMessage::TrackStateUpd>(mTrackState);

    // Persist the outdoor stride LUT synchronously before the task tears down
    // (only writes if >= 1 sample was accepted this session). finalise()
    // returns false both when nothing was accepted (nothing to persist) and on
    // a real write failure; only the latter is worth flagging, so gate the log
    // on having had accepted samples this session.
    const bool hadCalibData = mCalibrator.acceptedThisSession() > 0;
    if (!mCalibrator.finalise() && hadCalibData) {
        LOG_ERROR("Stride calibrator finalise failed; LUT not persisted\n");
    }

    disconnect();
}

HybridXLink::EnergyFigures Service::readEnergy()
{
    // X Energy's energy_now.json (hybridx-link EnergyNow), its main copy then its backup: nothing
    // if X Energy is not on the watch, has stopped (the file is over 45 minutes old) or the clock
    // is unset. 192 bytes on the stack; at a start and a stop only.
    using namespace HybridXLink;
    const std::time_t now = std::time(nullptr);
    const std::tm t = mTimeTracker.getLocalTime(now);
    const int32_t today = static_cast<int32_t>(
        calendarSeconds(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, 0, 0, 0) / 86400);
    char buf[kEnergyNowMaxBytes];
    EnergyFigures f;
    for (int backup = 0; backup < 2 && !f.hasEnergy; ++backup) {
        const size_t len = RunVo2::SafeFile::read(mKernel.fs, kEnergyNowPath, backup != 0, buf, sizeof(buf));
        f = energyFiguresFromText(buf, len, now > 0 ? static_cast<uint32_t>(now) : 0u, today);
    }
    LOG_INFO("Energy: %u (readiness %u)\n", f.hasEnergy ? f.energy : 255u, f.hasReadiness ? f.readiness : 255u);
    return f;
}

void Service::sendStreakLine()
{
    // The Streak line (hybridx-link StreakNow): this week as HybridX Streak last saved it, plus
    // what the HybridX apps saved since, this one included, by Streak's own rules. Once, after a
    // save; the buffer is on the heap (the service stack is small).
    using namespace HybridXLink;
    auto msg = SDK::make_msg<CustomMessage::StreakLineUpd>(mKernel);
    if (!msg) {
        return;
    }
    msg->load = mLastLoad;   // the Saved screen's "Load 39", with or without a Streak line
    std::unique_ptr<char[]> buf(new (std::nothrow) char[kMaxBytes]);
    StreakNow now;
    bool have = false;
    for (int backup = 0; buf && backup < 2 && !have; ++backup) {
        const size_t len = RunVo2::SafeFile::read(mKernel.fs, kStreakNowPath, backup != 0, buf.get(), kMaxBytes);
        have = len > 0 && decodeStreakNow(buf.get(), len, now);
    }
    if (have) {
        const std::tm t = mTimeTracker.getLocalTime(std::time(nullptr));
        const int32_t today = static_cast<int32_t>(
            calendarSeconds(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, 0, 0, 0) / 86400);
        StreakProjector projector(now, today);
        ActivityFile file;
        for (uint8_t s = 0; s < kSlotCount; ++s) {
            for (int backup = 0; backup < 2; ++backup) {
                const size_t len = RunVo2::SafeFile::read(mKernel.fs, kSlotPaths[s], backup != 0, buf.get(), kMaxBytes);
                if (len > 0 && decode(buf.get(), len, file)) {
                    projector.add(file);
                    break;
                }
            }
        }
        const StreakLine line = projector.result();
        msg->show = formatStreakLine(line, msg->line1, sizeof(msg->line1), msg->line2, sizeof(msg->line2));
        LOG_INFO("Streak line: \"%s\" \"%s\"\n", msg->line1, msg->line2);
        // Where form stands after this session (Streak NOTES "S10"): empty without Streak's load
        // window (a Streak from before it) or while it is still learning.
        formatStreakForm(line, msg->form, sizeof(msg->form));
        LOG_INFO("Streak form: \"%s\"\n", msg->form);
    } else {
        LOG_INFO("Streak line: none (no streak_now.json)\n");
    }
    msg.send();
}

bool Service::closeActivity(const ActivityWriter::TrackData& track)
{
    if (!mActivityWriter.stop(track)) {
        LOG_ERROR("activity save failed\n");
        // Do NOT notify: the .fit is left unfinished, so the crash-recovery
        // marker (if any) stays for the next boot to finalize.
        return false;
    }
    notifyNewActivity();
    writeActivityLink(track);   // only for a run whose .fit is safely saved
    sendStreakLine();
    // A scheduled workout counts as done only once its activity is
    // saved, and only if completion was reached. started() again
    // first: if the record could not be saved when the run began,
    // the one held is still the workout before, and completed()
    // would mark that one.
    if (mWorkoutReachedEnd && mWorkoutDate != 0
        && !(mSchedule.started(mWorkoutDate, mWorkoutFile) && mSchedule.completed())) {
        LOG_ERROR("Can't save the workout schedule state\n");
    }
    return true;
}

// -- HybridX Run: the end of a treadmill run (docs/NOTES.md "Treadmill") -----------------------

void Service::handleEvent(const CustomMessage::TreadmillDistance& event)
{
    finishTreadmill(event.metres);
}

void Service::finishTreadmill(float metres)
{
    if (!mAwaitingDistance) {
        return;
    }
    mAwaitingDistance = false;

    // The SDK's model decides the distance for the file: the entry if it passes its sanity
    // gates, else the estimate (0 = skipped). It learns from the entry only in its top tier.
    const SDK::Calibration::CadenceStrideModel::CalibrationResult res =
        mTreadModel.applyPostRunCalibration(mTreadSteps, mTreadEstimateM, metres > 0.0f ? metres : 0.0f);
    const RunVo2::Treadmill::Totals t = RunVo2::Treadmill::correct(
        mTreadEstimateM, res.distanceForFitM, static_cast<float>(mPendingTrack.duration), mPendingTrack.speedMax);

    mPendingTrack.distance          = t.distanceM;
    mPendingTrack.speedAvg          = t.speedAvg;
    mPendingTrack.speedMax          = t.speedMax;
    mPendingTrack.distanceEstimateM = mTreadEstimateM;

    // The summary takes the same totals (its laps stay as recorded, as the FIT's do).
    mSummary.distance = t.distanceM;
    mSummary.speedAvg = t.speedAvg;
    mSummary.paceAvg  = getPace(t.speedAvg, mSpeedCounter.getMinValid());
    if (!mActivitySummarySerializer.save(mSummary)) {
        LOG_ERROR("Can't save activity summary\n");
    }
    sendGui<CustomMessage::Summary>(&mSummary);

    closeActivity(mPendingTrack);
    LOG_INFO("Treadmill run saved: %lu m (estimate %lu m, entered %lu m, accepted %u, learned %u)\n",
             static_cast<unsigned long>(t.distanceM + 0.5f), static_cast<unsigned long>(mTreadEstimateM + 0.5f),
             static_cast<unsigned long>(metres > 0.0f ? metres + 0.5f : 0.0f),
             res.dActualAccepted ? 1u : 0u, res.deltaLutUpdated ? 1u : 0u);
}

// -- HybridX Run: personal bests (docs/NOTES.md "Personal bests") ---------------------------

void Service::loadBests()
{
    char buf[RunVo2::Bests::kMaxJsonBytes];
    size_t len = RunVo2::SafeFile::read(mKernel.fs, kBestsFile, false, buf, sizeof(buf));
    if (len == 0 || !mBests.fromJson(buf, len)) {
        len = RunVo2::SafeFile::read(mKernel.fs, kBestsFile, true, buf, sizeof(buf));
        if (len == 0 || !mBests.fromJson(buf, len)) {
            mBests.clear();
            LOG_INFO("No personal bests yet\n");
        } else {
            LOG_WARNING("bests.json unreadable: using the backup\n");
        }
    }
}

void Service::updateBests(uint32_t runUtc)
{
    if (!mRunStats) {
        return;
    }
    const RunVo2::RunStatsResult r = mRunStats->result();
    const uint8_t improved = mBests.update(r.bestMs, runUtc);
    if (improved != 0) {
        char buf[RunVo2::Bests::kMaxJsonBytes];
        const size_t len = mBests.toJson(buf, sizeof(buf));
        if (len == 0 || !RunVo2::SafeFile::write(mKernel.fs, kBestsFile, buf, len)) {
            LOG_WARNING("Could not save bests.json\n");
        }
    }
    // Integers only. Read back by the simulator checks.
    LOG_INFO("Personal bests: %lu/%lu/%lu ms, new %u\n", static_cast<unsigned long>(mBests.at(0).ms),
             static_cast<unsigned long>(mBests.at(1).ms), static_cast<unsigned long>(mBests.at(2).ms),
             static_cast<unsigned>(improved));
    sendBests(improved);
}

void Service::sendBests(uint8_t newMask)
{
    if (mReplaying) {
        return;
    }
    if (auto msg = SDK::make_msg<CustomMessage::BestsUpd>(mKernel)) {
        for (uint8_t i = 0; i < RunVo2::Bests::kCount && i < 3; ++i) {
            msg->ms[i]  = mBests.at(i).ms;
            msg->utc[i] = mBests.at(i).utc;
            if (msg->ms[i] != 0) {
                const std::tm t = mTimeTracker.getLocalTime(static_cast<std::time_t>(msg->utc[i]));
                msg->day[i]   = static_cast<uint8_t>(t.tm_mday);
                msg->month[i] = static_cast<uint8_t>(t.tm_mon + 1);
            }
        }
        msg->newMask = newMask;
        msg.send();
    }
}

void Service::pauseTrack(bool pause)
{
    if (mTrackState == Track::State::INACTIVE) {
        return;
    }

    if (pause && mTrackState == Track::State::ACTIVE) {
        journal(RunVo2::Journal::Type::Pause, mTimeCounter.getCurrent());
        mTimeCounter.pause();
        mDistanceCounter.pause();
        mSpeedCounter.pause();
        mHrCounter.pause();
        mAltitudeCounter.pause();

        mActivityWriter.pause(mTimeCounter.getCurrent());

        mCalibrator.pause();   // stop ingesting, reset steady-state counter
        if (mTreadmill) {
            mTreadEstimator.pause();   // HybridX Run: halt the integration; speed -> 0
        }

        mTrackState = Track::State::PAUSED;
        LOG_INFO("Track paused. UTC: %u\n", static_cast<uint32_t>(mTimeCounter.getCurrent()));
        sendGui<CustomMessage::TrackStateUpd>(mTrackState);

        buildPartialSummary();
        sendGui<CustomMessage::Summary>(&mSummary);
        sendRunStats();
    } else if (!pause && mTrackState == Track::State::PAUSED) {
        journal(RunVo2::Journal::Type::Resume, mTimeCounter.getCurrent());
        mTimeCounter.resume();
        mDistanceCounter.resume();
        mSpeedCounter.resume();
        // Drop the pre-pause samples: they describe the effort before the break.
        // The scale factor is NOT dropped -- it describes how far this receiver
        // is drifting in these conditions, which a stop does not change, and
        // re-earning it would leave the readout uncorrected meanwhile.
        mSpeedFilter.resetHistory();
        mHrCounter.resume();
        if (mWorkoutMode) {
            // Live speed starts again from nothing: blend from it afresh.
            mSpeedGauge.resume();
            mHrGauge.resume();
        }
        mAltitudeCounter.resume();

        mActivityWriter.resume(mTimeCounter.getCurrent());

        mCalibrator.resume();  // restart steady-state counter from zero
        mLastCalibUtc = 0;     // avoid a spurious cross-pause delta_t
        if (mTreadmill) {
            mTreadEstimator.resume();
            mLastTreadUtc = 0;   // likewise for the treadmill integration
        }

        mTrackState = Track::State::ACTIVE;
        LOG_INFO("Track resumed. UTC: %u\n", static_cast<uint32_t>(mTimeCounter.getCurrent()));
        sendGui<CustomMessage::TrackStateUpd>(mTrackState);
    }
}

Service::LapDivSource Service::getLapDivSource()
{
    if (mSettings.alertDistanceId != Settings::Alerts::Distance::ID_OFF) {
        return LapDivSource::DISTANCE;
    }

    if (mSettings.alertTimeId != Settings::Alerts::Time::ID_OFF) {
        return LapDivSource::TIME;
    }

    return LapDivSource::OFF;
}

void Service::onWristTilt(uint32_t timestampMs)
{
    LOG_DEBUG("Wrist Tilt detected\n");
    backlightOn();
}


// =============================================================================
// Interval training
// =============================================================================

void Service::handleEvent(const CustomMessage::IntervalsNextPhase& /*event*/)
{
    nextStep();
}

void Service::nextStep()
{
    if (mTrackState != Track::State::ACTIVE || !(mIntervalsMode || mWorkoutMode)) {
        return;
    }
    const auto how = mEngine.next(activeTimeMs(), activeDistanceCm());
    if (how == SDK::Workout::Engine::Change::None) {
        return;
    }
    if (mIntervalsMode) {
        onIntervalsStepEnded(how);
    } else {
        onWorkoutStepEnded(how);
    }
}

uint32_t Service::activeTimeMs() const
{
    return static_cast<uint32_t>(mTimeCounter.getValueActive()) * 1000u;
}

uint32_t Service::activeDistanceCm() const
{
    const float meters = mDistanceCounter.getValueActive();
    return meters > 0.0f ? static_cast<uint32_t>(meters * 100.0f) : 0u;
}

void Service::startIntervals()
{
    const Settings::Intervals& cfg = mSettings.intervals;

    LOG_DEBUG("Intervals cfg: repeats=%u warmUp=%u coolDown=%u lastRest=%u "
             "runMetric=%u runTime=%u runDist=%.1f "
             "restMetric=%u restTime=%u restDist=%.1f\n",
             cfg.repeatsNum, cfg.warmUp, cfg.coolDown, cfg.lastRest,
             cfg.runMetric, cfg.runTime, cfg.runDistance,
             cfg.restMetric, cfg.restTime, cfg.restDistance);

    // A zero time or distance leaves the phase open, as before.
    const auto phase = [](Settings::Intervals::Metric metric, uint32_t timeSec, float distanceM) {
        using End = SDK::Workout::IntervalsSpec::Phase::End;
        SDK::Workout::IntervalsSpec::Phase ph;
        if (metric == Settings::Intervals::TIME && timeSec > 0) {
            ph.end    = End::Time;
            ph.timeMs = timeSec * 1000u;
        } else if (metric == Settings::Intervals::DISTANCE && distanceM > 0.0f) {
            ph.end        = End::Distance;
            ph.distanceCm = static_cast<uint32_t>(std::lround(distanceM * 100.0f));
        }
        return ph;
    };

    mIntervalsSpec          = SDK::Workout::IntervalsSpec{};
    mIntervalsSpec.repeats  = cfg.repeatsNum;
    mIntervalsSpec.run      = phase(cfg.runMetric, cfg.runTime, cfg.runDistance);
    mIntervalsSpec.rest     = phase(cfg.restMetric, cfg.restTime, cfg.restDistance);
    mIntervalsSpec.warmUp   = cfg.warmUp;
    mIntervalsSpec.coolDown = cfg.coolDown;
    mIntervalsSpec.lastRest = cfg.lastRest;
    mIntervalsLayout = SDK::Workout::buildIntervals(mIntervalsSpec, mProgram);
    mEngine.start(mProgram, 0, 0);
    mLeadIn.stepStarted();

    mTrackData.intervals = Track::IntervalsData{};
    // totalRepeats is the literal number of RUN-REST cycles the user selected.
    // repeatsNum == 0 means 'Open' (unlimited): totalRepeats stays 0 and the GUI
    // shows just the current repeat with no total.
    mTrackData.intervals.totalRepeats = cfg.repeatsNum;
    updateIntervalsData();
}

void Service::processIntervals()
{
    if (mIntervalsCompleted) {
        return;
    }

    const float speedMs = mSpeedFilter.getSpeed();
    const uint32_t speedMmps = speedMs > 0.0f ? static_cast<uint32_t>(speedMs * 1000.0f) : 0u;
    const auto how = mEngine.update(activeTimeMs(), activeDistanceCm(), speedMmps,
                                    mSpeedFilter.hasCurrentSample());
    if (how != SDK::Workout::Engine::Change::None) {
        onIntervalsStepEnded(how);
        return;
    }
    updateIntervalsData();

    // A beep each second as a timed or measured phase nears its end.
    if (mLeadIn.tick(mEngine.status())) {
        playBuzzerPattern(skLeadInBeepMs);
    }
}

void Service::onIntervalsStepEnded(SDK::Workout::Engine::Change how)
{
    mLeadIn.stepStarted();

    // The step that ended is recorded as its own lap, before the next begins.
    // An automatic end means its time or distance ran out.
    if (mLapNotEmpty) {
        saveLap(endedStepLap(how));
    }

    if (mEngine.status().finished) {
        LOG_INFO("Intervals: workout completed\n");

        // The programmed workout is done, but the session keeps running so the
        // user can record additional manual laps and end it themselves. Drop out
        // of intervals mode so the track screen reverts to normal faces and R2
        // records a lap (not a phase advance).
        mIntervalsCompleted = true;
        mIntervalsMode = false;
        mTrackData.intervalsMode = false;

        notifyStepChange();
        sendGui<CustomMessage::IntervalsWorkoutCompleted>();
        return;
    }

    // Every change of phase alerts the same way, whether the phase ran out
    // or the runner moved on with R2.
    updateIntervalsData();
    sendGui<CustomMessage::IntervalsPhaseAlert>(mTrackData.intervals);
    notifyStepChange();
}

Track::IntervalsPhase Service::intervalsPhase(uint16_t step) const
{
    if (step == mIntervalsLayout.warmUp) {
        return Track::IntervalsPhase::WARM_UP;
    }
    if (step == mIntervalsLayout.coolDown) {
        return Track::IntervalsPhase::COOL_DOWN;
    }
    if (step == mIntervalsLayout.rest) {
        return Track::IntervalsPhase::REST;
    }
    return Track::IntervalsPhase::RUN;
}

void Service::updateIntervalsData()
{
    const SDK::Workout::Engine::Status& st = mEngine.status();
    const SDK::Workout::Step&           step = mProgram.steps[st.step];
    Track::IntervalsData&               iv   = mTrackData.intervals;

    iv.phase = intervalsPhase(st.step);
    switch (step.end) {
    case SDK::Workout::StepEnd::Time:
        iv.metric        = Track::IntervalsMetric::TIME_REMAINING;
        iv.phaseTimerSec = static_cast<std::time_t>(st.remainingMs / 1000u);
        iv.distRemaining = 0.0f;
        break;
    case SDK::Workout::StepEnd::Distance:
        iv.metric        = Track::IntervalsMetric::DISTANCE;
        iv.phaseTimerSec = 0;
        iv.distRemaining = static_cast<float>(st.remainingCm) / 100.0f;
        break;
    default:
        iv.metric        = Track::IntervalsMetric::TIME_OPEN;
        iv.phaseTimerSec = static_cast<std::time_t>(st.stepTimeMs / 1000u);
        iv.distRemaining = 0.0f;
        break;
    }

    const uint32_t repeat = SDK::Workout::intervalsRepeat(mIntervalsSpec, mIntervalsLayout, st);
    iv.repeat = static_cast<uint8_t>(std::min<uint32_t>(repeat, UINT8_MAX));
}

Service::LapEnd Service::workoutLap(uint16_t step, SDK::Fit::LapTrigger trigger) const
{
    LapEnd end;
    end.trigger = trigger;
    uint16_t index = 0;
    if (SDK::Workout::fitStepIndex(mProgram, step, index)) {
        end.wktStepIndex = index;
        // As the file gave it; a file that left it out gets the step's kind.
        const SDK::Workout::Step& s = mProgram.steps[step];
        if (s.raw.intensity != static_cast<uint8_t>(SDK::Fit::Intensity::Invalid)) {
            end.intensity = static_cast<SDK::Fit::Intensity>(s.raw.intensity);
        } else {
            switch (s.intensity) {
            case SDK::Workout::Intensity::Rest:     end.intensity = SDK::Fit::Intensity::Rest; break;
            case SDK::Workout::Intensity::Warmup:   end.intensity = SDK::Fit::Intensity::Warmup; break;
            case SDK::Workout::Intensity::Cooldown: end.intensity = SDK::Fit::Intensity::Cooldown; break;
            default:                                end.intensity = SDK::Fit::Intensity::Active; break;
            }
        }
    }
    return end;
}

Service::LapEnd Service::endedStepLap(SDK::Workout::Engine::Change how) const
{
    const SDK::Workout::Engine::Ended& ended = mEngine.ended();
    LapEnd end = workoutLap(ended.step, lapTrigger(how, ended.step));

    // The engine was given these same totals this tick, and a step that ran
    // out ended short of them; one ended by hand ends here. Its distance is
    // the engine's, so a distance step's lap is exactly that distance.
    if (how == SDK::Workout::Engine::Change::Auto) {
        const uint32_t nowMs = activeTimeMs();
        end.ranOut  = true;
        end.carryMs = ended.atTimeMs < nowMs ? nowMs - ended.atTimeMs : 0u;
        end.stepM   = static_cast<float>(ended.distanceCm) / 100.0f;
    }
    return end;
}

SDK::Fit::LapTrigger Service::lapTrigger(SDK::Workout::Engine::Change how, uint16_t step) const
{
    // An automatic end means the step's time or distance ran out.
    if (how != SDK::Workout::Engine::Change::Auto) {
        return SDK::Fit::LapTrigger::Manual;
    }
    return mProgram.steps[step].end == SDK::Workout::StepEnd::Distance
               ? SDK::Fit::LapTrigger::Distance
               : SDK::Fit::LapTrigger::Time;
}

void Service::notifyStepChange()
{
    LOG_DEBUG("Step change\n");

    // The alert screen, then the next one: keep the backlight on for both.
    backlightOn(skBacklightTimeout * 2);
    playVibroPattern(SDK::Message::RequestVibroPlay::Effect::SHORT_DOUBLE_CLICK_STRONG_1_100);
    playBuzzerPattern(150, 2);
}


// =============================================================================
// Structured workouts
// =============================================================================

SDK::Workout::Ymd Service::localDate()
{
    const std::tm t = mTimeTracker.getLocalTime(std::time(nullptr));
    const int year = t.tm_year + 1900;
    if (year < 2020) {
        return 0;  // the clock has not been set
    }
    return static_cast<SDK::Workout::Ymd>(year) * 10000u
         + static_cast<SDK::Workout::Ymd>(t.tm_mon + 1) * 100u
         + static_cast<SDK::Workout::Ymd>(t.tm_mday);
}

void Service::scanWorkouts()
{
    // The GUI keeps a pointer to the list, and the scan reads each file into
    // mProgram, so the list is only built while no run is going.
    if (mTrackState == Track::State::INACTIVE) {
        mSchedule.load();
        mLibrary.scan(mKernel.fs, localDate(), mReader, mProgram);
        LOG_INFO("Workouts: %u listed, %u left out of a full list\n",
                 static_cast<unsigned>(mLibrary.size()), static_cast<unsigned>(mLibrary.dropped()));
    }
}

void Service::sendWorkoutList()
{
    // Today's workout is offered at launch unless it was completed.
    uint16_t today = CustomMessage::WorkoutList::kNoToday;
    const size_t t = mLibrary.today();
    if (t != SDK::Workout::Library::kNone
        && !mSchedule.isCompleted(mLibrary.entry(t).date, mLibrary.entry(t).file)) {
        today = static_cast<uint16_t>(t);
    }
    sendGui<CustomMessage::WorkoutList>(&mLibrary, today);
}

bool Service::readWorkout(uint16_t index)
{
    char path[SDK::Interface::IFileSystem::skMaxPathLen];
    if (index >= mLibrary.size() || !mLibrary.path(index, path, sizeof(path))) {
        return false;
    }
    auto file = mKernel.fs.file(path);
    if (!file) {
        return false;
    }
    const auto result = mReader.read(*file, mProgram);
    if (result != SDK::Fit::FitWorkoutReader::Result::Ok) {
        LOG_WARNING("Can't read %s: %s\n", path, SDK::Fit::FitWorkoutReader::resultName(result));
        return false;
    }
    return true;
}

void Service::handleEvent(const CustomMessage::WorkoutDetailsRequest& event)
{
    // Only before a run: during one, mProgram holds the workout being run.
    const bool ok = mTrackState == Track::State::INACTIVE && readWorkout(event.index);
    sendGui<CustomMessage::WorkoutDetails>(event.index, ok ? &mProgram : nullptr);
}

bool Service::startWorkout(uint16_t index)
{
    // Read again: the file may have changed since the list was made.
    if (!readWorkout(index)) {
        LOG_WARNING("Workout %u not started; this is a free run\n", static_cast<unsigned>(index));
        return false;
    }
    mEngine.start(mProgram, 0, 0);
    mLeadIn.stepStarted();
    startWorkoutStep();

    const SDK::Workout::Library::Entry& e = mLibrary.entry(index);
    if (e.date != 0) {
        mWorkoutDate = e.date;
        std::memcpy(mWorkoutFile, e.file, sizeof(mWorkoutFile));
        if (!mSchedule.started(e.date, e.file)) {
            LOG_ERROR("Can't save the workout schedule state\n");
        }
    }
    LOG_INFO("Workout started: %s\n", mProgram.name);
    return true;
}

bool Service::hasTrustedHr() const
{
    return mHrCounter.getCurrent() > 20 && mTrackData.hrTrustLevel >= 1 && mTrackData.hrTrustLevel <= 3;
}

bool Service::hrBand(const SDK::Workout::Step& step, float& low, float& high) const
{
    // Zone n is [threshold n-1, threshold n); the last threshold is maximum HR.
    const float maxHr = mHrThresholds[CustomMessage::kHrThresholdsCount - 1];
    switch (step.hrKind) {
    case SDK::Workout::HeartRateTarget::Zone:
        if (step.hrZone < 1 || step.hrZone >= CustomMessage::kHrThresholdsCount) {
            return false;
        }
        low  = mHrThresholds[step.hrZone - 1];
        high = mHrThresholds[step.hrZone];
        break;
    case SDK::Workout::HeartRateTarget::Bpm:
        low  = step.hrLow;
        high = step.hrHigh;
        break;
    case SDK::Workout::HeartRateTarget::PercentMax:
        low  = step.hrLow * maxHr / 100.0f;
        high = step.hrHigh * maxHr / 100.0f;
        break;
    }
    // A file may give the ends either way round.
    if (low > high) {
        std::swap(low, high);
    }
    return high > 0.0f;
}

void Service::startWorkoutStep()
{
    const SDK::Workout::Step& s = mProgram.steps[mEngine.status().step];
    mZoneAlerts.stepStarted();
    mAlertRepeat = nullptr;   // the last step's alert does not repeat into this one
    mBandLow  = 0.0f;
    mBandHigh = 0.0f;

    // Both gauges run on every step: an untargeted one still has a value and
    // a step average to show.
    if (s.target == SDK::Workout::Target::Speed && s.speedLowMmps > 0 && s.speedHighMmps > 0) {
        mBandLow  = static_cast<float>(std::min(s.speedLowMmps, s.speedHighMmps)) / 1000.0f;
        mBandHigh = static_cast<float>(std::max(s.speedLowMmps, s.speedHighMmps)) / 1000.0f;
        mSpeedGauge.startStep(mBandLow, mBandHigh);
    } else {
        mSpeedGauge.startStep();
    }

    float low = 0.0f;
    float high = 0.0f;
    if (s.target == SDK::Workout::Target::HeartRate && hrBand(s, low, high)) {
        mBandLow  = low;
        mBandHigh = high;
        mHrGauge.startStep(low, high);
    } else {
        mHrGauge.startStep();
    }
}

SDK::Workout::Zone Service::targetZone() const
{
    switch (mProgram.steps[mEngine.status().step].target) {
    case SDK::Workout::Target::Speed:     return mSpeedGauge.zone();
    case SDK::Workout::Target::HeartRate: return mHrGauge.zone();
    default:                              return SDK::Workout::Zone::Unknown;
    }
}

void Service::processWorkout()
{
    const float    speedMs   = mSpeedFilter.getSpeed();
    const uint32_t speedMmps = speedMs > 0.0f ? static_cast<uint32_t>(speedMs * 1000.0f) : 0u;
    const auto how = mEngine.update(activeTimeMs(), activeDistanceCm(), speedMmps,
                                    mSpeedFilter.hasCurrentSample());
    if (how != SDK::Workout::Engine::Change::None) {
        onWorkoutStepEnded(how);
        return;
    }
    const SDK::Workout::Engine::Status& st = mEngine.status();
    mWorkoutReachedEnd = mWorkoutReachedEnd || st.reachedEnd;

    // The filter's validity rides over a second that brings no fresh sample;
    // the gauge treats a false as a lost signal, and so it must stay until
    // the distance across a lost fix has come in.
    mSpeedGauge.tick(speedMs, mSpeedFilter.isValid() && mGpsCatchUp.caughtUp(),
                     st.stepDistanceCm);
    mHrGauge.tick(mHrCounter.getCurrent(), hasTrustedHr());

    const auto alert = mZoneAlerts.tick(targetZone());
    const bool beep  = mLeadIn.tick(st);
    if (alert != SDK::Workout::ZoneAlerts::Alert::None) {
        playZoneAlert(alert);
    } else if (beep) {
        playBuzzerPattern(skLeadInBeepMs);
    }
    sendWorkoutData();
}

void Service::onWorkoutStepEnded(SDK::Workout::Engine::Change how)
{
    mLeadIn.stepStarted();

    // The step that ended is recorded as its own lap, before the next begins.
    if (mLapNotEmpty) {
        saveLap(endedStepLap(how));
    }
    mWorkoutReachedEnd = mWorkoutReachedEnd || mEngine.status().reachedEnd;

    if (mEngine.status().finished) {
        LOG_INFO("Workout completed\n");
        // The run carries on as a free run, as after Intervals.
        endWorkout();
        notifyStepChange();
        sendGui<CustomMessage::IntervalsWorkoutCompleted>();
        return;
    }

    // Every step change alerts the same way, whether the step ran out or the
    // runner moved on.
    startWorkoutStep();
    sendWorkoutSteps();
    notifyStepChange();
    sendWorkoutData();
}

void Service::handleEvent(const CustomMessage::WorkoutEnd& /*event*/)
{
    if (!mWorkoutMode || mTrackState == Track::State::INACTIVE) {
        return;
    }
    // Completion already reached stands; ending before it does not count.
    // The step in progress ends here as a manual lap. next() is not used: on
    // the last step it would count the workout as completed.
    mWorkoutReachedEnd = mWorkoutReachedEnd || mEngine.status().reachedEnd;
    if (mLapNotEmpty) {
        saveLap(workoutLap(mEngine.status().step, SDK::Fit::LapTrigger::Manual));
    }
    LOG_INFO("Workout ended\n");
    endWorkout();
}

void Service::endWorkout()
{
    mEngine.stop();
    mWorkoutMode = false;
    mTrackData.workoutMode = false;
}

void Service::sendWorkoutData()
{
    const SDK::Workout::Engine::Status& st = mEngine.status();
    const SDK::Workout::Step&           s  = mProgram.steps[st.step];

    auto msg = SDK::make_msg<CustomMessage::WorkoutData>(mKernel);
    if (!msg) {
        return;
    }
    msg->remainingMs  = st.remainingMs;
    msg->remainingCm  = st.remainingCm;
    msg->stepTimeMs   = st.stepTimeMs;
    msg->rep          = st.rep;
    msg->reps         = st.reps;
    msg->stepEnd      = static_cast<uint8_t>(s.end);
    msg->target       = static_cast<uint8_t>(s.target);
    msg->intensity    = static_cast<uint8_t>(s.intensity);
    msg->leadIn       = st.leadIn;
    msg->low          = mBandLow;
    msg->high         = mBandHigh;
    msg->zone         = static_cast<uint8_t>(targetZone());

    if (s.target == SDK::Workout::Target::Speed && mBandHigh > 0.0f) {
        // The arc is laid out on pace, with faster to the right. At or below
        // the floor the live pace has, the speed goes as 0, which shows no
        // pace, as the live pace does.
        const auto  pace  = [](float mps) { return mps > 0.05f ? 1000.0f / mps : 1.0e6f; };
        const float speed = mSpeedGauge.valueMps();
        msg->value = speed > mSpeedFilter.getMinValid() ? speed : 0.0f;
        msg->arc   = 1.0f - SDK::Workout::arcFraction(pace(msg->value), pace(mBandHigh),
                                                      pace(mBandLow), skArcMarginSecPerKm);
    } else if (s.target == SDK::Workout::Target::HeartRate && mBandHigh > 0.0f) {
        msg->value = mHrGauge.valueBpm();
        msg->arc   = SDK::Workout::arcFraction(msg->value, mBandLow, mBandHigh, skArcMarginBpm);
    }
    msg.send();
}

void Service::sendWorkoutSteps()
{
    const SDK::Workout::Engine::Status& st = mEngine.status();
    sendWorkoutStep(&mProgram.steps[st.step], false);
    uint16_t next = 0;
    sendWorkoutStep(mEngine.peekNext(next) ? &mProgram.steps[next] : nullptr, true);
}

void Service::sendWorkoutStep(const SDK::Workout::Step* step, bool next)
{
    auto msg = SDK::make_msg<CustomMessage::WorkoutStep>(mKernel);
    if (!msg) {
        return;
    }
    msg->next = next;
    msg->none = step == nullptr;
    if (step) {
        const char* notes = step->notes[0] != '\0' ? step->notes : step->name;
        std::strncpy(msg->notes, notes, sizeof(msg->notes) - 1);
        SDK::Workout::stepDuration(*step, mIsImperial, msg->duration, sizeof(msg->duration));
        SDK::Workout::stepTarget(*step, mIsImperial, msg->target, sizeof(msg->target));
        msg->intensity = static_cast<uint8_t>(step->intensity);
        if (!next) {
            msg->rep  = mEngine.status().rep;
            msg->reps = mEngine.status().reps;
        }
    }
    msg.send();
}

void Service::playAlertTwice(const SDK::Message::RequestBuzzerPlay::Note notes[], uint8_t count)
{
    static constexpr uint32_t kGapMs = 1000;

    // Both playings do not fit one message, so the repeat is a second
    // message, sent once the first has played and the gap has passed. It is
    // not sent sooner: a message that arrives while notes are playing cuts
    // the current note short. The service loop runs at least every 500 ms,
    // so the gap is 1-1.5 s.
    if (count > SDK::Message::RequestBuzzerPlay::skMaxNotes) {
        count = SDK::Message::RequestBuzzerPlay::skMaxNotes;
    }
    if (count == 0) {
        return;
    }
    playBuzzerNotes(notes, count);

    uint32_t playMs = 0;
    for (uint8_t i = 0; i < count; ++i) {
        playMs += notes[i].time;
    }
    mAlertRepeat        = notes;
    mAlertRepeatCount   = count;
    mAlertRepeatFromMs  = mKernel.sys.getTimeMs();
    mAlertRepeatAfterMs = playMs + kGapMs;
}

void Service::sendAlertRepeat()
{
    if (mAlertRepeat == nullptr) {
        return;
    }
    // Once the run is paused or stopped, or the workout has ended, the repeat
    // no longer applies.
    if (!mWorkoutMode || mTrackState != Track::State::ACTIVE) {
        mAlertRepeat = nullptr;
        return;
    }
    if (SDK::Timer::elapsed(mKernel.sys.getTimeMs(), mAlertRepeatFromMs) < mAlertRepeatAfterMs) {
        return;
    }
    playBuzzerNotes(mAlertRepeat, mAlertRepeatCount);
    mAlertRepeat = nullptr;
}

void Service::playZoneAlert(SDK::Workout::ZoneAlerts::Alert alert)
{
    // Pitch, rhythm and loudness tell them apart: too slow is long and falls
    // from C7 to C6 twice, too fast is short and rises from C8 to C9 twice,
    // and back in range rises through a C7 major triad (4 : 5 : 6). A kernel
    // without pitch support plays every note at its default pitch, so the
    // rhythms alone still tell them apart. Each plays twice, about 1 s apart.
    static constexpr uint16_t kLowHz  = 1047;  // C6
    static constexpr uint16_t kHighHz = 8372;  // C9
    static constexpr uint16_t kMidHz  = 4186;  // C8
    static constexpr uint16_t kRootHz = 2093;  // C7
    // Each silence keeps the pitch before it, so the buzzer is not retuned for it.
    static const SDK::Message::RequestBuzzerPlay::Note kBackIn[] = {
        {120, 100, 0, kRootHz},
        {30, 0, 0, kRootHz},
        {120, 100, 0, kRootHz * 5 / 4},
        {30, 0, 0, kRootHz * 5 / 4},
        {240, 100, 0, kRootHz * 3 / 2},
    };
    static const SDK::Message::RequestBuzzerPlay::Note kBelow[] = {
        {300, 100, 0, kRootHz},
        {150, 0, 0, kRootHz},
        {300, 100, 0, kLowHz},
        {150, 0, 0, kLowHz},
        {300, 100, 0, kRootHz},
        {150, 0, 0, kRootHz},
        {300, 100, 0, kLowHz},
    };
    static const SDK::Message::RequestBuzzerPlay::Note kAbove[] = {
        {80, 100, 0, kMidHz},
        {80, 0, 0, kMidHz},
        {80, 100, 0, kHighHz},
        {80, 0, 0, kHighHz},
        {80, 100, 0, kMidHz},
        {80, 0, 0, kMidHz},
        {80, 100, 0, kHighHz},
    };

    backlightOn();
    switch (alert) {
    case SDK::Workout::ZoneAlerts::Alert::Above:  // too fast, or heart rate too high
        playAlertTwice(kAbove, sizeof(kAbove) / sizeof(kAbove[0]));
        playVibroPattern(SDK::Message::RequestVibroPlay::Effect::DOUBLE_CLICK_100);
        break;
    case SDK::Workout::ZoneAlerts::Alert::Below:  // too slow, or heart rate too low
        playAlertTwice(kBelow, sizeof(kBelow) / sizeof(kBelow[0]));
        playVibroPattern(SDK::Message::RequestVibroPlay::Effect::ALERT_750MS_100);
        break;
    case SDK::Workout::ZoneAlerts::Alert::BackIn:  // brief and cheerful
        playAlertTwice(kBackIn, sizeof(kBackIn) / sizeof(kBackIn[0]));
        playVibroPattern(SDK::Message::RequestVibroPlay::Effect::STRONG_CLICK_100);
        break;
    default:
        break;
    }
}

// -- HybridX Run: the VO2max estimate (docs/NOTES.md) ----------------------------------

void Service::loadVo2()
{
    // Read once at start, as the SDK intends (Docs/app-config-fields.md 7.2):
    // a change on the phone applies the next time the app opens. On the heap,
    // once, as HybridX Race and Streak do: not in the 1 Hz path.
    // Kept (R5), so a change made on the watch is written back to the same
    // file the phone writes, as HybridX Race does.
    mConfig.reset(new SDK::AppConfig(mKernel, RunConfig::kFileName, RunConfig::kFields, RunConfig::kFieldCount));
    mVo2Input.birthYear     = static_cast<uint16_t>(mConfig->getInt(RunConfig::kBirthYear));
    mVo2Input.birthMonth    = static_cast<uint8_t>(mConfig->getInt(RunConfig::kBirthMonth));
    mVo2Input.enteredMaxHr  = static_cast<uint8_t>(mConfig->getInt(RunConfig::kMaxHr));
    mVo2Input.enteredRestHr = static_cast<uint8_t>(mConfig->getInt(RunConfig::kRestingHr));
    mVo2TuningLog           = mConfig->getBool(RunConfig::kTuningLog);
    LOG_INFO("VO2 profile: born %u/%u, max HR %u, resting HR %u (0 = not set), tuning log %u\n",
             mVo2Input.birthMonth, mVo2Input.birthYear, mVo2Input.enteredMaxHr, mVo2Input.enteredRestHr,
             mVo2TuningLog);

    char buf[RunVo2::Vo2History::kMaxJsonBytes];
    size_t len = RunVo2::SafeFile::read(mKernel.fs, kVo2File, false, buf, sizeof(buf));
    if (len == 0 || !mVo2History.fromJson(buf, len)) {
        len = RunVo2::SafeFile::read(mKernel.fs, kVo2File, true, buf, sizeof(buf));
        if (len == 0 || !mVo2History.fromJson(buf, len)) {
            mVo2History.clear();
            LOG_INFO("No VO2max history yet\n");
        } else {
            LOG_WARNING("vo2.json unreadable: using the backup\n");
        }
    }
    mVo2Input.autoMaxHr   = mVo2History.autoMaxHr();
    mVo2Input.watchRestHr = mVo2History.watchRestHr();   // until the sensor reports

    // Runs HybridX Trail and X Training have recorded since this app last opened count too,
    // each app's from its own three files, behind its own mark.
    ingestSharedRuns(RunVo2::RunSource::Trail);
    ingestSharedRuns(RunVo2::RunSource::Training);

    // The kept runs, scored again if the athlete's numbers or the method changed since.
    rescoreIfNeeded();

    // Also at start (R6), so the glance gets the version 2 file (with the
    // trend) after an update, before the next run is saved.
    writeSharedVo2();

    mVo2Info            = CustomMessage::Vo2Info{};
    mVo2Info.rollingX10 = mVo2History.rollingX10();
    mVo2Info.runs       = mVo2History.size();
    LOG_INFO("VO2max history: %u runs, shown %u (x10), auto max HR %u from %u runs, resting HR %u\n",
             mVo2Info.runs, mVo2Info.rollingX10, mVo2Input.autoMaxHr, mVo2History.runMaxCount(),
             mVo2Input.watchRestHr);
}

void Service::sendRunStats()
{
    RunVo2::RunStatsResult stats;   // all zero when there is no run or no memory for one
    if (mRunStats) {
        stats = mRunStats->result();
    }
    sendGui<CustomMessage::RunStatsUpd>(stats);
    if (stats.activeSec > 0) {
        // Integers only. docs/experiments/fit_detail_report.py --log reads this line back.
        LOG_INFO("Run detail: %lu s; zones %lu/%lu/%lu/%lu/%lu/%lu s; best %lu/%lu/%lu ms; "
                 "half pace %u/%u s/km; GAP %u mm/s; drift %u (%d)\n",
                 static_cast<unsigned long>(stats.activeSec),
                 static_cast<unsigned long>(stats.zoneSec[0]), static_cast<unsigned long>(stats.zoneSec[1]),
                 static_cast<unsigned long>(stats.zoneSec[2]), static_cast<unsigned long>(stats.zoneSec[3]),
                 static_cast<unsigned long>(stats.zoneSec[4]), static_cast<unsigned long>(stats.zoneSec[5]),
                 static_cast<unsigned long>(stats.bestMs[0]), static_cast<unsigned long>(stats.bestMs[1]),
                 static_cast<unsigned long>(stats.bestMs[2]),
                 static_cast<unsigned>(stats.halfPace[0] * 1000.0f + 0.5f), static_cast<unsigned>(stats.halfPace[1] * 1000.0f + 0.5f),
                 static_cast<unsigned>(stats.gapSpeedMmps), static_cast<unsigned>(stats.driftStatus),
                 static_cast<int>(stats.driftX10));
    }
}

void Service::updateForm()
{
    // Unsigned delta: the ms clock wraps. The sensor stamps nothing of its own, so a stalled
    // one would otherwise leave its last value on the screen and in every record.
    const uint32_t nowMs = this->nowMs();
    const bool fresh     = mCadenceSeen && static_cast<uint32_t>(nowMs - mCadenceLastMs) <= kFormFreshMs;
    mFormCadenceOk       = fresh && mRunningCadence.cadenceValid && mRunningCadence.cadenceSpm > 0.0f;

    // Implied step length is derived SDK-side from the corrected GPS speed and the cadence (the
    // kernel no longer emits it), gated to 0.15-2.50 m.
    SDK::Calibration::StrideMath::StepLength stepLen =
        SDK::Calibration::StrideMath::impliedStepLengthM(
            mSpeedFilter.getInstantSpeed(),
            mSpeedFilter.hasCurrentSample() && !mGpsDeadReckoning,
            mRunningCadence.cadenceSpm, mFormCadenceOk);
    if (mTreadmill) {
        // HybridX Run: indoors the step is the stride model's (a stride is two steps), as the
        // SDK's Treadmill example writes it; there is no GPS speed to imply one from.
        const float step = mFormCadenceOk ? mTreadModel.treadmillStrideLengthM(mRunningCadence.cadenceSpm) / 2.0f
                                          : 0.0f;
        stepLen.valid  = step > 0.0f;
        stepLen.meters = step;
    }
    mFormStepOk = mFormCadenceOk && stepLen.valid;
    mFormStepM  = mFormStepOk ? stepLen.meters : 0.0f;

    RunVo2::FormSecond s;
    s.cadenceValid = mFormCadenceOk;
    const float x10 = mRunningCadence.cadenceSpm * 10.0f + 0.5f;
    s.cadenceX10   = mFormCadenceOk ? static_cast<uint16_t>(x10 > 65535.0f ? 65535.0f : x10) : 0;
    s.stepValid    = mFormStepOk;
    s.stepMm       = mFormStepOk ? static_cast<uint16_t>(mFormStepM * 1000.0f + 0.5f) : 0;
    if (mTrackState == Track::State::ACTIVE) {
        mForm.addSecond(s);   // a paused second is not counted
    }

    // For the screen: whole steps per minute and millimetres, 0 = none.
    mTrackData.cadenceSpm      = static_cast<uint16_t>((s.cadenceX10 + 5u) / 10u);
    mTrackData.stepLengthMm    = s.stepMm;
    mTrackData.cadenceAvgSpm   = static_cast<uint16_t>((mForm.cadenceAvgX10() + 5u) / 10u);
    mTrackData.stepLengthAvgMm = mForm.stepAvgMm();
}

void Service::feedVo2()
{
    const uint32_t nowMs = this->nowMs();
    // Unsigned deltas: the ms clock wraps.
    const bool hrFresh    = mHrSeen && static_cast<uint32_t>(nowMs - mHrLastMs) <= kVo2FreshMs;
    const bool speedFresh = mSpeedSeen && static_cast<uint32_t>(nowMs - mSpeedLastMs) <= kVo2FreshMs;
    const bool gradeFresh = mGradeSeen && static_cast<uint32_t>(nowMs - mGradeLastMs) <= kVo2FreshMs;

    const float hr    = mHrCounter.getCurrent();
    const float trust = mTrackData.hrTrustLevel;

    RunVo2::Sample s;
    s.active        = (mTrackState == Track::State::ACTIVE);
    // The corrected speed, not the receiver's raw one: the AG3335's speed over ground reads
    // 0.7% (open road) to 5.8% (tree cover) low against the position track, and the ACSM cost is
    // proportional to speed, so the raw figure biased VO2max low by about the same amount.
    // getInstantSpeed() is the latest sample times the filter's scale, at the same 1 Hz as the
    // raw feed was; hasCurrentSample() is false on a tick without a current fix. The filter was
    // ticked earlier in processTrack(). (R6b)
    s.speedMs       = mSpeedFilter.getInstantSpeed();
    s.speedValid    = mSpeedFilter.hasCurrentSample() && speedFresh;
    s.speedScale    = mSpeedFilter.getScale();
    s.deadReckoning = mGpsDeadReckoning;
    s.gradePct      = mGradeData.gradePct;
    s.gradeValid    = mGradeData.gradeValid && gradeFresh;   // stale: taken as level
    s.hrBpm         = (hrFresh && hr > 0.0f && hr < 255.0f) ? static_cast<uint8_t>(hr + 0.5f) : 0;
    s.hrTrust       = trust;   // the raw value: the core applies RunLVGL's 1-3 test
    if (mTreadmill) {
        // A treadmill run counts towards the detail page only (zones, splits, halves): its
        // speed is worked out from cadence and its incline is unknown, so it has no VO2max
        // (Jon, 27 October 2026; NOTES, "Treadmill").
        s.speedMs       = mTreadEstimator.speedMps();
        s.speedValid    = mTreadEstimator.speedValid();
        s.speedScale    = 1.0f;
        s.deadReckoning = false;
        s.gradeValid    = false;
        if (mRunStats) {
            mRunStats->addSecond(s, mDistanceCounter.getValueActive());
        }
        return;
    }
    mVo2Run.addSecond(s);
    if (mRunStats) {
        mRunStats->addSecond(s, mDistanceCounter.getValueActive());   // HybridX Run: the detail page
    }

    // The tuning log: one row per closed window (about once a minute).
    RunVo2::WindowLog w;
    if (mVo2Run.popWindowLog(w)) {
        // Every window as built, kept for this run's Runs/ file (re-scoring): the first two hours.
        if (mRunWin && mRunWinCount < RunVo2::kWindowFileMaxWindows) {
            mRunWin[mRunWinCount++] = mVo2Run.lastWindow();
        }
        if (mVo2LogFile) {
            writeVo2Log(RunVo2::Log::windowLine(w, mVo2LogLine, sizeof(mVo2LogLine)));
        }
    }
}

void Service::finishVo2(std::time_t endUtc)
{
    // This run's sustained max joins the last runs'; the auto max is the
    // second-highest of them (Vo2Config kAutoMaxConfirmRuns), so one artefact
    // cannot raise it. Recorded even when a max HR is entered, so clearing
    // that later finds candidates; used only when none is entered.
    mVo2History.addRunMax(mVo2Run.sustainedMaxHr());
    mVo2Input.autoMaxHr = mVo2History.autoMaxHr();

    const RunVo2::Profile   profile = RunVo2::resolveProfile(mVo2Input, endUtc);
    const RunVo2::RunResult result  = mVo2Run.estimate(profile);
    const RunVo2::WindowCounts& c   = mVo2Run.counts();
    LOG_INFO("VO2 windows: %u kept (%u after a change of pace), %u warm-up, %u gaps, %u unsteady, %u grade, "
             "%u overflow, %u lagged\n",
             c.accepted, c.afterChange, c.warmUp, c.gaps, c.unsteady, c.grade, c.overflow, c.lagged);
    LOG_INFO("VO2 run: status %u (profile %u), %u (x10) from %u windows (%u too easy, %u above max, %u implausible); "
             "max HR %u (source %u), rest %u, run max %u\n",
             static_cast<unsigned>(result.status), static_cast<unsigned>(result.profileStatus),
             result.vo2x10, result.windowsUsed, result.tooEasy, result.aboveMax, result.implausible,
             profile.maxHr, static_cast<unsigned>(profile.maxSource), profile.restHr,
             mVo2Run.sustainedMaxHr());

    {
        // The run's average pace as if level (L3 shows it; for now the log has it).
        const float gap = mVo2Run.avgGradeAdjustedSpeedMs();
        LOG_INFO("Average grade-adjusted pace: %u s/km over %lu s moving\n",
                 gap > 0.0f ? static_cast<unsigned>(1000.0f / gap + 0.5f) : 0u,
                 static_cast<unsigned long>(mVo2Run.movingSec()));
    }

    if (result.status == RunVo2::RunStatus::Ok) {
        uint32_t before[RunVo2::Config::kHistoryRuns];
        const uint8_t n = historyUtcs(before);
        mVo2History.add(RunVo2::RunRecord{static_cast<uint32_t>(endUtc), result.vo2x10, result.windowsUsed});
        // Its windows, so it can be scored again (re-scoring); the run that left the history goes.
        if (mRunWin && mRunWinCount > 0) {
            std::unique_ptr<char[]> buf(new (std::nothrow) char[RunVo2::kWindowFileBytes]);
            const size_t len = buf ? RunVo2::writeWindowFile(buf.get(), RunVo2::kWindowFileBytes,
                                                              static_cast<uint32_t>(endUtc),
                                                              mVo2Run.sustainedMaxHr(), mRunWin.get(), mRunWinCount)
                                   : 0;
            writeRunFile(static_cast<uint32_t>(endUtc), buf.get(), len);
        }
        pruneRunFiles(before, n);
    }
    LOG_INFO("Run windows collected for re-scoring: %u (kept with the run only if it has a figure)\n",
             static_cast<unsigned>(mRunWinCount));
    mRunWin.reset();   // the 3 KB goes back until the next GPS run
    mRunWinCount = 0;
    // P3, measured first: what the guards and the age limit would give. Nothing below uses them.
    const uint16_t shownWithin = mVo2History.rollingX10Within(static_cast<uint32_t>(endUtc));
    LOG_INFO("VO2 what-if: without lag %u, halves %u/%u, spread %u (x10); shown %u, %u-day limit %u\n",
             result.withoutLagX10, result.firstHalfX10, result.secondHalfX10, result.spreadX10,
             mVo2History.rollingX10(), static_cast<unsigned>(RunVo2::Config::kMaxRunAgeDays), shownWithin);
    if (mVo2LogFile) {
        writeVo2Log(RunVo2::Log::resultLine(result, profile, mVo2Run.sustainedMaxHr(),
                                            mVo2LogLine, sizeof(mVo2LogLine)));
        writeVo2Log(RunVo2::Log::whatIfLine(result, mVo2History.rollingX10(), shownWithin,
                                            mVo2LogLine, sizeof(mVo2LogLine)));
        closeVo2Log(false);
    }

    saveVo2Files();

    mVo2Info.rollingX10    = mVo2History.rollingX10();
    mVo2Info.runs          = mVo2History.size();
    mVo2Info.hasRun        = true;
    mVo2Info.runStatus     = static_cast<uint8_t>(result.status);
    mVo2Info.profileStatus = static_cast<uint8_t>(result.profileStatus);
    mVo2Info.runX10        = result.status == RunVo2::RunStatus::Ok ? result.vo2x10 : 0;
    mVo2Info.windowsUsed   = result.windowsUsed;
    mVo2Info.spreadX10     = result.status == RunVo2::RunStatus::Ok ? result.spreadX10 : 0;
    mVo2Info.maxHr         = profile.maxHr;
    mVo2Info.maxSource     = static_cast<uint8_t>(profile.maxSource);
    mVo2Info.restHr        = profile.restHr;
    sendVo2Info();
}

void Service::writeSharedVo2()
{
    char buf[RunVo2::Vo2History::kMaxSharedJsonBytes];
    const size_t len = mVo2History.toSharedJson(buf, sizeof(buf));
    if (len == 0 || !mKernel.fs.mkdir(kSharedDir)
        || !RunVo2::SafeFile::write(mKernel.fs, kSharedFile, buf, len)) {
        LOG_WARNING("Could not save the public vo2max.json\n");
    }
}

void Service::writeActivityLink(const ActivityWriter::TrackData& track)
{
    // The run, in the HybridX activity link's format, for HybridX Streak to count
    // (hybridx-link/docs/ACTIVITY_LINK.md). Its start is the one the .fit is named
    // from, so Streak counts it once however it finds it. Nothing here may get in
    // the way of the save: a failure is a warning.
    using namespace HybridXLink;

    const std::tm local = mTimeTracker.getLocalTime(mStartUtc);   // as the .fit's name is made
    const uint32_t startUtc = static_cast<uint32_t>(mStartUtc);
    const int16_t  tzMin    = tzOffsetMinutes(startUtc, calendarSeconds(local.tm_year + 1900, local.tm_mon + 1, local.tm_mday,
                                                                       local.tm_hour, local.tm_min, local.tm_sec));
    const Entry    e        = makeEntry(startUtc, tzMin, track.duration, track.distance, track.hrAvg, track.hrMax, Sport::Run,
                                        mLastLoad);
    if (!valid(e)) {
        LOG_WARNING("Not telling Streak about this run: its start (%lu) is not valid\n", static_cast<unsigned long>(e.startUtc));
        return;
    }

    // Two kMaxBytes buffers (the old file, the new one) on the heap, not the 10 KB stack.
    std::unique_ptr<char[]> buf(new (std::nothrow) char[2 * kMaxBytes]);
    if (!buf) {
        LOG_WARNING("No memory to tell Streak about this run\n");
        return;
    }
    char* const oldText = buf.get();
    char* const newText = buf.get() + kMaxBytes;

    // The old file: the primary if it reads, else its backup, else none (append starts afresh).
    const char* path = slotPath(Slot::Run);
    size_t oldLen    = RunVo2::SafeFile::read(mKernel.fs, path, false, oldText, kMaxBytes);
    ActivityFile probe;   // about 330 bytes of stack: only to see that the primary reads
    if (oldLen == 0 || !decode(oldText, oldLen, probe)) {
        oldLen = RunVo2::SafeFile::read(mKernel.fs, path, true, oldText, kMaxBytes);
    }

    const size_t len = append(oldLen > 0 ? oldText : nullptr, oldLen, "HybridXRun", e, newText, kMaxBytes);
    if (len == 0 || !mKernel.fs.mkdir(HybridXLink::kSharedDir) || !RunVo2::SafeFile::write(mKernel.fs, path, newText, len)) {
        LOG_WARNING("Could not save the activity summary for Streak\n");
    }
}

void Service::saveVo2Files()
{
    char buf[RunVo2::Vo2History::kMaxJsonBytes];
    const size_t len = mVo2History.toJson(buf, sizeof(buf));
    if (len == 0 || !RunVo2::SafeFile::write(mKernel.fs, kVo2File, buf, len)) {
        LOG_ERROR("Could not save vo2.json\n");
    }
    writeSharedVo2();
}

namespace
{

/// A source's three files: Trail's or X Training's (Vo2WindowFile.hpp).
const char* const* sharedPaths(RunVo2::RunSource src)
{
    return src == RunVo2::RunSource::Training ? RunVo2::kTrainingWindowFilePaths : RunVo2::kWindowFilePaths;
}

const char* sourceName(RunVo2::RunSource src)
{
    return src == RunVo2::RunSource::Training ? "X Training" : "Trail";
}

/// One of a source's files: the primary, else its backup, whichever has a header
/// that reads. Returns the length, or 0.
size_t readSharedSlot(SDK::Interface::IFileSystem& fs, RunVo2::RunSource src, uint8_t slot, char* buf, size_t cap,
                      RunVo2::WindowFileInfo& info)
{
    for (int backup = 0; backup < 2; ++backup) {
        const size_t len = RunVo2::SafeFile::read(fs, sharedPaths(src)[slot], backup != 0, buf, cap);
        if (len > 0) {
            RunVo2::WindowFileReader reader(buf, len);
            if (reader.open(info)) {
                return len;
            }
        }
    }
    info = RunVo2::WindowFileInfo{};
    return 0;
}

}  // namespace

void Service::ingestSharedRuns(RunVo2::RunSource src)
{
    // Each run the source left (newest three) above the history's mark for that source,
    // oldest first: its windows are judged by this app's rules and profile, exactly as a
    // run recorded here, and the run joins the history in time order. Trail's (L2) and
    // X Training's (its TP4) the same way, each from its own files behind its own mark.
    // Once, at start: the apps never run together. A temporary 8 KB buffer, not a stack
    // array (10 KB stack).
    const char* const name = sourceName(src);
    std::unique_ptr<char[]> buf(new (std::nothrow) char[RunVo2::kWindowFileBytes]);
    if (!buf) {
        LOG_WARNING("No memory to read %s's runs\n", name);
        return;
    }

    uint32_t ids[RunVo2::kWindowFileSlots] = {};
    for (uint8_t i = 0; i < RunVo2::kWindowFileSlots; ++i) {
        RunVo2::WindowFileInfo info;
        if (readSharedSlot(mKernel.fs, src, i, buf.get(), RunVo2::kWindowFileBytes, info) > 0) {
            ids[i] = info.runId;
        }
    }

    const std::time_t now = std::time(nullptr);
    bool changed = false;
    for (uint8_t step = 0; step < RunVo2::kWindowFileSlots; ++step) {
        const int slot = RunVo2::nextWindowFileSlot(ids, RunVo2::kWindowFileSlots, mVo2History.markUtc(src));
        if (slot < 0) {
            break;
        }
        ids[slot] = 0;

        // Without a profile there is nothing to score against: leave the run
        // for another day (the mark is not moved).
        if (RunVo2::resolveProfile(mVo2Input, now).status != RunVo2::ProfileStatus::Ok) {
            LOG_INFO("%s run waiting: no VO2 profile yet\n", name);
            break;
        }

        RunVo2::WindowFileInfo info;
        const size_t len = readSharedSlot(mKernel.fs, src, static_cast<uint8_t>(slot), buf.get(),
                                          RunVo2::kWindowFileBytes, info);
        if (len == 0) {
            continue;
        }
        const RunVo2::IngestStatus st =
            RunVo2::judgeWindowFile(buf.get(), len, mVo2History.markUtc(src), mVo2Run, info);
        if (st == RunVo2::IngestStatus::NotAFile || st == RunVo2::IngestStatus::AlreadyCounted) {
            continue;
        }
        mVo2History.setMarkUtc(src, info.runId);   // counted, or corrupt and never retried
        changed = true;
        if (st == RunVo2::IngestStatus::Corrupt) {
            LOG_WARNING("%s run %lu: a window is out of range, run skipped\n", name,
                        static_cast<unsigned long>(info.runId));
            continue;
        }

        mVo2History.addRunMax(mVo2Run.sustainedMaxHr());
        mVo2Input.autoMaxHr = mVo2History.autoMaxHr();
        const RunVo2::Profile   profile = RunVo2::resolveProfile(mVo2Input, now);
        const RunVo2::RunResult result  = mVo2Run.estimate(profile);
        const RunVo2::WindowCounts& c   = mVo2Run.counts();
        LOG_INFO("%s run %lu: %u windows, %u kept, %u unsteady, %u grade; status %u, %u (x10)\n",
                 name, static_cast<unsigned long>(info.runId), info.count, c.accepted, c.unsteady, c.grade,
                 static_cast<unsigned>(result.status), result.vo2x10);
        if (result.status == RunVo2::RunStatus::Ok) {
            uint32_t before[RunVo2::Config::kHistoryRuns];
            const uint8_t n = historyUtcs(before);
            mVo2History.addSorted(RunVo2::RunRecord{info.runId, result.vo2x10, result.windowsUsed,
                                                    static_cast<uint8_t>(src)});
            writeRunFile(info.runId, buf.get(), len);   // the source's file as it is, for re-scoring
            pruneRunFiles(before, n);
        }
    }
    mVo2Run.reset();

    if (changed) {
        mVo2Input.autoMaxHr = mVo2History.autoMaxHr();
        saveVo2Files();
    }
}

void Service::sendVo2Info()
{
    fillVo2Page();
    sendGui<CustomMessage::Vo2Upd>(mVo2Info);
}

void Service::fillVo2Page()
{
    CustomMessage::Vo2Info& v = mVo2Info;
    v.rollingX10 = mVo2History.rollingX10();
    v.beforeX10  = mVo2History.rollingX10Before();
    v.runs       = mVo2History.size();

    // The last runs, newest first, by local date.
    v.rowCount = 0;
    for (uint8_t i = mVo2History.size(); i > 0 && v.rowCount < CustomMessage::Vo2Info::kMaxRows; --i) {
        const RunVo2::RunRecord& r  = mVo2History.at(static_cast<uint8_t>(i - 1));
        const std::tm            tm = mTimeTracker.getLocalTime(static_cast<std::time_t>(r.utc));
        CustomMessage::Vo2Info::Row& row = v.rows[v.rowCount++];
        row.day    = static_cast<uint8_t>(tm.tm_mday);
        row.month  = static_cast<uint8_t>(tm.tm_mon + 1);
        row.vo2x10 = r.vo2x10;
    }

    const RunVo2::Profile now = RunVo2::resolveProfile(mVo2Input, mTimeTracker.getExpectedUTC());
    v.nowStatus     = static_cast<uint8_t>(now.status);
    v.nowAge        = now.ageYears;
    v.nowMaxHr      = now.maxHr;
    v.nowMaxSource  = static_cast<uint8_t>(now.maxSource);
    v.nowRestHr     = now.restHr;
    v.nowRestSource = static_cast<uint8_t>(now.restSource);

    v.birthYear  = mVo2Input.birthYear;
    v.birthMonth = mVo2Input.birthMonth;
    v.setMaxHr   = mVo2Input.enteredMaxHr;
    v.setRestHr  = mVo2Input.enteredRestHr;
    v.tuningLog  = mVo2TuningLog;
}

void Service::handleEvent(const CustomMessage::Vo2ProfileSave& event)
{
    mVo2Input.birthYear     = event.birthYear;
    mVo2Input.birthMonth    = event.birthMonth;
    mVo2Input.enteredMaxHr  = event.maxHr;
    mVo2Input.enteredRestHr = event.restHr;
    mVo2TuningLog           = event.tuningLog;
    LOG_INFO("VO2 profile set on the watch: born %u/%u, max HR %u, resting HR %u, tuning log %u\n",
             event.birthMonth, event.birthYear, event.maxHr, event.restHr, event.tuningLog);

    // Written back to the file the phone writes (setInt clamps to the field's
    // range), so the two agree; last writer wins, as in HybridX Race.
    if (mConfig) {
        mConfig->setInt(RunConfig::kBirthYear, event.birthYear);
        mConfig->setInt(RunConfig::kBirthMonth, event.birthMonth);
        mConfig->setInt(RunConfig::kMaxHr, event.maxHr);
        mConfig->setInt(RunConfig::kRestingHr, event.restHr);
        mConfig->setBool(RunConfig::kTuningLog, event.tuningLog);
        if (!mConfig->save()) {
            LOG_WARNING("Could not save app_config.json\n");
        }
    }
    // New numbers: the kept runs are scored with them (only between runs; this screen is not
    // reachable during one).
    if (mTrackState == Track::State::INACTIVE) {
        rescoreIfNeeded();
        mVo2Info.rollingX10 = mVo2History.rollingX10();
        mVo2Info.runs       = mVo2History.size();
    }
    sendVo2Info();
}

// -- HybridX Run: re-scoring the kept runs (docs/NOTES.md "VO2max switched on") -------------

uint8_t Service::historyUtcs(uint32_t* out) const
{
    const uint8_t n = mVo2History.size();
    for (uint8_t i = 0; i < n; ++i) {
        out[i] = mVo2History.at(i).utc;
    }
    return n;
}

void Service::writeRunFile(uint32_t utc, const char* text, size_t len)
{
    char path[32];
    if (text == nullptr || len == 0 || RunVo2::runFilePath(path, sizeof(path), utc) == 0) {
        LOG_WARNING("Run %lu: its windows were not kept\n", static_cast<unsigned long>(utc));
        return;
    }
    if (!mKernel.fs.mkdir("Runs") || !RunVo2::SafeFile::write(mKernel.fs, path, text, len)) {
        LOG_WARNING("Could not save %s\n", path);
    }
}

void Service::pruneRunFiles(const uint32_t* before, uint8_t count)
{
    for (uint8_t i = 0; i < count; ++i) {
        bool kept = false;
        for (uint8_t k = 0; k < mVo2History.size() && !kept; ++k) {
            kept = mVo2History.at(k).utc == before[i];
        }
        if (!kept) {
            char path[32];
            if (RunVo2::runFilePath(path, sizeof(path), before[i]) > 0) {
                mKernel.fs.remove(path);   // absent for a run from before re-scoring: no matter
                char bak[40];
                std::snprintf(bak, sizeof(bak), "%s.bak", path);
                mKernel.fs.remove(bak);
            }
        }
    }
}

void Service::rescoreIfNeeded()
{
    const uint32_t key = RunVo2::profileKey(mVo2Input);
    if (key == mVo2History.profileKey()) {
        return;
    }
    const RunVo2::Profile profile = RunVo2::resolveProfile(mVo2Input, std::time(nullptr));
    if (profile.status != RunVo2::ProfileStatus::Ok) {
        LOG_INFO("Re-score waiting: no VO2 profile yet\n");
        return;   // the key is not moved: scored once there is a profile
    }
    std::unique_ptr<char[]> buf(new (std::nothrow) char[RunVo2::kWindowFileBytes]);
    if (!buf) {
        LOG_WARNING("No memory to re-score the runs\n");
        return;
    }

    uint8_t scored = 0, dropped = 0, kept = 0;
    // Newest first, so removing a run does not move the ones still to do.
    for (int i = static_cast<int>(mVo2History.size()) - 1; i >= 0; --i) {
        const RunVo2::RunRecord r = mVo2History.at(static_cast<uint8_t>(i));
        char path[32];
        size_t len = 0;
        if (RunVo2::runFilePath(path, sizeof(path), r.utc) > 0) {
            len = RunVo2::SafeFile::read(mKernel.fs, path, false, buf.get(), RunVo2::kWindowFileBytes);
            if (len == 0) {
                len = RunVo2::SafeFile::read(mKernel.fs, path, true, buf.get(), RunVo2::kWindowFileBytes);
            }
        }
        // Trail's and X Training's files hold only the minutes they kept (judgeWindowFile's keptOnly).
        const bool trail = r.source != static_cast<uint8_t>(RunVo2::RunSource::Run);
        uint16_t vo2 = 0, win = 0;
        switch (RunVo2::rescoreRun(buf.get(), len, trail, profile, mVo2Run, vo2, win)) {
            case RunVo2::RescoreOutcome::Scored:
                LOG_INFO("Re-score run %lu: %u -> %u (x10), %u windows\n", static_cast<unsigned long>(r.utc),
                         r.vo2x10, vo2, win);
                mVo2History.setRun(static_cast<uint8_t>(i), vo2, win);
                ++scored;
                break;
            case RunVo2::RescoreOutcome::NoFigure:
                LOG_INFO("Re-score run %lu: no figure now, removed\n", static_cast<unsigned long>(r.utc));
                mVo2History.removeAt(static_cast<uint8_t>(i));
                mKernel.fs.remove(path);
                ++dropped;
                break;
            case RunVo2::RescoreOutcome::NoFile:
                ++kept;   // saved before re-scoring: its figure stays
                break;
        }
    }
    mVo2History.recomputeShown();   // the trend, under today's rules (the 42-day limit)
    mVo2History.setProfileKey(key);
    LOG_INFO("Re-scored: %u runs, %u removed, %u kept as they were (no windows); shown %u (x10)\n",
             scored, dropped, kept, mVo2History.rollingX10());
    saveVo2Files();
}

void Service::openVo2Log(std::time_t startUtc)
{
    closeVo2Log(false);
    if (!mVo2TuningLog) {
        return;
    }
    // Named as the run's activity file is (local time), so the two pair up.
    const std::tm t = mTimeTracker.getLocalTime(startUtc);
    char path[48];
    std::snprintf(path, sizeof(path), "Logs/vo2_%04d%02d%02dT%02d%02d%02d.csv",
                  t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec);
    if (!mKernel.fs.mkdir("Logs")) {
        LOG_WARNING("Could not create Logs/\n");
    }
    mVo2LogFile = mKernel.fs.file(path);
    if (!mVo2LogFile || !mVo2LogFile->open(true, true)) {
        LOG_WARNING("Could not open the tuning log %s\n", path);
        mVo2LogFile.reset();
        return;
    }
    LOG_INFO("Tuning log: %s\n", path);
    const RunVo2::Profile p = RunVo2::resolveProfile(mVo2Input, startUtc);
    writeVo2Log(RunVo2::Log::contextLine(startUtc, p, mVo2LogLine, sizeof(mVo2LogLine)));
    writeVo2Log(RunVo2::Log::headerLine(mVo2LogLine, sizeof(mVo2LogLine)));
}

void Service::writeVo2Log(size_t len)
{
    if (!mVo2LogFile || len == 0) {
        return;
    }
    size_t written = 0;
    if (!mVo2LogFile->write(mVo2LogLine, len, written) || written != len || !mVo2LogFile->flush()) {
        // A full or failing disk must not touch the run: stop logging it.
        LOG_WARNING("Tuning log write failed; logging stopped for this run\n");
        closeVo2Log(false);
    }
}

void Service::closeVo2Log(bool remove)
{
    if (!mVo2LogFile) {
        return;
    }
    if (mVo2LogFile->isOpen()) {
        mVo2LogFile->close();
    }
    if (remove) {
        mVo2LogFile->remove();
    }
    mVo2LogFile.reset();
}


// -- Resume later (docs/NOTES.md, "Resume later") ------------------------------------------------
//
// A paused plain run can be parked: its journal (what fed the run: every sensor sample, tick, pause,
// resume and lap, with the watch's clock) is kept, and its .fit is removed unfinished, so nothing is
// registered. When the app opens, the journal is replayed through the same code, a slice at a time,
// and the run comes back paused. The .fit is written again as it replays and finished at Save & End.

void Service::journal(RunVo2::Journal::Type type, std::time_t utc, float f0, float f1, float f2,
                      uint8_t b0, uint8_t b1, uint8_t b2)
{
    // A replay rewrites its own records, as it reads them (replaySlice).
    if (mReplaying || mTrackState == Track::State::INACTIVE || !mJournal.active()) {
        return;
    }
    RunVo2::Journal::Event e;
    e.type = type;
    e.ms   = mKernel.sys.getTimeMs();
    e.utc  = static_cast<uint32_t>(utc);
    e.f[0] = f0;
    e.f[1] = f1;
    e.f[2] = f2;
    e.b[0] = b0;
    e.b[1] = b1;
    e.b[2] = b2;
    mJournal.add(e);
}

void Service::parkTrack()
{
    using Code = CustomMessage::ParkResult::Code;
    Code why = Code::Ok;
    if (mReplaying || mTrackState != Track::State::PAUSED) {
        why = Code::NotPaused;
    } else if (mIntervalsMode || mWorkoutMode || mAwaitingDistance) {
        why = Code::NotPlain;
    } else if (!mJournal.active() || mJournal.failed()) {
        why = Code::NoJournal;
    } else if (!mJournal.park(static_cast<uint32_t>(mTimeCounter.getCurrent()))) {
        why = Code::NoJournal;
    }
    if (why != Code::Ok) {
        LOG_WARNING("Resume later refused (%u)\n", static_cast<unsigned>(why));
        SDK::send_msg<CustomMessage::ParkResult>(mKernel, why);
        return;
    }

    // Parked: the run lives in the journal. The half-written .fit must never be registered, so it is
    // removed (as a discarded run's is), and the calibrator is not finalised: the replay learns the
    // same samples again.
    mActivityWriter.discard();
    closeVo2Log(true);
    mTrackState  = Track::State::INACTIVE;
    mWorkoutMode = false;
    mRunStats.reset();
    mParked = false;   // nothing to answer in this life of the app; the next opening asks
    LOG_INFO("Run parked. UTC: %u\n", static_cast<uint32_t>(mTimeCounter.getCurrent()));
    disconnect();
    SDK::send_msg<CustomMessage::ParkResult>(mKernel, Code::Ok);
}

void Service::checkParked()
{
    mParked = mJournal.parked(mParkedHeader);
    if (mParked) {
        LOG_INFO("A parked run is waiting (started %u, parked %u)\n",
                 static_cast<unsigned>(mParkedHeader.startUtc), static_cast<unsigned>(mParkedHeader.parkedUtc));
    }
}

void Service::sendParkedInfo()
{
    const std::time_t now = mTimeTracker.getExpectedUTC();
    auto msg = SDK::make_msg<CustomMessage::ParkedRunInfo>(mKernel);
    if (!msg) {
        return;
    }
    const uint32_t parked = mParkedHeader.parkedUtc;
    msg->agoMin = static_cast<uint32_t>(now) > parked ? (static_cast<uint32_t>(now) - parked) / 60u : 0u;
    msg.send();
}

void Service::handleEvent(const CustomMessage::ParkedRunAnswer& event)
{
    if (!mParked || mReplaying || mTrackState != Track::State::INACTIVE) {
        return;
    }
    if (!event.resume) {
        mJournal.end();   // Discard: the run goes, and no file was ever made
        mParked = false;
        LOG_INFO("The parked run was discarded\n");
        return;
    }
    beginReplay();
}

void Service::beginReplay()
{
    using Code = CustomMessage::ParkResult::Code;
    mTimeTracker.init();

    RunVo2::Journal::Header h;
    if (!mJournal.beginReplay(h)) {
        LOG_ERROR("The parked run's journal cannot be read: it is dropped\n");
        mJournal.end();
        mParked = false;
        SDK::send_msg<CustomMessage::ParkResult>(mKernel, Code::NoJournal);
        return;
    }

    mReplaying    = true;
    mReplayMs     = 0;
    mReplayDone   = 0;
    mTreadmill    = h.treadmill;
    mIntervalsMode    = false;
    mWorkoutRequested = CustomMessage::TrackStart::kNoWorkout;
    mHrSeen = mSpeedSeen = mGradeSeen = false;
    mDistOffset = 0.0f;
    mDistRebase = false;
    mDistFed    = 0.0f;
    // X Energy's figures from the first start, not from now (startTrack skips its read while replaying).
    mEnergy = {};
    mEnergy.energyStart = h.energyStart;
    mEnergy.readiness   = h.readiness;

    // The same start as the first time: the .fit gets the same name and starts at the same instant.
    startTrack(static_cast<std::time_t>(h.startUtc));
    LOG_INFO("Replaying the parked run\n");
}

void Service::replaySlice()
{
    // A few hundred records between messages: about a tenth of a second of work on the watch.
    constexpr uint32_t kRecordsPerSlice = 300;
    for (uint32_t i = 0; i < kRecordsPerSlice; ++i) {
        RunVo2::Journal::Event e;
        if (!mJournal.next(e)) {
            endReplay(true);
            return;
        }
        mJournal.rewrite(e);
        applyEvent(e);
        ++mReplayDone;
    }
}

void Service::applyEvent(const RunVo2::Journal::Event& e)
{
    using T = RunVo2::Journal::Type;
    mReplayMs = e.ms;
    switch (e.type) {
    case T::Tick:
        mTimeCounter.add(static_cast<std::time_t>(e.utc));
        processTrack();
        break;
    case T::Pause:
        pauseTrack(true);
        break;
    case T::Resume:
        pauseTrack(false);
        break;
    case T::Lap:
        saveLap(LapEnd{});
        break;
    case T::Loc:      applyLoc(e.b[0] != 0, e.f[0], e.f[1], e.f[2], e.utc); break;
    case T::Speed:    applySpeed(e.f[0], e.b[0] != 0, e.b[1] != 0); break;
    case T::Grade:    applyGrade(e.f[0], e.b[0] != 0); break;
    case T::Dist:     applyDist(e.f[0], e.utc); break;
    case T::Pressure: applyPressure(e.f[0], e.f[1]); break;
    case T::Hr:       applyHr(e.f[0], e.f[1], e.b[0], e.b[1], e.b[2]); break;
    case T::Cadence:  applyCadence(e.f[0], e.b[0] != 0); break;
    case T::Battery:  applyBattery(e.f[0]); break;
    case T::BatteryV: applyBatteryVoltage(e.f[0]); break;
    }
}

void Service::endReplay(bool completed)
{
    const uint32_t records = mReplayDone;
    mReplaying = false;

    if (!completed) {
        // The app is closing: the parked run stays parked, and what the replay made is thrown away.
        mJournal.abortReplay();
        mActivityWriter.discard();
        closeVo2Log(true);
        mTrackState  = Track::State::INACTIVE;
        mWorkoutMode = false;
        mRunStats.reset();
        LOG_INFO("Replay stopped after %u records; the run stays parked\n", static_cast<unsigned>(records));
        return;
    }

    if (!mJournal.finishReplay()) {
        // The run goes on, but cannot be parked again.
        LOG_WARNING("The journal cannot be carried on: this run cannot be parked again\n");
    }
    mParked = false;

    // A run parked while paused comes back paused; a journal that ends otherwise (it was cut short) is
    // paused now, so it never runs on by itself.
    if (mTrackState == Track::State::ACTIVE) {
        pauseTrack(true);
    }
    // The odometer may have started again: the first live sample sets the offset (see applyDist).
    mDistRebase = true;
    mJournalFlushUtc = mTimeTracker.getExpectedUTC();
    LOG_INFO("Replayed %u records; the run is back, paused\n", static_cast<unsigned>(records));

    sendGui<CustomMessage::TrackStateUpd>(mTrackState);
    sendGui<CustomMessage::TrackDataUpd>(mTrackData);
    buildPartialSummary();
    sendGui<CustomMessage::Summary>(&mSummary);
    sendRunStats();
    sendVo2Info();
}
