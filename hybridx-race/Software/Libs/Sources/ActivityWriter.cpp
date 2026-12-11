/**
 ******************************************************************************
 * @file    ActivityWriter.cpp
 * @brief   Serializes activity data to a FIT file (native SDK::Fit encoder).
 ******************************************************************************
 */

#include "ActivityWriter.hpp"

#include "SDK/Interfaces/IFileSystem.hpp"
#include "SDK/JSON/JsonStreamWriter.hpp"

#include <cassert>
#include <cstring>

#define LOG_MODULE_PRX      "ActivityWriter"
#define LOG_MODULE_LEVEL    LOG_LEVEL_DEBUG
#include "SDK/UnaLogger/Logger.h"

namespace fit = SDK::Fit;

namespace {

// lap_trigger is field 24 of the lap message and manual is 0 in the public FIT
// profile (checked against the tables fitdecode generates from Garmin's SDK).
// SDK/Fit/FitProfile.hpp declares neither. Every lap here is a button press, and
// saying so stops a consumer app treating them as automatic splits.
constexpr fit::FitWriter::Field kLapTrigger{24, fit::BaseType::UInt8};
constexpr uint8_t kLapTriggerManual = 0u;

}  // namespace
using Field = fit::FitWriter::Field;
using DevFieldDef = fit::FitWriter::DevField;

ActivityWriter::ActivityWriter(const SDK::Kernel& kernel, const char* pathToDir)
    : mKernel(kernel), mPath(pathToDir), mMarker(kernel.fs, pathToDir)
{
    assert(pathToDir != nullptr);
}

void ActivityWriter::start(const AppInfo& info)
{
    mLapCounter   = 0;
    mLastFlushUtc = info.timestamp;
    mProfileName  = info.sportProfileName.substr(0, kProfileNameMax);

    if (!createAndOpenFile(info.timestamp)) {
        return;
    }

    mFit = std::make_unique<fit::FitWriter>(*mFile);
    const bool begun = mFit->begin(/*profileVersion=*/0);
    if (!begun) {
        LOG_ERROR("Failed to write FIT header\n");
    }

    // file_id
    const char* productName =
        info.productName.empty() ? fit::kProductName : info.productName.c_str();
    const uint8_t productNameLen = static_cast<uint8_t>(std::strlen(productName) + 1);
    mFit->defineMessage(L_FILE_ID, fit::mesgNum(fit::MesgNum::FileId),
        {fit::field::FileId::Type, fit::field::FileId::Manufacturer,
         fit::field::FileId::Product, fit::field::FileId::SerialNumber,
         fit::field::FileId::TimeCreated,
         {fit::field::FileId::kProductNameNum, fit::BaseType::String, productNameLen}});
    mFit->data(L_FILE_ID)
        .u8(static_cast<uint8_t>(fit::File::Activity))
        .u16(static_cast<uint16_t>(fit::Manufacturer::Una))
        .u16(static_cast<uint16_t>(fit::Product::UnaWatch))
        .u32(0)
        .u32(unixToFitTimestamp(info.timestamp))
        .str(productName, productNameLen)
        .write();

    // developer_data_id
    mFit->defineMessage(L_DEV_ID, fit::mesgNum(fit::MesgNum::DeveloperDataId),
        {fit::field::DeveloperDataId::ApplicationId,
         fit::field::DeveloperDataId::DeveloperDataIndex});
    {
        uint8_t appId[16] = {};
        std::strncpy(reinterpret_cast<char*>(appId), info.appID.c_str(), sizeof(appId));
        mFit->data(L_DEV_ID).bytes(appId, sizeof(appId)).u8(0).write();
    }

    // Developer field descriptions (label/units survive any profile).
    writeFieldDescription(DF_BATTERY_LEVEL, "batteryLevel", "%", fit::BaseType::UInt8);
    writeFieldDescription(DF_BATTERY_VOLTAGE, "battVoltage", "mV", fit::BaseType::UInt16);
    writeFieldDescription(DF_HR_SOURCE, "hr_source", nullptr, fit::BaseType::UInt8);
    writeFieldDescription(DF_HR_OPTICAL, "hr_optical", "bpm", fit::BaseType::UInt8);
    writeFieldDescription(DF_HR_EXTERNAL, "hr_external", "bpm", fit::BaseType::UInt8);
    // Segment identity per lap, race identity per session (brief 10.1).
    writeFieldDescription(DF_SEGMENT_TYPE, "segment_type", nullptr, fit::BaseType::UInt8);
    writeFieldDescription(DF_ROUND, "round", nullptr, fit::BaseType::UInt8);
    writeFieldDescription(DF_STATION_ID, "station_id", nullptr, fit::BaseType::UInt8);
    writeFieldDescription(DF_RACE_FORMAT, "race_format", nullptr, fit::BaseType::UInt8);
    writeFieldDescription(DF_ROXZONE_MODE, "roxzone_mode", nullptr, fit::BaseType::UInt8);
    writeFieldDescription(DF_RUN_DISTANCE_M, "run_distance_m", "m", fit::BaseType::UInt16);
    writeFieldDescription(DF_COMPLETED, "completed", nullptr, fit::BaseType::UInt8);
    // X Energy (its NOTES "SL3"): the UNA app makes a card of each, titled from the name.
    writeFieldDescription(DF_ENERGY_START, "energy_start", nullptr, fit::BaseType::UInt8);
    writeFieldDescription(DF_ENERGY_END, "energy_end", nullptr, fit::BaseType::UInt8);
    writeFieldDescription(DF_READINESS, "readiness", nullptr, fit::BaseType::UInt8);

    // event
    mFit->defineMessage(L_EVENT, fit::mesgNum(fit::MesgNum::Event),
        {fit::field::Event::Timestamp, fit::field::Event::EventField,
         fit::field::Event::EventType});

    defineRecordMessages();

    // lap / session / activity
    // TotalDistance, AvgSpeed and WktStepIndex are what make the file readable
    // to a consumer app rather than merely valid: the first candidate files
    // carried neither, and Garmin Connect showed "--" for distance and pace on
    // every lap and on the activity (NOTES.md 5.9).
    mFit->defineMessage(L_LAP, fit::mesgNum(fit::MesgNum::Lap),
        {fit::field::Lap::Timestamp, fit::field::Lap::StartTime,
         fit::field::Lap::TotalElapsedTime, fit::field::Lap::TotalTimerTime,
         fit::field::Lap::TotalDistance, fit::field::Lap::AvgSpeed,
         fit::field::Lap::MessageIndex, fit::field::Lap::WktStepIndex,
         fit::field::Lap::AvgHeartRate, fit::field::Lap::MaxHeartRate,
         kLapTrigger},
        {{DF_SEGMENT_TYPE, 1, 0}, {DF_ROUND, 1, 0}, {DF_STATION_ID, 1, 0}});
    // sport_profile_name is NOT in SDK/Fit/FitProfile.hpp. Its number, 110
    // (string), is the public FIT data dictionary's, read from the profile
    // tables fitdecode generates from Garmin's FIT SDK (NOTES.md 5.28). It is
    // written only when the caller gave one, and the definition says so, so the
    // default file is unchanged.
    constexpr uint8_t kSportProfileNameNum = 110;
    if (mProfileName.empty()) {
        mFit->defineMessage(L_SESSION, fit::mesgNum(fit::MesgNum::Session),
            {fit::field::Session::Timestamp, fit::field::Session::StartTime,
             fit::field::Session::TotalElapsedTime, fit::field::Session::TotalTimerTime,
             fit::field::Session::TotalDistance, fit::field::Session::AvgSpeed,
             fit::field::Session::MessageIndex, fit::field::Session::NumLaps,
             fit::field::Session::Sport, fit::field::Session::SubSport,
             fit::field::Session::AvgHeartRate, fit::field::Session::MaxHeartRate},
            {{DF_RACE_FORMAT, 1, 0}, {DF_ROXZONE_MODE, 1, 0}, {DF_COMPLETED, 1, 0},
             {DF_RUN_DISTANCE_M, 2, 0},
             {DF_ENERGY_START, 1, 0}, {DF_ENERGY_END, 1, 0}, {DF_READINESS, 1, 0}});
    } else {
        mFit->defineMessage(L_SESSION, fit::mesgNum(fit::MesgNum::Session),
            {fit::field::Session::Timestamp, fit::field::Session::StartTime,
             fit::field::Session::TotalElapsedTime, fit::field::Session::TotalTimerTime,
             fit::field::Session::TotalDistance, fit::field::Session::AvgSpeed,
             fit::field::Session::MessageIndex, fit::field::Session::NumLaps,
             fit::field::Session::Sport, fit::field::Session::SubSport,
             fit::field::Session::AvgHeartRate, fit::field::Session::MaxHeartRate,
             {kSportProfileNameNum, fit::BaseType::String,
              static_cast<uint8_t>(mProfileName.size() + 1u)}},
            {{DF_RACE_FORMAT, 1, 0}, {DF_ROXZONE_MODE, 1, 0}, {DF_COMPLETED, 1, 0},
             {DF_RUN_DISTANCE_M, 2, 0},
             {DF_ENERGY_START, 1, 0}, {DF_ENERGY_END, 1, 0}, {DF_READINESS, 1, 0}});
    }
    mFit->defineMessage(L_ACTIVITY, fit::mesgNum(fit::MesgNum::Activity),
        {fit::field::Activity::Timestamp, fit::field::Activity::TotalTimerTime,
         fit::field::Activity::LocalTimestamp, fit::field::Activity::NumSessions});

    addMessageEvent(info.timestamp, fit::EventType::Start);

    // Header + all definitions are on disk: flush and drop the recovery marker.
    // getPosition() here is a clean record boundary, so a crash after this point
    // is recoverable up to at least the header/definitions. Only write the
    // marker when begin() succeeded AND the initial flush is durable: a failed
    // begin()/flush leaves a near-empty/broken or non-durable .fit that the
    // recovery marker must not point next boot's recover() at.
    if (begun && mFile->flush()) {
        mMarker.write(mFile->getPath(), static_cast<uint32_t>(mFile->getPosition()));
    }
}

void ActivityWriter::defineRecordMessages()
{
    const DevFieldDef hr3[] = {
        {DF_HR_SOURCE, 1, 0}, {DF_HR_OPTICAL, 1, 0}, {DF_HR_EXTERNAL, 1, 0},
    };
    const DevFieldDef batt5[] = {
        {DF_BATTERY_LEVEL, 1, 0}, {DF_BATTERY_VOLTAGE, 2, 0},
        {DF_HR_SOURCE, 1, 0}, {DF_HR_OPTICAL, 1, 0}, {DF_HR_EXTERNAL, 1, 0},
    };

    // Plain record (HR and distance) + 3 HR developer fields.
    mFit->defineMessage(L_RECORD, fit::mesgNum(fit::MesgNum::Record),
        {fit::field::Record::Timestamp, fit::field::Record::HeartRate,
         fit::field::Record::Distance},
        {hr3[0], hr3[1], hr3[2]});

    // + battery (5 developer fields).
    mFit->defineMessage(L_RECORD_B, fit::mesgNum(fit::MesgNum::Record),
        {fit::field::Record::Timestamp, fit::field::Record::HeartRate,
         fit::field::Record::Distance},
        {batt5[0], batt5[1], batt5[2], batt5[3], batt5[4]});
}

void ActivityWriter::writeFieldDescription(uint8_t devFieldNum, const char* name,
                                           const char* units, fit::BaseType baseType)
{
    const uint8_t nameLen  = name ? static_cast<uint8_t>(std::strlen(name) + 1) : 1;
    const uint8_t unitsLen = units ? static_cast<uint8_t>(std::strlen(units) + 1) : 1;

    // Redefine the field_description slot to size the name/units strings exactly.
    mFit->defineMessage(L_FIELD_DESC, fit::mesgNum(fit::MesgNum::FieldDescription),
        {fit::field::FieldDescription::DeveloperDataIndex,
         fit::field::FieldDescription::FieldDefinitionNumber,
         fit::field::FieldDescription::FitBaseTypeId,
         {fit::field::FieldDescription::kFieldNameNum, fit::BaseType::String, nameLen},
         {fit::field::FieldDescription::kUnitsNum, fit::BaseType::String, unitsLen}});
    mFit->data(L_FIELD_DESC)
        .u8(0)
        .u8(devFieldNum)
        .u8(fit::baseTypeId(baseType))
        .str(name ? name : "", nameLen)
        .str(units ? units : "", unitsLen)
        .write();
}

void ActivityWriter::pause(std::time_t timestamp)
{
    if (mFit) {
        addMessageEvent(timestamp, fit::EventType::Stop);
    }
}

void ActivityWriter::resume(std::time_t timestamp)
{
    if (mFit) {
        addMessageEvent(timestamp, fit::EventType::Start);
    }
}

void ActivityWriter::addRecord(const RecordData& record)
{
    if (!mFit) {
        return;
    }

    const bool batt  = record.has(RecordData::Field::BATTERY);
    const uint8_t local = batt ? L_RECORD_B : L_RECORD;

    fit::FitWriter::Data d = mFit->data(local);

    d.u32(unixToFitTimestamp(record.timestamp));
    d.u8(record.has(RecordData::Field::HEART_RATE)
             ? static_cast<uint8_t>(record.heartRate)
             : static_cast<uint8_t>(fit::baseTypeInvalid(fit::BaseType::UInt8)));
    d.u32(record.distanceCm);

    // Developer fields, in definition order.
    if (batt) {
        d.u8(record.batteryLevel).u16(record.batteryVoltage);
    }
    d.u8(record.hrSource).u8(record.hrOpticalBpm).u8(record.hrExternalBpm);

    d.write();

    // Periodic durability flush: sync to eMMC and advance the marker to this
    // record boundary so a later crash recovers a record-complete file.
    if (record.timestamp - mLastFlushUtc >= skFlushIntervalSec) {
        // Only advance the marker when the flush durably landed; otherwise keep
        // the previous good offset (never point recover() past non-durable data).
        if (mFile->flush()) {
            mMarker.update(static_cast<uint32_t>(mFile->getPosition()));
            mLastFlushUtc = record.timestamp;
        }
    }
}

void ActivityWriter::addLap(const LapData& lap)
{
    if (!mFit) {
        return;
    }
    mFit->data(L_LAP)
        .u32(unixToFitTimestamp(lap.timestamp))
        .u32(unixToFitTimestamp(lap.timeStart))
        .u32(static_cast<uint32_t>(lap.elapsed * 1000))
        .u32(static_cast<uint32_t>(lap.duration * 1000))
        .u32(static_cast<uint32_t>(lap.distanceM) * 100u)  // scale 100, m
        .u16(avgSpeedMms(lap.distanceM, lap.duration))     // scale 1000, m/s
        .u16(mLapCounter)  // message_index: 0-based, incremented after this write
        .u16(lap.wktStepIndex)
        .u8(static_cast<uint8_t>(lap.hrAvg))
        .u8(static_cast<uint8_t>(lap.hrMax))
        .u8(kLapTriggerManual)
        // Developer fields: which HYROX segment this lap was (brief 10.1).
        .u8(lap.segmentType)
        .u8(lap.round)
        .u8(lap.stationId)
        .write();
    mLapCounter++;

    // Laps are sparse: flush and advance the marker, but only when the flush
    // durably landed (else keep the previous good offset).
    if (mFile->flush()) {
        mMarker.update(static_cast<uint32_t>(mFile->getPosition()));
        mLastFlushUtc = lap.timestamp;
    }
}

uint16_t ActivityWriter::avgSpeedMms(uint32_t metres, std::time_t seconds)
{
    if (metres == 0u || seconds <= 0) {
        return 0u;
    }
    // Integer only (brief 14.4). Rounded rather than truncated so a 1 km run in
    // 301 s reads back as 5:01/km and not 5:02.
    const uint64_t mms = (static_cast<uint64_t>(metres) * 1000u +
                          static_cast<uint64_t>(seconds) / 2u) /
                         static_cast<uint64_t>(seconds);
    return (mms > 0xFFFFu) ? 0xFFFFu : static_cast<uint16_t>(mms);
}

void ActivityWriter::addWorkout(const char* name, const WorkoutStepData* steps,
                                uint8_t count)
{
    if (!mFit || steps == nullptr || count == 0u) {
        return;
    }

    const uint8_t nameLen = name ? static_cast<uint8_t>(std::strlen(name) + 1) : 1u;
    mFit->defineMessage(L_WORKOUT, fit::mesgNum(fit::MesgNum::Workout),
        {fit::field::Workout::MessageIndex,
         {fit::field::Workout::kWktNameNum, fit::BaseType::String, nameLen},
         fit::field::Workout::NumValidSteps, fit::field::Workout::Sport});
    // kWktStepNameNum is NOT in SDK/Fit/FitProfile.hpp: its WorkoutStep
    // namespace declares every field of workout_step except the one that names
    // a step. The number below is the public FIT data dictionary's, read from
    // the profile tables the fitdecode library generates from Garmin's FIT SDK
    // (docs/experiments/fit_decode_report.py decodes what we write and reads
    // the name back, which is the check that it is right).
    //
    // Without it a lap cannot be labelled at all: the lap message has no name
    // field of its own, and neither Garmin Connect nor Strava shows developer
    // fields. Worth asking UNA to add it to FitProfile.hpp -- it blocks every
    // app on the platform, not just this one (NOTES.md 5.11).
    constexpr uint8_t kWktStepNameNum = 0;
    mFit->defineMessage(L_WORKOUT_STEP, fit::mesgNum(fit::MesgNum::WorkoutStep),
        {fit::field::WorkoutStep::MessageIndex,
         {kWktStepNameNum, fit::BaseType::String, kStepNameBytes},
         fit::field::WorkoutStep::DurationType,
         fit::field::WorkoutStep::DurationValue, fit::field::WorkoutStep::TargetType,
         fit::field::WorkoutStep::TargetValue, fit::field::WorkoutStep::Intensity});

    mFit->data(L_WORKOUT)
        .u16(0)
        .str(name ? name : "", nameLen)
        .u16(count)
        .u8(static_cast<uint8_t>(fit::Sport::Training))
        .write();

    for (uint8_t i = 0u; i < count; ++i) {
        mFit->data(L_WORKOUT_STEP)
            .u16(i)
            .str(steps[i].name ? steps[i].name : "", kStepNameBytes)
            .u8(static_cast<uint8_t>(steps[i].durationType))
            .u32(steps[i].durationValue)
            .u8(static_cast<uint8_t>(fit::WktStepTarget::Open))
            .u32(0u)
            .u8(static_cast<uint8_t>(steps[i].intensity))
            .write();
    }
}

bool ActivityWriter::stop(const TrackData& track)
{
    if (!mFit) {
        return false;
    }

    // The timer started at start(); close the pair before the session. The
    // first candidate files never stopped it, which leaves a decoder to infer
    // where recording ended.
    addMessageEvent(track.timestamp, fit::EventType::Stop);

    bool ok = mFit->ok();

    auto session = mFit->data(L_SESSION);
    session.u32(unixToFitTimestamp(track.timestamp))
        .u32(unixToFitTimestamp(track.timeStart))
        .u32(static_cast<uint32_t>(track.elapsed * 1000))
        .u32(static_cast<uint32_t>(track.duration * 1000))
        .u32(track.distanceM * 100u)                        // scale 100, m
        .u16(avgSpeedMms(track.distanceM, track.duration))  // scale 1000, m/s
        .u16(0)  // message_index
        .u16(mLapCounter)
        // Decision D2 is open; the caller chooses, so candidate files can be
        // produced for Jon to upload to Strava and Garmin Connect. FitWriter is
        // profile-agnostic, so any published FIT value can be written here
        // without touching the SDK's FitProfile.hpp.
        .u8(track.sport)
        .u8(track.subSport)
        .u8(static_cast<uint8_t>(track.hrAvg))
        .u8(static_cast<uint8_t>(track.hrMax));
    // The optional standard field sits after the last one declared above and
    // before the developer fields, as the definition orders them.
    if (!mProfileName.empty()) {
        session.str(mProfileName.c_str(), static_cast<uint8_t>(mProfileName.size() + 1u));
    }
    // Developer fields: what race this was (brief 10.1).
    ok = session.u8(track.raceFormat)
        .u8(track.roxzoneMode)
        .u8(track.completed)
        .u16(track.runDistanceM)
        // X Energy: 0xFF is UInt8's invalid value, so "none" needs no special case.
        .u8(track.energyStart)
        .u8(track.energyEnd)
        .u8(track.readiness)
        .write() && ok;

    ok = mFit->data(L_ACTIVITY)
        .u32(unixToFitTimestamp(track.timestamp))
        .u32(static_cast<uint32_t>(track.duration * 1000))
        .u32(unixToFitTimestamp(epochToLocal(track.timestamp)))
        .u16(1)
        .write() && ok;

    const bool finishOk = mFit->finish();
    if (!finishOk) {
        LOG_ERROR("Failed to finalize FIT file\n");
    }
    ok = finishOk && mFit->ok() && ok;
    mFit.reset();

    if (mFile) {
        ok = mFile->flush() && ok;
        ok = mFile->close() && ok;
    } else {
        ok = false;
    }

    // The .fit is durably finished on disk: drop the recovery marker so the
    // next boot does not treat this activity as interrupted.
    if (ok) {
        mMarker.remove();
    }

    // FIT durability IS the save-success contract: the kernel auto-registers the
    // .fit the moment its FileGuard::close() fires (and recoverInterrupted()
    // re-registers after a crash), so once `ok` is true the activity is never
    // orphaned. The .json summary is auxiliary/best-effort — recovery cannot
    // rebuild it — so a summary-only failure must NOT suppress registration.
    // Attempt it ONLY when the FIT is durable (ok): with ok == false the marker
    // is kept for next-boot recovery / the FIT is invalid, so a .json sidecar
    // would misrepresent a non-durable activity. Log on failure; the return
    // value is gated on FIT durability regardless.
    if (ok && !saveSummary(track)) {
        LOG_ERROR("Activity summary (.json) save failed; FIT is durable and registered\n");
    }
    return ok;
}

void ActivityWriter::discard()
{
    mFit.reset();
    mMarker.remove();
    if (!mFile) {
        return;
    }
    if (mFile->isOpen()) {
        mFile->close();
    }
    mFile->remove();
    mFile.reset();
}

void ActivityWriter::addMessageEvent(std::time_t t, fit::EventType type)
{
    mFit->data(L_EVENT)
        .u32(unixToFitTimestamp(t))
        .u8(static_cast<uint8_t>(fit::Event::Timer))
        .u8(static_cast<uint8_t>(type))
        .write();
}

bool ActivityWriter::recoverInterrupted()
{
    // All marker I/O + FitWriter::recover() orchestration lives in the shared
    // SDK::Fit::RecordingMarker. Recovery needs no sibling .json to register a
    // recovered activity (the kernel's activity registry tracks .fit files
    // only), so this is pure wiring.
    const auto result = mMarker.recover();
    if (result.recovered) {
        LOG_INFO("Recovery: finalized interrupted activity [%s]\n", result.path.c_str());
    }
    return result.recovered;
}

bool ActivityWriter::createAndOpenFile(std::time_t utc)
{
    char buff[256]{};
    std::tm localTime{};
#if WIN32
    localtime_s(&localTime, &utc);
#else
    localtime_r(&utc, &localTime);
#endif

    int len = snprintf(buff, sizeof(buff), "%s/%04u%02u/", mPath,
                       localTime.tm_year + 1900, localTime.tm_mon + 1);
    if (len <= 0 || !mKernel.fs.mkdir(buff)) {
        LOG_ERROR("Failed to create dir [%s]\n", buff);
        return false;
    }

    snprintf(&buff[len], sizeof(buff) - len, "activity_%04u%02u%02uT%02u%02u%02u.fit",
        localTime.tm_year + 1900, localTime.tm_mon + 1, localTime.tm_mday,
        localTime.tm_hour, localTime.tm_min, localTime.tm_sec);

    mFile = mKernel.fs.file(buff);
    if (!mFile || !mFile->open(true, true)) {
        LOG_ERROR("Failed to create file [%s]\n", buff);
        mFile.reset();
        return false;
    }

    return true;
}

bool ActivityWriter::saveSummary(const TrackData& track)
{
    if (!mFile) {
        return false;
    }
    char buff[256]{};
    size_t nameLen = strlen(mFile->getPath());
    snprintf(buff, sizeof(buff), "%.*s%s", static_cast<int>(nameLen - 3), mFile->getPath(), "json");

    mFile->setPath(buff);

    if (!mFile->open(true, true)) {
        LOG_ERROR("Failed to open activity summary [%s]\n", buff);
        mFile.reset();
        return false;
    }

    SDK::JsonStreamWriter writer(mFile.get());
    writer.startMap();
    writer.add("time_start", static_cast<uint32_t>(track.timeStart));
    writer.add("duration", static_cast<uint32_t>(track.duration));
    writer.add("hr_avg", track.hrAvg);
    writer.add("activity_type", "race");
    writer.endMap();

    const bool ok = mFile->flush();
    return mFile->close() && ok;
}

std::time_t ActivityWriter::tm2epoch(const struct tm* tm)
{
    int y = tm->tm_year + 1900;
    int m = tm->tm_mon + 1;
    int d = tm->tm_mday;
    if (m <= 2) { y -= 1; m += 12; }
    int64_t  era = (y >= 0 ? y : y - 399) / 400;
    uint32_t yoe = (uint32_t)(y - era * 400);
    uint32_t doy = (153 * (m - 3) + 2) / 5 + d - 1;
    uint32_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    int64_t days = era * 146097 + (int64_t)doe - 719468;
    int64_t secs = days * 86400 + tm->tm_hour * 3600 + tm->tm_min * 60 + tm->tm_sec;
    return (std::time_t)secs;
}

std::time_t ActivityWriter::epochToLocal(std::time_t utc)
{
    std::tm localTime{};
#if WIN32
    localtime_s(&localTime, &utc);
#else
    localtime_r(&utc, &localTime);
#endif
    return tm2epoch(&localTime);
}

uint32_t ActivityWriter::unixToFitTimestamp(std::time_t unixTimestamp)
{
    const std::time_t FIT_EPOCH_OFFSET = 631065600;
    return static_cast<uint32_t>(unixTimestamp - FIT_EPOCH_OFFSET);
}
