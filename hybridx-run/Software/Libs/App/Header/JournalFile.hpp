/**
 ******************************************************************************
 * @file    JournalFile.hpp
 * @brief   HybridX Run: the files behind "Resume later" (docs/NOTES.md, "Resume later").
 *
 * In the app's own folder, never the activity folder (nothing here is a `.fit`):
 *   Journal/run.bin   the codec's header, then its records (RunJournal.hpp)
 *   Journal/park.bin  the header again, with the time the run was parked; its
 *                     presence IS "parked" (written last, with SafeFile)
 *   Journal/run.new   the journal being rewritten while a parked run replays
 *
 * A run's journal is written from its start (so nothing is lost if the app is
 * stopped), buffered and flushed every kFlushSec. Parking flushes it and writes
 * park.bin. A replay reads run.bin and writes every record it applies to
 * run.new, which then replaces run.bin: the second life of a run continues the
 * same journal without ever appending to or seeking in a file.
 *
 * A write that fails stops the journal (failed() is true) and never touches the
 * run: such a run simply cannot be parked.
 ******************************************************************************
 */

#ifndef RUN_JOURNAL_FILE_HPP
#define RUN_JOURNAL_FILE_HPP

#include <cstddef>
#include <cstdint>
#include <memory>

#include "RunJournal.hpp"
#include "SDK/Interfaces/IFileSystem.hpp"

namespace RunVo2
{

class JournalFile
{
public:
    explicit JournalFile(SDK::Interface::IFileSystem& fs) : mFs(fs) {}

    /// Start a run's journal (replaces any old one, parked or not).
    bool begin(const Journal::Header& header);
    /// Add one record. Buffered; a failed write stops the journal.
    void add(const Journal::Event& e);
    /// Write the buffer out. Called every kFlushSec and before parking.
    void flush();
    /// Write the buffer, close, and mark the run parked at @p parkedUtc.
    bool park(uint32_t parkedUtc);
    /// The run ended (saved or discarded): the files go.
    void end();

    bool active() const { return mFile != nullptr; }
    bool failed() const { return mFailed; }

    // -- Reopening -----------------------------------------------------------

    /// Is a run parked? Fills @p header from park.bin when run.bin is there too.
    bool parked(Journal::Header& header);
    /// Open run.bin for replay (skips its header, which is read into @p header),
    /// and start run.new, which then holds every record read.
    bool beginReplay(Journal::Header& header);
    /// The next record; false at the end or at a torn tail. Does not write it to run.new.
    bool next(Journal::Event& e);
    /// Journal one record the replay applied (into run.new).
    void rewrite(const Journal::Event& e);
    /// The replay finished: run.new becomes the journal and the run is no
    /// longer parked. The file stays open for the run's records from here on.
    bool finishReplay();
    /// The replay was abandoned (app stopped): run.new goes; the parked run stays.
    void abortReplay();

    static constexpr uint32_t kFlushSec = 30;
    static constexpr size_t   kBufBytes = 512;

private:
    static constexpr const char* kDir  = "Journal";
    static constexpr const char* kRun  = "Journal/run.bin";
    static constexpr const char* kPark = "Journal/park.bin";
    static constexpr const char* kNew  = "Journal/run.new";

    bool openNew(const char* path, const Journal::Header& header);
    bool writeOut(const uint8_t* p, size_t n);
    bool fill();

    SDK::Interface::IFileSystem&          mFs;
    std::unique_ptr<SDK::Interface::IFile> mFile;      ///< the journal being written
    std::unique_ptr<SDK::Interface::IFile> mRead;      ///< run.bin during a replay
    Journal::Header                       mHeader{};
    bool                                  mFailed = false;
    bool                                  mReplayOut = false;   ///< mFile is run.new

    uint8_t mBuf[kBufBytes];
    size_t  mBufLen = 0;

    // Reading: a small window over run.bin.
    uint8_t mIn[kBufBytes];
    size_t  mInPos = 0;
    size_t  mInLen = 0;
    bool    mInEof = false;
};

} // namespace RunVo2

#endif // RUN_JOURNAL_FILE_HPP
