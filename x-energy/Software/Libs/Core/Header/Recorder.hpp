/**
 ******************************************************************************
 * @file    Recorder.hpp
 * @brief   X Energy's files (Data/, x-energy/docs/NOTES.md "SL2"): what the
 *          Tracker settles, written as the resident app keeps it.
 *
 * - minutes.bin: the ring of 16-byte records (Record.hpp), ten days. A minute
 *   is written raw when it arrives (every 5 minutes, in a batch), then again
 *   with its final label and Energy once settled. Nothing is deleted or listed.
 * - state.bin: StateCodec, through the caller's safe replace.
 * - nights.csv, days.csv: a line a night and a day, appended.
 * - events.csv: starts, settles, forced settles, write errors, the battery.
 *
 * The file system is the caller's (DataIo): the service's on the watch, stdio in
 * the host tools, so make_watch writes exactly what the app would. Pure, no heap.
 ******************************************************************************
 */

#ifndef XENERGY_RECORDER_HPP
#define XENERGY_RECORDER_HPP

#include <cstddef>
#include <cstdint>

#include "History.hpp"
#include "Record.hpp"
#include "StateCodec.hpp"
#include "Tracker.hpp"

namespace XEnergy
{

namespace DataPath
{
constexpr const char* kRing     = "Data/minutes.bin";
constexpr const char* kState    = "Data/state.bin";
constexpr const char* kStateBak = "Data/state.bin.bak";   ///< SafeFile's previous copy
constexpr const char* kNights   = "Data/nights.csv";
constexpr const char* kDays     = "Data/days.csv";
constexpr const char* kCheckIns = "Data/checkins.csv";
constexpr const char* kEvents   = "Data/events.csv";
} // namespace DataPath

extern const char* const kEventsCsvHeader;
extern const char* const kCheckInsCsvHeader;

/// The file system, as the recorder needs it.
class DataIo
{
public:
    virtual ~DataIo() = default;
    /// Writes at @p offset, creating the file (and the folder) if need be.
    virtual bool writeAt(const char* path, uint32_t offset, const uint8_t* data, size_t len) = 0;
    /// False if the file is not there or shorter.
    virtual bool readAt(const char* path, uint32_t offset, uint8_t* data, size_t len) = 0;
    /// Appends; a new file starts with @p header.
    virtual bool append(const char* path, const char* header, const char* text, size_t len) = 0;
    /// The whole file into @p data; false if it is not there or larger than @p cap.
    virtual bool readAll(const char* path, uint8_t* data, size_t cap, size_t& len) = 0;
    /// Replaces the file so that a reset at any moment leaves the old or the new one
    /// (the service: X Run's SafeFile, tmp then bak then the file).
    virtual bool replace(const char* path, const uint8_t* data, size_t len) = 0;
};

class Recorder : public TrackerSink
{
public:
    explicit Recorder(DataIo& io) : mIo(io) {}

    /// The ring's header, if the file is new or not ours (then it starts again, empty).
    /// Returns false on a write error.
    bool openRing();

    /// A new minute, as it arrived: written raw with the next flush.
    void minuteAdded(const Minute& m);
    /// Writes what is waiting: raw minutes, settled ones, CSV lines, events. False on an error
    /// (logged as an event, and retried with the next flush).
    bool flush();

    /// state.bin from the tracker's state, the history and the app's values.
    bool saveState(const TrackerState& t, const AppExtras& x);
    /// Reads state.bin (into the history as well); if it is missing or damaged, the previous
    /// copy the service's safe replace keeps (state.bin.bak). Returns the primary's answer when
    /// neither is good.
    StateLoad loadState(TrackerState& t, AppExtras& x);

    /// A line in events.csv: "utc,event,detail".
    void event(uint32_t utc, const char* kind, int32_t a = 0, int32_t b = 0);
    /// A line in checkins.csv.
    bool checkIn(const CheckIn& c);

    /// Reads the ring's record for @p utc; false if that slot is not that minute.
    bool readMinute(uint32_t utc, Stored& out);

    /// The regularity states (Morning.hpp: stateOf) of local day @p day, 1440 of them from
    /// midnight, from the ring's settled minutes; unknown where there is none. @p offsetMin is
    /// local minus UTC (tzOffsetMin of a recent minute): the ring is read two hours either side
    /// of the day, for a clock change. Flush first. Returns the minutes found.
    size_t dayStates(int32_t day, int16_t offsetMin, uint8_t* states);

    const History& history() const { return mHistory; }
    uint32_t writeErrors() const { return mErrors; }

    // TrackerSink
    void minuteSettled(const Minute& m, Label label, int32_t energy) override;
    void nightSettled(const NightRecord& r) override;
    void daySettled(const DayRecord& r) override;
    void forced(uint32_t fromUtc, uint32_t toUtc) override;

private:
    static constexpr size_t kRawMax     = 16;    ///< more than the 5 minutes between flushes
    static constexpr size_t kSettledMax = 32;    ///< 512 bytes a write
    static constexpr size_t kEventBuf   = 640;

    bool writeRecords(uint32_t firstUtc, const uint8_t* bytes, size_t count);
    bool flushSettled();
    /// Which file, in events.csv's write_error lines.
    enum : int32_t { kFileRing = 1, kFileState = 2, kFileNights = 3, kFileDays = 4, kFileCheckIns = 5 };
    void error(int32_t file);

    DataIo& mIo;
    History mHistory;

    Minute   mRaw[kRawMax];
    size_t   mRawN = 0;
    uint32_t mLastSettledUtc = 0;

    uint8_t  mSettled[kSettledMax * kRecordBytes];
    size_t   mSettledN = 0;
    uint32_t mSettledFirst = 0;   ///< utc of the first buffered record
    uint32_t mSettledNext  = 0;   ///< the utc a record must have to join the buffer

    char     mEvents[kEventBuf];
    size_t   mEventsLen = 0;
    uint32_t mLastUtc = 0;        ///< for events the recorder logs itself
    uint32_t mErrors = 0;

    uint8_t  mState[kStateMaxBytes];
};

} // namespace XEnergy

#endif // XENERGY_RECORDER_HPP
