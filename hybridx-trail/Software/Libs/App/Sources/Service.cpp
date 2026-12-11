
#include "Service.hpp"

#include <ctime>
#include <cmath>
#include <memory>
#include <cstdio>
#include <cstring>
#include <new>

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
#include "SDK/SensorLayer/DataParsers/SensorDataParserMagneticField.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserAccelerometer.hpp"

#include "SDK/Calibration/StrideMath.hpp"

#include "SafeFile.hpp"   // HybridX Trail: a copy of Run's (Vo2Link)
#include "ActivityLink.hpp" // HybridX Trail: a copy of hybridx-link's (Link)
#include "StreakNow.hpp"
#include "TrainingLoad.hpp"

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
// HybridX Trail: a latched HR, GPS speed or grade reading counts for the VO2
// windows only while it is this recent (each reports about once a second), and a
// window must have this many good seconds to be written for Run (Run judges
// them again with its own 55).
static constexpr uint32_t kVo2FreshMs      = 2500;
static constexpr uint16_t kVo2MinGoodSec   = 40;
static const char* const  kVo2SharedDir    = "../SharedData/HybridX";

/// FAT names compare without case.
static bool sameNameIgnoringCase(const char* a, const char* b)
{
    for (;; ++a, ++b) {
        const char ca = (*a >= 'A' && *a <= 'Z') ? static_cast<char>(*a + 32) : *a;
        const char cb = (*b >= 'A' && *b <= 'Z') ? static_cast<char>(*b + 32) : *b;
        if (ca != cb) {
            return false;
        }
        if (ca == '\0') {
            return true;
        }
    }
}

static float speedFromTotals(float distanceM, float activeTimeS)
{
    return (activeTimeS > 0.0f) ? (distanceM / activeTimeS) : 0.0f;
}

/// HybridX Trail's route library and navigation: 26 KB, so in static storage
/// rather than in the Service object, which sits on the 10 KB service stack.
alignas(Trail::Navigator) uint8_t sNavigatorStorage[sizeof(Trail::Navigator)];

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
        , mSensorMag(SDK::Sensor::Type::MAGNETIC_FIELD, skCompassPeriod, skCompassLatency)
        , mSensorAccel(SDK::Sensor::Type::ACCELEROMETER, skCompassPeriod, skCompassLatency)
        , mTimeTracker(kernel.sys)
        , mAltitudeFilter(0.8f)
        , mAltitudeCounter()
        , mBatterySoc(kernel.sys)
        , mBatteryVoltage(kernel.sys)
        , mWristTiltDetector()
        , mCalibrator(mKernel.fs)
        , mNav(*new (sNavigatorStorage) Trail::Navigator(kernel.fs))

{
    mTimeCounter.init();
    mDistanceCounter.init();
    mSpeedCounter.init(0.5f, 300.0f);
    mSpeedSmoother.init(0.5f, 300.0f);  // same valid range as the raw counter
    mVo2Speed.init(0.5f, 300.0f);       // the same range, for the VO2 feed
    mHrCounter.init(20.0f, 300.0f);
    mAltitudeCounter.init(2.0f);

    WristTiltDetector::Config config{};
    config.sampleRateHz = skFusionSampleRateHz;
    mWristTiltDetector.setConfig(config);

    mWristTiltDetector.setListener(this);
}

Service::~Service()
{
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

    // HybridX Trail: the routes copied into Routes/, and the one chosen last time.
    findAppFolder();
    mNav.scan();
    if (mNav.restoreSelection()) {
        LOG_INFO("Route: %s\n", mNav.current().name);
    }

    // Recover any activity a previous boot left unfinished (power loss /
    // crash mid-recording), before any new track can start.
    if (mActivityWriter.recoverInterrupted()) {
        LOG_INFO("Recovered an interrupted activity\n");
        notifyNewActivity();
    }

    SDK::Timer guiInitTimeout(TIMER_SECONDS(5));
    guiInitTimeout.start();

    bool firstFix = false;

    std::time_t processedUtc = 0;

    while (true) {
        SDK::MessageBase *msg;
        if (mKernel.comm.getMessage(msg, 500)) {
            // Command handling
            switch (msg->getType()) {

                // Kernel messages
                case SDK::MessageType::COMMAND_APP_STOP:
                    LOG_INFO("Force exit from the application\n");
                    disconnect();   // Cleanup resources
                    if (mTrackState != Track::State::INACTIVE) {
                        stopTrack(false);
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

                case CustomMessage::TRACK_START:  {
                    LOG_DEBUG("TRACK_START\n");
                    handleEvent(*static_cast<CustomMessage::TrackStart*>(msg));
                } break;

                case CustomMessage::TRACK_STOP:  {
                    LOG_DEBUG("TRACK_STOP\n");
                    handleEvent(*static_cast<CustomMessage::TrackStop*>(msg));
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

                case CustomMessage::ROUTE_SELECT:  {
                    LOG_DEBUG("ROUTE_SELECT\n");
                    handleEvent(*static_cast<CustomMessage::RouteSelect*>(msg));
                } break;

                case CustomMessage::ROUTE_RESCAN:  {
                    LOG_DEBUG("ROUTE_RESCAN\n");
                    handleEvent(*static_cast<CustomMessage::RouteRescan*>(msg));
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
                    SDK::send_msg<CustomMessage::AccessoryStatusUpd>(mKernel, evt->state, evt->name);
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
                SDK::send_msg<CustomMessage::Time>(mKernel, tmNow);

                SDK::send_msg<CustomMessage::Battery>(mKernel, static_cast<uint8_t>(mBatterySoc.get()));

                // Update GPS fix
                if (mPreviousGpsFixState != mGps.fix) {
                    mPreviousGpsFixState = mGps.fix;

                    if (!firstFix) {
                        notifyFirstFix();
                        firstFix = true;
                    }
                    SDK::send_msg<CustomMessage::GpsFix>(mKernel, mGps.fix);
                }

                if (mTrackState != Track::State::INACTIVE) {
                    mTimeCounter.add(utc);
                    processTrack();
                }

                processNav();
            }
        } else {
            // Just wait some time to see if GUI starts
            if (guiInitTimeout.expired()) {
                LOG_INFO("No activities, exiting service\n");
                return; // Exit app
            }
        }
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
    if (!mSensorBatteryLevel.isConnected())   { mSensorBatteryLevel.connect(); }
    if (!mSensorBatteryMetrics.isConnected()) { mSensorBatteryMetrics.connect(); }
    if (!mSensorGpsSpeed.isConnected())       { mSensorGpsSpeed.connect(); }
    if (!mSensorGpsDistance.isConnected())    { mSensorGpsDistance.connect(); }
    if (!mSensorPressure.isConnected())       { mSensorPressure.connect(); }
    if (!mSensorHr.isConnected())             { mSensorHr.connect(); }
    if (!mSensorFusion.isConnected())         { mSensorFusion.connect(); }
    if (!mSensorRunningCadence.isConnected()) { mSensorRunningCadence.connect(); }
    if (!mSensorGrade.isConnected())          { mSensorGrade.connect(); }
    // HybridX Trail: the compass turns the map where GPS cannot (standing at a
    // junction). Only with a route: it is the navigation's, and costs battery.
    if (mNav.loaded()) {
        if (!mSensorAccel.isConnected())      { mSensorAccel.connect(); }
        if (!mSensorMag.isConnected())        { mSensorMag.connect(); }
    }

    mIsSensorsConnected = true;
}

void Service::disconnect()
{
    if (mIsSensorsConnected) {
        LOG_DEBUG("Disconnect from sensors...\n");

        mSensorMag.disconnect();
        mSensorAccel.disconnect();
        mHaveAccel    = false;
        mCompassValid = false;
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


void Service::handleSensorsData(uint16_t handle, SDK::Sensor::DataBatch& data)
{
    if (mSensorGpsLocation.matchesDriver(handle)) {
        SDK::SensorDataParser::GpsLocation parser(data[0]);
        if (parser.isDataValid()) {
            mGps.timestamp = parser.getTimestamp();
            mGps.fix = parser.isCoordinatesValid();

            if (mGps.fix) { // Do not change position if no fix
                parser.getCoordinates(mGps.latitude, mGps.longitude, mGps.altitude);
                mGpsPrecisionM = parser.getPrecision();
                mGpsPosFresh   = true;   // consumed by the VO2 speed filter each tick
            }
            LOG_DEBUG("Location: fix %u, lat %f, lon %f\n", mGps.fix, mGps.latitude, mGps.longitude);
        }
    } else if (mSensorGpsSpeed.matchesDriver(handle)) {
        SDK::SensorDataParser::GpsSpeed parser(data[0]);
        if (parser.isDataValid()) {
            mGpsSpeedMs       = parser.getSpeed();  // raw instantaneous speed
            mGpsSpeedValid    = parser.isSpeedValid();
            mGpsDeadReckoning = parser.isDeadReckoning();
            mGpsSpeedFresh    = true;   // consumed by the pace smoother each tick
            mVo2SpeedLastMs   = mKernel.sys.getTimeMs();   // for the VO2 windows
            mVo2SpeedSeen     = true;
            // Only feed a current (valid-fix) speed into the aggregated metrics
            // so acquisition / fix-loss / dead-reckoning readings don't inflate
            // the max-speed statistics.
            if (mGpsSpeedValid) {
                mSpeedCounter.add(mGpsSpeedMs);
            }
            LOG_DEBUG("Speed:    %.2f m/s (valid %u, dr %u)\n",
                      mGpsSpeedMs, mGpsSpeedValid, mGpsDeadReckoning);
        }
    } else if (mSensorAccel.matchesDriver(handle)) {
        for (uint16_t i = 0; i < data.size(); ++i) {
            SDK::SensorDataParser::Accelerometer p(data[i]);
            if (p.isDataValid()) {
                mHaveAccel = true;
                mAccel[0]  = p.getX();
                mAccel[1]  = p.getY();
                mAccel[2]  = p.getZ();
            }
        }
    } else if (mSensorMag.matchesDriver(handle)) {
        // The bearing of 12 o'clock, levelled with the latest gravity reading
        // (at most a batch old), magnetic north: HeadingFusion learns the rest.
        for (uint16_t i = 0; i < data.size(); ++i) {
            SDK::SensorDataParser::MagneticField p(data[i]);
            float deg = 0.0f;
            if (p.isDataValid() && p.isCalibrated() && mHaveAccel &&
                p.getAzimuthDegTilted(mAccel[0], mAccel[1], mAccel[2], deg)) {
                mCompassValid = true;
                mCompassDeg   = deg;
                mCompassAtMs  = mKernel.sys.getTimeMs();
            }
        }
    } else if (mSensorGrade.matchesDriver(handle)) {
        SDK::SensorDataParser::Grade parser(data[0]);
        if (parser.isDataValid()) {
            mGradeData.gradePct   = parser.getGradePct();
            mGradeData.gradeValid = parser.isGradeValid();
            mVo2GradeLastMs       = mKernel.sys.getTimeMs();   // for the VO2 windows
            mVo2GradeSeen         = true;
            LOG_DEBUG("Grade:    %.2f %% (valid %u)\n",
                      mGradeData.gradePct, mGradeData.gradeValid);
        }
    } else if (mSensorGpsDistance.matchesDriver(handle)) {
        SDK::SensorDataParser::GpsDistance parser(data[0]);
        if (parser.isDataValid()) {
            mDistanceCounter.add(parser.getDistance());
            LOG_DEBUG("Distance: %.2f m\n", parser.getDistance());
        }
    } else if (mSensorPressure.matchesDriver(handle)) {
        SDK::SensorDataParser::Pressure parser(data[0]);
        if (parser.isDataValid()) {
            if (!mAltitudeCounter.isValid()) {
                mSeaLevelPressure = parser.getP0();
            }
            float altitude = parser.getAltitude(parser.getPressure(), mSeaLevelPressure);
            float filtered = mAltitudeFilter.execute(altitude);
            mAltitudeCounter.add(filtered);

            LOG_DEBUG("Altitude %.2f (Filtered %.2f) (P0 %f, Pa %f)\n", altitude, filtered, mSeaLevelPressure, parser.getPressure());
        }
    } else if (mSensorHr.matchesDriver(handle)) {
        SDK::SensorDataParser::HeartRateEx parser(data[0]);
        if (parser.isDataValid()) {
            mHrCounter.add(parser.getBpm());           // arbitrated (kernel's choice)
            mTrackData.hrTrustLevel = parser.getTrustLevel();
            mVo2HrLastMs  = mKernel.sys.getTimeMs();   // for the VO2 windows
            mVo2HrSeen    = true;
            mHrSource     = static_cast<uint8_t>(parser.getSource());
            mHrOpticalBpm = static_cast<uint8_t>(parser.getOpticalBpm());
            mHrExternalBpm= static_cast<uint8_t>(parser.getExternalBpm());
            LOG_DEBUG("HR %.1f trust %.1f src %u (opt %u ext %u)\n",
                      parser.getBpm(), parser.getTrustLevel(), mHrSource,
                      mHrOpticalBpm, mHrExternalBpm);
        }
    } else if (mSensorBatteryLevel.matchesDriver(handle)) {
        SDK::SensorDataParser::BatteryLevel parser(data[0]);
        if (parser.isDataValid()) {
            mBatterySoc.set(parser.getCharge());
            LOG_DEBUG("Battery %.1f %%\n", mBatterySoc.get());
        }
    } else if (mSensorBatteryMetrics.matchesDriver(handle)) {
        SDK::SensorDataParser::BatteryMetrics parser(data[0]);
        if (parser.isDataValid()) {
            mBatteryVoltage.set(parser.getVoltage());
            LOG_DEBUG("Battery voltage %.1f V\n", mBatteryVoltage.get());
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
            mRunningCadence.cadenceSpm   = parser.getCadenceSpm();
            mRunningCadence.cadenceValid = parser.isCadenceValid();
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

    sendInitialInfoToGui();
}

void Service::onStopGUI()
{
    mGuiStarted = false;

    requestAccessoryRelease();
    mSensorWristMotion.disconnect();
}

void Service::handleEvent(const CustomMessage::TrackStart& event)
{
    // We can synchronize the time because we haven't started the track yet,
    // and the GPS could have already updated the current time.
    mTimeTracker.init();

    mIntervalsMode = event.intervalsMode;

    startTrack(mTimeTracker.getExpectedUTC());
}

void Service::handleEvent(const CustomMessage::TrackStop& event)
{
    stopTrack(event.discard);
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
    saveLap();
    SDK::send_msg<CustomMessage::LapEnded>(mKernel, mTrackData.lapNum);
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
    auto bl = SDK::make_msg<SDK::Message::RequestBacklightSet>(mKernel);
    if (bl) {
        bl->brightness       = 100;
        bl->autoOffTimeoutMs = timeoutMs;
        bl.send();
    }
}

void Service::playBuzzerPattern(uint16_t beepMs, uint8_t count, uint16_t silenceMs)
{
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
            msg->notes[n].volume = 100;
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

void Service::playVibroPattern(SDK::Message::RequestVibroPlay::Effect effect, uint8_t count, uint16_t silenceMs)
{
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

    fitRecord.set(ActivityWriter::RecordData::Field::SPEED, mSpeedCounter.isValid());
    fitRecord.speed        = mSpeedCounter.getCurrent();

    fitRecord.set(ActivityWriter::RecordData::Field::ALTITUDE, mAltitudeCounter.isValid());
    fitRecord.altitude     = mAltitudeCounter.getCurrent();

    bool hasHeartRate = (mHrCounter.getCurrent() > 20 && mTrackData.hrTrustLevel >= 1 && mTrackData.hrTrustLevel <= 3);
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

    fitRecord.set(ActivityWriter::RecordData::Field::CADENCE, mRunningCadence.cadenceValid);
    fitRecord.cadenceSpm = mRunningCadence.cadenceSpm;

    // Implied step length is derived SDK-side from GPS speed + cadence (the
    // kernel no longer emits it). Gated to 0.15-2.50 m, preserving the prior
    // record.step_length values.
    const SDK::Calibration::StrideMath::StepLength stepLen =
        SDK::Calibration::StrideMath::impliedStepLengthM(
            mGpsSpeedMs, mGpsSpeedValid && !mGpsDeadReckoning,
            mRunningCadence.cadenceSpm, mRunningCadence.cadenceValid);
    fitRecord.set(ActivityWriter::RecordData::Field::STEP_LENGTH, stepLen.valid);
    fitRecord.stepLengthM = stepLen.meters;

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

    // HybridX Trail: kept for the run's training load (hybridx-link TrainingLoad.hpp).
    memcpy(mHrThresholds, hrThresholds, sizeof(mHrThresholds));
    SDK::send_msg<CustomMessage::SettingsUpd>(mKernel, mSettings, mIsImperial, mTimeFormat12h, hrThresholds, CustomMessage::kHrThresholdsCount);
    SDK::send_msg<CustomMessage::Summary>(mKernel, &mSummary);
    SDK::send_msg<CustomMessage::Battery>(mKernel, static_cast<uint8_t>(mBatterySoc.get()));

    // HybridX Trail
    sendRoutes();
    sendRoute();
    SDK::send_msg<CustomMessage::NavUpdate>(mKernel, mNav.status());
}

void Service::startTrack(std::time_t utc)
{
    // Reset data
    mTrackData = {};
    // X Energy's Energy and this morning's readiness as the run starts (none without a fresh file).
    HybridXLink::energyAtStart(readEnergy(), mEnergy);

    // HybridX Trail: a new activity starts from the beginning of the route.
    mNav.resetProgress();

    mTimeCounter.reset();
    mTimeCounter.add(utc);

    mDistanceCounter.reset();
    mSpeedCounter.reset();
    mSpeedSmoother.reset();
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

    // Outdoor stride calibrator: reset latched inputs and load the stored LUT
    // for this session.
    mGradeData = {};
    mStartUtc  = utc;   // the start the .fit is named from, for the activity link
    startVo2(utc);
    mGpsSpeedValid    = false;
    mGpsSpeedFresh    = false;
    mGpsDeadReckoning = false;
    mLastCalibUtc     = 0;
    mCalibrator.load();
    if (mSettings.calibTraceEn) {
        // Debug: per-tick CSV trace pulled over USB mass storage.
        mCalibrator.enableTrace("../SharedData/stride_trace.csv");
    }

    mSessionNotEmpty = false;
    mLapNotEmpty = false;

    mSummary = ActivitySummary{};
    mSummary.laps.reserve(10);

    // Intervals mode initialization
    mIntervalsCompleted = false;
    mTrackData.intervalsMode = mIntervalsMode;
    if (mIntervalsMode) {
        const Settings::Intervals& cfg = mSettings.intervals;
        mTrackData.intervals = Track::IntervalsData{};
        // totalRepeats is the literal number of RUN-REST cycles the user selected.
        // repeatsNum == 0 means 'Open' (unlimited): totalRepeats stays 0 and the GUI
        // shows just the current repeat with no total.
        mTrackData.intervals.totalRepeats = cfg.repeatsNum;

        if (cfg.warmUp) {
            startIntervalsPhase(Track::IntervalsPhase::WARM_UP);
        } else {
            mTrackData.intervals.repeat = 1;
            startIntervalsPhase(Track::IntervalsPhase::RUN);
        }
    }

    // Configure TrackMapBuilder
    mTrackMapBuilder.reset();
    SDK::TrackMapBuilder::GpsPoint startGpsPoint{ mGps.latitude, mGps.longitude };
    mTrackMapBuilder.setDistanceThreshold(startGpsPoint, skMapDistanceThreshold);

    // Determine lap split source. In intervals mode each phase (warm up / run /
    // rest / cool down) is recorded as its own lap, so the alert-based auto-lap
    // is disabled to avoid splitting a phase across multiple laps.
    mLapDivSource = mIntervalsMode ? LapDivSource::OFF : getLapDivSource();

    mWristTiltDetector.reset();

    connectSensors();

    ActivityWriter::AppInfo info{};
    info.timestamp = utc;
    info.appVersion = SDK::ParseVersion(BUILD_VERSION).u32;
    info.devID = DEV_ID;
    info.appID = APP_ID;
    mActivityWriter.start(info);

    if (mIntervalsMode) {
        emitIntervalsWorkout();
    }

    mTrackState = Track::State::ACTIVE;

    SDK::send_msg<CustomMessage::TrackStateUpd>(mKernel, mTrackState);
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
    if (mTrackState == Track::State::ACTIVE) {
        mSpeedSmoother.tick(mGpsSpeedMs, mGpsSpeedValid && mGpsSpeedFresh);
        // The VO2 windows use UNA's corrected speed, as Run's do (Run R6b): the
        // receiver's own reads 0.7-5.8% low, and the ACSM cost goes with speed.
        // A second filter beside the smoother, so Trail's pace readout is untouched.
        mVo2Speed.tick(mGpsSpeedMs, mGpsSpeedValid && mGpsSpeedFresh,
                       mGps.latitude, mGps.longitude, mGps.fix && mGpsPosFresh);
        mGpsSpeedFresh = false;
    }
    feedVo2();
    mGpsPosFresh = false;
    mTrackData.speed = mSpeedSmoother.getSpeed();

    mTrackData.avgSpeed    = speedFromTotals(mTrackData.distance, mTrackData.totalTime);
    mTrackData.maxSpeed    = mSpeedCounter.getMaximum();
    mTrackData.avgLapSpeed = speedFromTotals(mTrackData.lapDistance, mTrackData.lapTime);
    mTrackData.maxLapSpeed = mSpeedCounter.getLapMaximum();


    // Pace, s/m
    const float kMinSpeed = mSpeedCounter.getMinValid();
    mTrackData.pace = mSpeedSmoother.getPace();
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

    // Intervals state machine - only while actively running (not paused)
    if (mIntervalsMode && mTrackState == Track::State::ACTIVE) {
        processIntervals();
    }

    // Update GUI
    SDK::send_msg<CustomMessage::TrackDataUpd>(mKernel, mTrackData);


    if (mTrackState == Track::State::ACTIVE) {
        // Feed the outdoor stride calibrator from the latest latched values,
        // inline at the 1 Hz record-write point and before the FIT write.
        {
            SDK::Calibration::CalibratorSample cs;
            cs.gps_speed_ms           = mGpsSpeedMs;
            cs.gps_speed_valid        = mGpsSpeedValid;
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
                SDK::send_msg<CustomMessage::TrackDataUpd>(mKernel, mTrackData);
            }

            saveLap(autoLapDistanceM);
            SDK::send_msg<CustomMessage::LapEnded>(mKernel, mTrackData.lapNum);
            notifyLapEnd();
        }

    }

}

void Service::saveLap(float autoLapDistanceM)
{
    const auto  lapTime     = mTimeCounter.getLapValueActive();
    // A distance auto-lap (autoLapDistanceM > 0) is recorded as exactly the
    // target distance; the overshoot is carried into the next lap below. This
    // keeps lap boundaries on the km/mi grid and makes the reported lap pace
    // agree with the lap duration.
    const bool  gridLap     = autoLapDistanceM > 0.0f;
    const float lapDistance = gridLap ? autoLapDistanceM
                                      : mDistanceCounter.getLapValueActive();
    const float lapSpeed    = speedFromTotals(lapDistance, static_cast<float>(lapTime));

    // Accumulate lap into summary
    mSummary.laps.push_back({
        lapTime,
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
    fitLap.elapsed   = mTimeCounter.getLapValueTotal() - tailSec;

    fitLap.distance  = lapDistance;

    fitLap.speedAvg  = lapSpeed;
    fitLap.speedMax  = mSpeedCounter.getLapMaximum();

    fitLap.hrAvg     = mHrCounter.getLapAverage();
    fitLap.hrMax     = mHrCounter.getLapMaximum();

    fitLap.ascent    = mAltitudeCounter.getLapAscent();
    fitLap.descent   = mAltitudeCounter.getLapDescent();

    // Link this lap to its workout_step (intervals only; left INVALID otherwise).
    if (mIntervalsMode && mIntervalsStepMap.valid) {
        fitLap.wktStepIndex = intervalsWktStepIndex();
    }

    mActivityWriter.addLap(fitLap);
    mTrackData.lapNum++;

    LOG_INFO("Lap_%u saved. UTC: %u\n", mTrackData.lapNum, static_cast<uint32_t>(mTimeCounter.getCurrent()));
    LOG_INFO("Time: %u / %u s\n", static_cast<uint32_t>(mTimeCounter.getLapValueActive()), static_cast<uint32_t>(mTimeCounter.getLapValueTotal()));
    LOG_INFO("Distance: %.3f m\n", lapDistance);
    LOG_INFO("Speed: %.3f / %.3f m/s\n", lapSpeed, mSpeedCounter.getLapMaximum());
    LOG_INFO("Heart rate: %.0f / %.0f bpm\n", mHrCounter.getLapAverage(), mHrCounter.getLapMaximum());
    LOG_INFO("Ascent/Descent: %.1f / %.1f m\n", mAltitudeCounter.getLapAscent(), mAltitudeCounter.getLapDescent());

    // Reset lap counters
    mTimeCounter.resetLap();
    if (gridLap) {
        mDistanceCounter.advanceLap(lapDistance);
    } else {
        mDistanceCounter.resetLap();
    }
    mSpeedCounter.resetLap();
    mHrCounter.resetLap();
    mAltitudeCounter.resetLap();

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
    mSummary.map       = mTrackMapBuilder.build(skMapMaxPoints);
}

void Service::stopTrack(bool discard)
{
    if (mTrackState == Track::State::INACTIVE) {
        return;
    }

    if (!discard && mSessionNotEmpty) {

        if (mTrackState != Track::State::PAUSED) {
            mActivityWriter.pause(mTimeCounter.getCurrent());
        }

        if (mLapNotEmpty) {
            saveLap();
        }

        // No final record: the activity ends at the pause instant below, so a
        // record stamped at save time would fall outside the session. The
        // battery sample it used to carry goes with it.

        buildPartialSummary();

        // Save summary
        if (!mActivitySummarySerializer.save(mSummary)) {
            LOG_ERROR("Can't save activity summary\n");
        }
        SDK::send_msg<CustomMessage::Summary>(mKernel, &mSummary);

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

        // X Energy's figures (X Energy NOTES "SL3"): Energy now, beside the start's.
        HybridXLink::energyAtEnd(readEnergy(), mEnergy);
        fitTrack.energyStart = mEnergy.energyStart;
        fitTrack.energyEnd   = mEnergy.energyEnd;
        fitTrack.readiness   = mEnergy.readiness;

        if (mActivityWriter.stop(fitTrack)) {
            notifyNewActivity();
            writeActivityLink(fitTrack);   // only for a run whose .fit is safely saved
            sendStreakLine();
        } else {
            LOG_ERROR("activity save failed\n");
            // Do NOT notify: the .fit is left unfinished, so the crash-recovery
            // marker (if any) stays for the next boot to finalize.
        }
        saveVo2Windows();   // for HybridX Run
    } else {
        mActivityWriter.discard();
    }

    mTrackState = Track::State::INACTIVE;
    LOG_INFO("Track stopped. UTC: %u\n", static_cast<uint32_t>(mTimeCounter.getEndValue()));
    LOG_INFO("Time: %u / %u s\n", static_cast<uint32_t>(mTimeCounter.getValueActive()), static_cast<uint32_t>(mTimeCounter.getValueTotal()));
    LOG_INFO("Distance: %.3f m\n", mDistanceCounter.getValueActive());
    LOG_INFO("Speed: %.3f / %.3f m/s\n", speedFromTotals(mDistanceCounter.getValueActive(), mTimeCounter.getValueActive()), mSpeedCounter.getMaximum());
    LOG_INFO("Heart rate: %.0f / %.0f bpm\n", mHrCounter.getAverage(), mHrCounter.getMaximum());
    LOG_INFO("Ascent/Descent: %.1f / %.1f m\n", mAltitudeCounter.getAscent(), mAltitudeCounter.getDescent());

    SDK::send_msg<CustomMessage::TrackStateUpd>(mKernel, mTrackState);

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

// -- HybridX Trail: VO2 windows for HybridX Run ---------------------------------------

void Service::startVo2(std::time_t utc)
{
    // The run's training load: a second in each of the watch's zones, while the run is active.
    mLoadMeter.setZones(mHrThresholds, CustomMessage::kHrThresholdsCount);
    mVo2Builder.reset();
    mVo2Speed.reset();
    mVo2WindowCount = 0;
    mVo2RunId       = static_cast<uint32_t>(utc);
    mVo2HrSeen      = false;
    mVo2SpeedSeen   = false;
    mVo2GradeSeen   = false;
    mGpsPosFresh    = false;
}

void Service::feedVo2()
{
    const uint32_t nowMs = mKernel.sys.getTimeMs();
    // Unsigned deltas: the ms clock wraps.
    const bool hrFresh    = mVo2HrSeen && static_cast<uint32_t>(nowMs - mVo2HrLastMs) <= kVo2FreshMs;
    const bool speedFresh = mVo2SpeedSeen && static_cast<uint32_t>(nowMs - mVo2SpeedLastMs) <= kVo2FreshMs;
    const bool gradeFresh = mVo2GradeSeen && static_cast<uint32_t>(nowMs - mVo2GradeLastMs) <= kVo2FreshMs;

    const float hr = mHrCounter.getCurrent();

    // Exactly Run's feed (its feedVo2): the same fields, the same freshness gates,
    // the same corrected speed, so a minute is built the same in both apps.
    RunVo2::Sample s;
    s.active        = (mTrackState == Track::State::ACTIVE);
    s.speedMs       = mVo2Speed.getInstantSpeed();
    s.speedValid    = mVo2Speed.hasCurrentSample() && speedFresh;
    s.speedScale    = mVo2Speed.getScale();
    s.deadReckoning = mGpsDeadReckoning;
    s.gradePct      = mGradeData.gradePct;
    s.gradeValid    = mGradeData.gradeValid && gradeFresh;   // stale: taken as level
    s.hrBpm         = (hrFresh && hr > 0.0f && hr < 255.0f) ? static_cast<uint8_t>(hr + 0.5f) : 0;
    s.hrTrust       = mTrackData.hrTrustLevel;   // the raw value: the core applies RunLVGL's 1-3 test
    mVo2Builder.addSecond(s);
    if (s.active) {
        // The training load takes the heart rate the file would trust (RunLVGL's 1 to 3).
        const bool trusted = mTrackData.hrTrustLevel >= 1 && mTrackData.hrTrustLevel <= 3;
        mLoadMeter.addSecond(trusted ? s.hrBpm : 0);
    }

    // Keep the minutes Run could use: past the warm-up, with enough good seconds.
    // The first kWindowFileMaxWindows only (two hours of steady running).
    RunVo2::WindowRecord w;
    if (mVo2Builder.popWindow(w) && w.activeSec > RunVo2::Config::kWarmUpSec &&
        w.goodSec >= kVo2MinGoodSec && mVo2WindowCount < RunVo2::kWindowFileMaxWindows) {
        mVo2Windows[mVo2WindowCount++] = w;
    }
}

namespace
{

/// One of Run's slot files: the primary, else its backup, whichever has a header
/// that reads. The run ID in it, or 0.
uint32_t readSlotId(SDK::Interface::IFileSystem& fs, uint8_t slot, char* buf, size_t cap)
{
    for (int backup = 0; backup < 2; ++backup) {
        const size_t len = RunVo2::SafeFile::read(fs, RunVo2::kWindowFilePaths[slot], backup != 0, buf, cap);
        if (len > 0) {
            RunVo2::WindowFileReader reader(buf, len);
            RunVo2::WindowFileInfo   info;
            if (reader.open(info)) {
                return info.runId;
            }
        }
    }
    return 0;
}

}  // namespace

void Service::saveVo2Windows()
{
    // The run's steady minutes, for HybridX Run to count when it next opens:
    // one of three slot files in the shared folder, the oldest overwritten.
    // Nothing is written for a run with nothing to say. A temporary 8 KB buffer,
    // not a stack array (the service stack is small); once, at save.
    const uint8_t maxHr = mVo2Builder.sustainedMaxHr();
    if (mVo2WindowCount == 0 && maxHr == 0) {
        LOG_INFO("VO2 windows: nothing to leave for Run\n");
        return;
    }
    std::unique_ptr<char[]> buf(new (std::nothrow) char[RunVo2::kWindowFileBytes]);
    if (!buf) {
        LOG_WARNING("VO2 windows: no memory to write the file\n");
        return;
    }

    uint32_t ids[RunVo2::kWindowFileSlots] = {};
    for (uint8_t i = 0; i < RunVo2::kWindowFileSlots; ++i) {
        ids[i] = readSlotId(mKernel.fs, i, buf.get(), RunVo2::kWindowFileBytes);
    }
    const uint8_t slot = RunVo2::windowFileSlotToWrite(ids);

    const size_t len = RunVo2::writeWindowFile(buf.get(), RunVo2::kWindowFileBytes, mVo2RunId, maxHr,
                                               mVo2Windows, mVo2WindowCount);
    if (len == 0) {
        LOG_WARNING("VO2 windows: could not make the file\n");
        return;
    }
    mKernel.fs.mkdir("../SharedData");   // already there on a watch that has run Streak or Race
    mKernel.fs.mkdir(kVo2SharedDir);
    if (!RunVo2::SafeFile::write(mKernel.fs, RunVo2::kWindowFilePaths[slot], buf.get(), len)) {
        LOG_WARNING("VO2 windows: could not save %s\n", RunVo2::kWindowFilePaths[slot]);
        return;
    }
    LOG_INFO("VO2 windows for Run: run %lu, %u windows, max HR %u, slot %u (%lu bytes)\n",
             static_cast<unsigned long>(mVo2RunId), mVo2WindowCount, maxHr, slot,
             static_cast<unsigned long>(len));
}

// -- HybridX Trail: the activity link, for HybridX Streak --------------------------------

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
    msg->load = mLoadMeter.load();   // the Saved screen's "Load 39", with or without a Streak line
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


void Service::writeActivityLink(const ActivityWriter::TrackData& track)
{
    // The run, in the HybridX activity link's format, for HybridX Streak to count
    // (hybridx-link/docs/ACTIVITY_LINK.md). Run's own writer, with Trail's slot
    // and folder name. Its start is the one the .fit is named from, so Streak
    // counts it once however it finds it. Nothing here may get in the way of the
    // save: a failure is a warning.
    using namespace HybridXLink;

    const std::tm  local    = mTimeTracker.getLocalTime(mStartUtc);   // as the .fit's name is made
    const uint32_t startUtc = static_cast<uint32_t>(mStartUtc);
    const int16_t  tzMin    = tzOffsetMinutes(startUtc, calendarSeconds(local.tm_year + 1900, local.tm_mon + 1, local.tm_mday,
                                                                       local.tm_hour, local.tm_min, local.tm_sec));
    const Entry    e        = makeEntry(startUtc, tzMin, track.duration, track.distance, track.hrAvg, track.hrMax, Sport::Run,
                                        mLoadMeter.load());
    if (!valid(e)) {
        LOG_WARNING("Not telling Streak about this run: its start (%lu) is not valid\n", static_cast<unsigned long>(e.startUtc));
        return;
    }

    // Two kMaxBytes buffers (the old file, the new one) on the heap, not the small stack.
    std::unique_ptr<char[]> buf(new (std::nothrow) char[2 * kMaxBytes]);
    if (!buf) {
        LOG_WARNING("No memory to tell Streak about this run\n");
        return;
    }
    char* const oldText = buf.get();
    char* const newText = buf.get() + kMaxBytes;

    // The old file: the primary if it reads, else its backup, else none (append starts afresh).
    const char* path = slotPath(Slot::Trail);
    size_t oldLen    = RunVo2::SafeFile::read(mKernel.fs, path, false, oldText, kMaxBytes);
    ActivityFile probe;   // about 330 bytes of stack: only to see that the primary reads
    if (oldLen == 0 || !decode(oldText, oldLen, probe)) {
        oldLen = RunVo2::SafeFile::read(mKernel.fs, path, true, oldText, kMaxBytes);
    }

    const size_t len = append(oldLen > 0 ? oldText : nullptr, oldLen, "HybridXTrail", e, newText, kMaxBytes);
    mKernel.fs.mkdir("../SharedData");   // already there on a watch that has run another HybridX app
    if (len == 0 || !mKernel.fs.mkdir(HybridXLink::kSharedDir) || !RunVo2::SafeFile::write(mKernel.fs, path, newText, len)) {
        LOG_WARNING("Could not save the activity summary for Streak\n");
        return;
    }
    LOG_INFO("Activity summary for Streak: %lu s, %lu m (%lu bytes)\n", static_cast<unsigned long>(e.durationSec),
             static_cast<unsigned long>(e.distanceM), static_cast<unsigned long>(len));
}

void Service::pauseTrack(bool pause)
{
    if (mTrackState == Track::State::INACTIVE) {
        return;
    }

    if (pause && mTrackState == Track::State::ACTIVE) {
        mTimeCounter.pause();
        mDistanceCounter.pause();
        mSpeedCounter.pause();
        mHrCounter.pause();
        mAltitudeCounter.pause();

        mActivityWriter.pause(mTimeCounter.getCurrent());

        mCalibrator.pause();   // stop ingesting, reset steady-state counter

        mTrackState = Track::State::PAUSED;
        LOG_INFO("Track paused. UTC: %u\n", static_cast<uint32_t>(mTimeCounter.getCurrent()));
        SDK::send_msg<CustomMessage::TrackStateUpd>(mKernel, mTrackState);

        buildPartialSummary();
        SDK::send_msg<CustomMessage::Summary>(mKernel, &mSummary);
    } else if (!pause && mTrackState == Track::State::PAUSED) {
        mTimeCounter.resume();
        mDistanceCounter.resume();
        mSpeedCounter.resume();
        // Drop the pre-pause window: those samples describe the effort before
        // the break, so blending them into the resumed readout would be wrong.
        mSpeedSmoother.reset();
        mHrCounter.resume();
        mAltitudeCounter.resume();

        mActivityWriter.resume(mTimeCounter.getCurrent());

        mCalibrator.resume();  // restart steady-state counter from zero
        mLastCalibUtc = 0;     // avoid a spurious cross-pause delta_t

        mTrackState = Track::State::ACTIVE;
        LOG_INFO("Track resumed. UTC: %u\n", static_cast<uint32_t>(mTimeCounter.getCurrent()));
        SDK::send_msg<CustomMessage::TrackStateUpd>(mKernel, mTrackState);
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
// Interval training state machine
// =============================================================================

void Service::handleEvent(const CustomMessage::IntervalsNextPhase& event)
{
    if (mIntervalsMode && mTrackState == Track::State::ACTIVE) {
        advanceIntervalsPhase(true);
    }
}

void Service::emitIntervalsWorkout()
{
    const Settings::Intervals& cfg = mSettings.intervals;

    auto runDuration = [&](ActivityWriter::WorkoutStepData& s) {
        if (cfg.runMetric == Settings::Intervals::TIME && cfg.runTime > 0) {
            s.durationType = SDK::Fit::WktStepDuration::Time;
            s.durationValue = static_cast<uint32_t>(cfg.runTime) * 1000u;        // ms
        } else if (cfg.runMetric == Settings::Intervals::DISTANCE && cfg.runDistance > 0.0f) {
            s.durationType = SDK::Fit::WktStepDuration::Distance;
            s.durationValue = static_cast<uint32_t>(cfg.runDistance * 100.0f);   // cm
        } else {
            s.durationType = SDK::Fit::WktStepDuration::Open;
            s.durationValue = 0;
        }
    };
    auto restDuration = [&](ActivityWriter::WorkoutStepData& s) {
        if (cfg.restMetric == Settings::Intervals::TIME && cfg.restTime > 0) {
            s.durationType = SDK::Fit::WktStepDuration::Time;
            s.durationValue = static_cast<uint32_t>(cfg.restTime) * 1000u;        // ms
        } else if (cfg.restMetric == Settings::Intervals::DISTANCE && cfg.restDistance > 0.0f) {
            s.durationType = SDK::Fit::WktStepDuration::Distance;
            s.durationValue = static_cast<uint32_t>(cfg.restDistance * 100.0f);   // cm
        } else {
            s.durationType = SDK::Fit::WktStepDuration::Open;
            s.durationValue = 0;
        }
    };

    ActivityWriter::WorkoutStepData steps[8];
    uint8_t n = 0;
    IntervalsStepMap map{};

    // Warm up
    if (cfg.warmUp) {
        steps[n].intensity = SDK::Fit::Intensity::Warmup;
        steps[n].durationType = SDK::Fit::WktStepDuration::Open;
        map.warmUpIdx = n;
        n++;
    }

    // Run (first / repeated run)
    map.runIdx = n;
    steps[n].intensity = SDK::Fit::Intensity::Active;
    runDuration(steps[n]);
    n++;

    if (cfg.repeatsNum == 0) {
        // 'Open' (unlimited): describe a single run + rest pair, no terminating repeat.
        map.restIdx = n;
        steps[n].intensity = SDK::Fit::Intensity::Rest;
        restDuration(steps[n]);
        n++;
        map.finalRunIdx = map.runIdx;
    } else if (cfg.lastRest) {
        // Every rep has a rest: repeat the run+rest pair repeatsNum times.
        map.restIdx = n;
        steps[n].intensity = SDK::Fit::Intensity::Rest;
        restDuration(steps[n]);
        n++;
        if (cfg.repeatsNum >= 2) {
            steps[n].durationType = SDK::Fit::WktStepDuration::RepeatUntilStepsComplete;
            steps[n].durationValue = map.runIdx;            // loop back to the run step
            steps[n].repeatCount = cfg.repeatsNum;          // total iterations
            n++;
        }
        map.finalRunIdx = map.runIdx;
    } else {
        // Skip the final rest: repeat run+rest (repeatsNum - 1) times, then a final run.
        if (cfg.repeatsNum >= 2) {
            map.restIdx = n;
            steps[n].intensity = SDK::Fit::Intensity::Rest;
            restDuration(steps[n]);
            n++;
            steps[n].durationType = SDK::Fit::WktStepDuration::RepeatUntilStepsComplete;
            steps[n].durationValue = map.runIdx;
            steps[n].repeatCount = static_cast<uint32_t>(cfg.repeatsNum - 1);
            n++;
            map.finalRunIdx = n;
            steps[n].intensity = SDK::Fit::Intensity::Active;
            runDuration(steps[n]);
            n++;
        } else {
            // repeatsNum == 1 with the rest skipped: a single run, no rest.
            map.finalRunIdx = map.runIdx;
        }
    }

    // Cool down
    if (cfg.coolDown) {
        steps[n].intensity = SDK::Fit::Intensity::Cooldown;
        steps[n].durationType = SDK::Fit::WktStepDuration::Open;
        map.coolDownIdx = n;
        n++;
    }

    map.valid = true;
    mIntervalsStepMap = map;

    mActivityWriter.addWorkout("Intervals", steps, n);
}

uint16_t Service::intervalsWktStepIndex() const
{
    if (!mIntervalsStepMap.valid) {
        return 0xFFFF;
    }

    const Track::IntervalsData& iv = mTrackData.intervals;
    const Settings::Intervals& cfg = mSettings.intervals;

    switch (iv.phase) {
    case Track::IntervalsPhase::WARM_UP:   return mIntervalsStepMap.warmUpIdx;
    case Track::IntervalsPhase::COOL_DOWN: return mIntervalsStepMap.coolDownIdx;
    case Track::IntervalsPhase::REST:      return mIntervalsStepMap.restIdx;
    case Track::IntervalsPhase::RUN:
        // The final run uses a standalone step only when the last rest is skipped.
        if (!cfg.lastRest && cfg.repeatsNum >= 2 && iv.repeat >= cfg.repeatsNum) {
            return mIntervalsStepMap.finalRunIdx;
        }
        return mIntervalsStepMap.runIdx;
    }
    return 0xFFFF;
}

void Service::startIntervalsPhase(Track::IntervalsPhase phase)
{
    mPhaseStartActiveSec  = mTimeCounter.getValueActive();
    mPhaseStartActiveDist = mDistanceCounter.getValueActive();

    Track::IntervalsData& iv   = mTrackData.intervals;
    const Settings::Intervals& cfg = mSettings.intervals;

    LOG_DEBUG("Intervals cfg: repeats=%u warmUp=%u coolDown=%u "
             "runMetric=%u runTime=%u runDist=%.1f "
             "restMetric=%u restTime=%u restDist=%.1f\n",
             cfg.repeatsNum, cfg.warmUp, cfg.coolDown,
             cfg.runMetric, cfg.runTime, cfg.runDistance,
             cfg.restMetric, cfg.restTime, cfg.restDistance);

    iv.phase = phase;

    switch (phase) {
    case Track::IntervalsPhase::WARM_UP:
    case Track::IntervalsPhase::COOL_DOWN:
        iv.metric        = Track::IntervalsMetric::TIME_OPEN;
        iv.phaseTimerSec = 0;
        iv.distRemaining = 0.0f;
        break;

    case Track::IntervalsPhase::RUN:
        if (cfg.runMetric == Settings::Intervals::TIME && cfg.runTime > 0) {
            iv.metric        = Track::IntervalsMetric::TIME_REMAINING;
            iv.phaseTimerSec = static_cast<time_t>(cfg.runTime);
            iv.distRemaining = 0.0f;
        } else if (cfg.runMetric == Settings::Intervals::DISTANCE && cfg.runDistance > 0.0f) {
            iv.metric        = Track::IntervalsMetric::DISTANCE;
            iv.phaseTimerSec = 0;
            iv.distRemaining = cfg.runDistance;
        } else {
            iv.metric        = Track::IntervalsMetric::TIME_OPEN;
            iv.phaseTimerSec = 0;
            iv.distRemaining = 0.0f;
        }
        break;

    case Track::IntervalsPhase::REST:
        if (cfg.restMetric == Settings::Intervals::TIME && cfg.restTime > 0) {
            iv.metric        = Track::IntervalsMetric::TIME_REMAINING;
            iv.phaseTimerSec = static_cast<time_t>(cfg.restTime);
            iv.distRemaining = 0.0f;
        } else if (cfg.restMetric == Settings::Intervals::DISTANCE && cfg.restDistance > 0.0f) {
            iv.metric        = Track::IntervalsMetric::DISTANCE;
            iv.phaseTimerSec = 0;
            iv.distRemaining = cfg.restDistance;
        } else {
            iv.metric        = Track::IntervalsMetric::TIME_OPEN;
            iv.phaseTimerSec = 0;
            iv.distRemaining = 0.0f;
        }
        break;
    }

    LOG_DEBUG("Intervals: phase=%u metric=%u repeat=%u/%u\n",
              static_cast<uint8_t>(iv.phase),
              static_cast<uint8_t>(iv.metric),
              iv.repeat, iv.totalRepeats);
}

void Service::processIntervals()
{
    if (mIntervalsCompleted) {
        return;
    }

    Track::IntervalsData& iv   = mTrackData.intervals;
    const Settings::Intervals& cfg = mSettings.intervals;

    const time_t elapsed = mTimeCounter.getValueActive() - mPhaseStartActiveSec;
    bool autoAdvance = false;

    switch (iv.metric) {
    case Track::IntervalsMetric::TIME_OPEN:
        iv.phaseTimerSec = elapsed;
        break;

    case Track::IntervalsMetric::TIME_ELAPSED:
        iv.phaseTimerSec = elapsed;
        break;

    case Track::IntervalsMetric::TIME_REMAINING: {
        const time_t target = (iv.phase == Track::IntervalsPhase::RUN)
            ? static_cast<time_t>(cfg.runTime)
            : static_cast<time_t>(cfg.restTime);
        iv.phaseTimerSec = (elapsed < target) ? (target - elapsed) : 0;
        autoAdvance = (elapsed >= target);
        break;
    }

    case Track::IntervalsMetric::DISTANCE: {
        const float target = (iv.phase == Track::IntervalsPhase::RUN)
            ? cfg.runDistance
            : cfg.restDistance;
        const float done = mDistanceCounter.getValueActive() - mPhaseStartActiveDist;
        iv.distRemaining = (done < target) ? (target - done) : 0.0f;
        autoAdvance = (done >= target);
        break;
    }
    }

    if (autoAdvance) {
        advanceIntervalsPhase();
    }
}

void Service::advanceIntervalsPhase(bool manual)
{
    Track::IntervalsData& iv       = mTrackData.intervals;
    const Settings::Intervals& cfg = mSettings.intervals;

    const Track::IntervalsPhase prevPhase = iv.phase;
    Track::IntervalsPhase nextPhase       = iv.phase;
    bool completed = false;

    switch (iv.phase) {
    case Track::IntervalsPhase::WARM_UP:
        nextPhase = Track::IntervalsPhase::RUN;
        iv.repeat = 1;
        break;

    case Track::IntervalsPhase::RUN:
        if (!cfg.lastRest && cfg.repeatsNum != 0 && iv.repeat >= cfg.repeatsNum) {
            // User chose to skip the rest after the final interval: go straight
            // to cool down (or finish if cool down is disabled). Not applicable
            // to 'Open' repeats (repeatsNum == 0), which have no final interval.
            if (cfg.coolDown) {
                nextPhase = Track::IntervalsPhase::COOL_DOWN;
            } else {
                completed = true;
            }
        } else {
            // Go to REST; REST decides whether to cycle again or finish.
            nextPhase = Track::IntervalsPhase::REST;
        }
        break;

    case Track::IntervalsPhase::REST:
        // Semantics: repeatsNum = number of RUN-REST cycles the user selected.
        //   repeatsNum=N (N>=1)  ->  exactly N cycles
        //   repeatsNum=0         ->  'Open': cycle indefinitely until the user ends
        //                            the workout manually (never auto-completes here)
        if (cfg.repeatsNum == 0 || iv.repeat < cfg.repeatsNum) {
            iv.repeat++;
            nextPhase = Track::IntervalsPhase::RUN;
        } else {
            if (cfg.coolDown) {
                nextPhase = Track::IntervalsPhase::COOL_DOWN;
            } else {
                completed = true;
            }
        }
        break;

    case Track::IntervalsPhase::COOL_DOWN:
        completed = true;
        break;
    }

    if (completed) {
        LOG_INFO("Intervals: workout completed\n");

        // The programmed workout is done, but the session keeps running so the
        // user can record additional manual laps and end it themselves. Close the
        // final phase as a lap, then drop out of intervals mode so the track
        // screen reverts to normal faces and R2 records a lap (not a phase advance).
        if (mLapNotEmpty) {
            saveLap();
        }
        mIntervalsCompleted = true;
        mIntervalsMode = false;
        mTrackData.intervalsMode = false;

        // alert=true: user needs notification when workout ends automatically (REST->END).
        // COOL_DOWN->END is always manual, so alert&&!manual stays false -> no vibro.
        onIntervalsPhaseChange(true, manual);
        SDK::send_msg<CustomMessage::IntervalsWorkoutCompleted>(mKernel);
        return;
    }

    // Record the phase that just finished as its own lap before the next one
    // begins. The final phase is captured by stopTrack() when the workout ends.
    if (mLapNotEmpty) {
        saveLap();
    }

    startIntervalsPhase(nextPhase);

    const bool isActivePhase = (nextPhase == Track::IntervalsPhase::RUN ||
                                nextPhase == Track::IntervalsPhase::REST);

    // WARM_UP -> RUN always shows an alert (marks workout start, user needs to see the phase),
    // even though the transition is manual.
    // All other transitions show an alert only on auto-advance.
    const bool isWarmupToRun  = (prevPhase == Track::IntervalsPhase::WARM_UP &&
                                 nextPhase == Track::IntervalsPhase::RUN);

    const bool showAlertScreen = isWarmupToRun || 
                                    isActivePhase ||
                                    (!manual && nextPhase == Track::IntervalsPhase::COOL_DOWN);

    if (showAlertScreen) {
        SDK::send_msg<CustomMessage::IntervalsPhaseAlert>(mKernel, mTrackData.intervals);
    }

    onIntervalsPhaseChange(showAlertScreen, manual);
}

void Service::onIntervalsPhaseChange(bool alert, bool manual)
{
    LOG_DEBUG("Intervals: phase change (phase=%u, alert=%u, manual=%u)\n",
             static_cast<uint8_t>(mTrackData.intervals.phase),
             static_cast<uint8_t>(alert),
             static_cast<uint8_t>(manual));

    if (alert) {
        backlightOn(skBacklightTimeout * 2); // covers both the alert screen and the next one
    }

    // fire vibro/buzzer - alert screen shown on auto-advance,
    // user needs active notification to attract attention.
    if (alert && !manual) {
        playVibroPattern(SDK::Message::RequestVibroPlay::Effect::SHORT_DOUBLE_CLICK_STRONG_1_100);
        playBuzzerPattern(150, 2);
    }
}

// -- HybridX Trail: routes and navigation ---------------------------------------------

void Service::handleEvent(const CustomMessage::RouteSelect& event)
{
    // A route is chosen on the start screen; never swap it under a running activity.
    if (mTrackState != Track::State::INACTIVE) {
        LOG_WARNING("Route change ignored during an activity\n");
        return;
    }
    if (event.index < 0) {
        mNav.clear();
        LOG_INFO("Route: none\n");
    } else if (mNav.load(static_cast<uint8_t>(event.index))) {
        LOG_INFO("Route: %s, %lu m, %u points\n", mNav.current().name,
                 static_cast<unsigned long>(mNav.current().lengthM), static_cast<unsigned>(mNav.pointCount()));
    } else {
        LOG_WARNING("Route %d could not be read\n", static_cast<int>(event.index));
    }
    sendRoutes();
    sendRoute();
    SDK::send_msg<CustomMessage::NavUpdate>(mKernel, mNav.status());
}

void Service::handleEvent(const CustomMessage::RouteRescan& /*event*/)
{
    if (mTrackState != Track::State::INACTIVE) {
        return;
    }
    mNav.scan();
    sendRoutes();
    sendRoute();
}

void Service::sendRoutes()
{
    SDK::send_msg<CustomMessage::RouteList>(mKernel, mNav.routes(), mNav.routeCount(), mNav.selected(), mAppFolder);
}

void Service::findAppFolder()
{
    // The folder GPX files go in, for the route list to name. The SDK has no
    // call for an app's own folder, and the sandbox hides Apps/ (Streak NOTES,
    // Gate 0). But a store install is named with the portal App ID (Jon's
    // watch, 24 November 2026: Apps/1C83FDDE4EA3C880), which the build knows;
    // a development copy over USB is in Apps/<APP_NAME>. objectInfo("/") might
    // name the folder on the watch (untried): it is only believed when it
    // names one of those two, so the list never shows a wrong folder.
    std::snprintf(mAppFolder, sizeof(mAppFolder), "%s", APP_ID);
    SDK::Interface::IFileSystem::ObjectInfo info {};
    const bool ok = mKernel.fs.objectInfo("/", info);
    info.name[sizeof(info.name) - 1] = '\0';
    LOG_INFO("App folder: objectInfo(\"/\") %s \"%s\"\n", ok ? "named" : "failed", ok ? info.name : "");
    if (ok && sameNameIgnoringCase(info.name, APP_NAME)) {
        std::snprintf(mAppFolder, sizeof(mAppFolder), "%s", APP_NAME);
    }
    LOG_INFO("Routes folder: Apps/%s/Routes\n", mAppFolder);
}

void Service::sendRoute()
{
    SDK::send_msg<CustomMessage::RouteLoaded>(mKernel, mNav.loaded() ? mNav.points() : nullptr,
                                              mNav.loaded() ? mNav.pointCount() : static_cast<uint16_t>(0),
                                              mNav.current(), &mNav.profile());
}

void Service::processNav()
{
    // The compass counts while it is fresh (a few seconds): a watch held
    // steeply, or a lapse in the sensor, is "no compass", not a stale bearing.
    const uint32_t now = mKernel.sys.getTimeMs();
    mNav.setCompass(mCompassValid && (now - mCompassAtMs) <= skCompassMaxAgeMs, mCompassDeg);
    mNav.setSpeed(mGpsSpeedValid && !mGpsDeadReckoning, mGpsSpeedMs);

    // Once a second. A fix is fed once: the GPS timestamp says whether it is new.
    bool updated = false;
    if (!mGps.fix) {
        mNav.lostFix();
    } else if (mGps.timestamp != mNavFixTimestamp) {
        mNavFixTimestamp = mGps.timestamp;
        const Trail::GeoPoint fix = Trail::Geo::fromDegrees(mGps.latitude, mGps.longitude);
        if (Trail::Geo::valid(fix)) {
            updated = true;
            const auto event = mNav.update(now, fix, mGpsPrecisionM, mTrackState == Track::State::ACTIVE);
            if (event != Trail::OffCourse::Event::None) {
                LOG_INFO("Navigation: %s (%lu m off)\n", Trail::OffCourse::name(event),
                         static_cast<unsigned long>(mNav.status().pos.offRouteM));
                notifyNav(event);
                if (mGuiStarted) {
                    SDK::send_msg<CustomMessage::NavAlert>(mKernel, event);
                }
            }
            int16_t turn = 0;
            while (mNav.takeTurnCue(turn)) {
                LOG_INFO("Navigation: %s ahead\n", Trail::TurnFinder::name(turn));
                notifyTurn(turn);
                if (mGuiStarted) {
                    SDK::send_msg<CustomMessage::TurnCue>(mKernel, turn);
                }
            }
        }
    }
    if (!updated) {
        mNav.refreshHeading();   // no new fix, but the compass may have moved
    }
    if (mGuiStarted) {
        SDK::send_msg<CustomMessage::NavUpdate>(mKernel, mNav.status());
    }
}

void Service::notifyTurn(int16_t angleDeg)
{
    // Left is one firm click, right the double click: told apart on the wrist
    // without looking. A sharp turn or a U-turn says it twice.
    using Effect = SDK::Message::RequestVibroPlay::Effect;
    const bool     left  = angleDeg < 0;
    const uint8_t  times = Trail::TurnFinder::isSharp(angleDeg) ? 2 : 1;
    backlightOn(4000);
    playBuzzerPattern(left ? 150 : 70, left ? times : static_cast<uint8_t>(times * 2), 90);
    playVibroPattern(left ? Effect::STRONG_CLICK_100 : Effect::DOUBLE_CLICK_100, times, 250);
}

void Service::notifyNav(Trail::OffCourse::Event event)
{
    using Effect = SDK::Message::RequestVibroPlay::Effect;
    switch (event) {
        case Trail::OffCourse::Event::WentOff:
            // The one that must never be missed: long, repeated, with light.
            backlightOn();
            playBuzzerPattern(300, 3);
            playVibroPattern(Effect::ALERT_750MS_100, 2, 250);
            break;
        case Trail::OffCourse::Event::StillOff:
            backlightOn();
            playBuzzerPattern(300, 1);
            playVibroPattern(Effect::ALERT_750MS_100, 1);
            break;
        case Trail::OffCourse::Event::BackOn:
            // Short and different: good news, not another warning.
            backlightOn();
            playBuzzerPattern(80, 2, 80);
            playVibroPattern(Effect::DOUBLE_CLICK_100, 1);
            break;
        case Trail::OffCourse::Event::Finished:
            backlightOn();
            playBuzzerPattern(150, 3);
            playVibroPattern(Effect::ALERT_1000MS_100, 1);
            break;
        case Trail::OffCourse::Event::WentWrong:
            // Not off course's two long ones: quick and insistent, "turn round".
            backlightOn();
            playBuzzerPattern(120, 4, 80);
            playVibroPattern(Effect::STRONG_BUZZ_100, 3, 150);
            break;
        case Trail::OffCourse::Event::StillWrong:
            backlightOn();
            playBuzzerPattern(120, 2, 80);
            playVibroPattern(Effect::STRONG_BUZZ_100, 2, 150);
            break;
        case Trail::OffCourse::Event::RightWay:
            // Good news, as back on course.
            backlightOn();
            playBuzzerPattern(80, 2, 80);
            playVibroPattern(Effect::DOUBLE_CLICK_100, 1);
            break;
        case Trail::OffCourse::Event::None:
            break;
    }
}
