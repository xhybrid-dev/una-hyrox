/**
 ******************************************************************************
 * @file    JournalFile.cpp
 * @brief   HybridX Run: the files behind "Resume later" (see the header).
 ******************************************************************************
 */

#include "JournalFile.hpp"

#include <cstdio>
#include <cstring>

#include "SafeFile.hpp"

namespace RunVo2
{

using namespace Journal;

bool JournalFile::openNew(const char* path, const Header& header)
{
    mFile.reset();
    mBufLen = 0;
    mFailed = false;
    if (!mFs.mkdir(kDir)) {
        mFailed = true;
        return false;
    }
    mFile = mFs.file(path);
    if (!mFile || !mFile->open(true, true)) {   // truncates: only ever a run's own file
        mFile.reset();
        mFailed = true;
        return false;
    }
    mHeader = header;
    uint8_t h[kHeaderBytes];
    encodeHeader(header, h);
    size_t written = 0;
    if (!mFile->write(reinterpret_cast<const char*>(h), kHeaderBytes, written) || written != kHeaderBytes) {
        mFile->close();
        mFile.reset();
        mFailed = true;
        return false;
    }
    return true;
}

bool JournalFile::begin(const Header& header)
{
    abortReplay();
    mFs.remove(kPark);   // a new run is not a parked one
    mRead.reset();
    mReplayOut = false;
    return openNew(kRun, header);
}

bool JournalFile::writeOut(const uint8_t* p, size_t n)
{
    if (!mFile || mFailed) {
        return false;
    }
    size_t written = 0;
    if (!mFile->write(reinterpret_cast<const char*>(p), n, written) || written != n) {
        // A full or failing disk must not touch the run: stop journalling it.
        mFailed = true;
        mFile->close();
        mFile.reset();
        return false;
    }
    return true;
}

void JournalFile::add(const Event& e)
{
    if (!mFile || mFailed) {
        return;
    }
    if (mBufLen + kMaxRecordBytes > kBufBytes) {
        flush();
        if (mFailed) {
            return;
        }
    }
    mBufLen += encode(e, mBuf + mBufLen, kBufBytes - mBufLen);
}

void JournalFile::flush()
{
    if (!mFile || mFailed) {
        return;
    }
    if (mBufLen > 0) {
        const size_t n = mBufLen;
        mBufLen = 0;
        if (!writeOut(mBuf, n)) {
            return;
        }
    }
    if (!mFile->flush()) {
        mFailed = true;
    }
}

bool JournalFile::park(uint32_t parkedUtc)
{
    flush();
    if (!mFile || mFailed || mReplayOut) {
        return false;
    }
    mFile->close();
    mFile.reset();

    Header h = mHeader;
    h.parkedUtc = parkedUtc;
    uint8_t buf[kHeaderBytes];
    encodeHeader(h, buf);
    // Last, and atomic: the run is parked only once this exists.
    return SafeFile::write(mFs, kPark, reinterpret_cast<const char*>(buf), kHeaderBytes);
}

void JournalFile::end()
{
    if (mFile) {
        mFile->close();
        mFile.reset();
    }
    mRead.reset();
    mBufLen = 0;
    mReplayOut = false;
    mFailed = false;
    mFs.remove(kRun);
    mFs.remove(kNew);
    mFs.remove(kPark);
    char bak[48];
    std::snprintf(bak, sizeof(bak), "%s.bak", kPark);
    mFs.remove(bak);
}

bool JournalFile::parked(Header& header)
{
    char buf[kHeaderBytes + 8];
    size_t n = SafeFile::read(mFs, kPark, false, buf, sizeof(buf));
    if (n < kHeaderBytes) {
        n = SafeFile::read(mFs, kPark, true, buf, sizeof(buf));
    }
    if (n < kHeaderBytes || !decodeHeader(reinterpret_cast<const uint8_t*>(buf), n, header)) {
        return false;
    }
    // A crash between removing run.bin and renaming run.new (finishReplay) leaves
    // the journal under its new name: it is the run.
    if (!mFs.exist(kRun) && mFs.exist(kNew)) {
        mFs.rename(kNew, kRun);
    }
    return header.parkedUtc != 0 && mFs.exist(kRun);
}

bool JournalFile::fill()
{
    if (mInEof || !mRead) {
        return false;
    }
    // Keep what is left of a record split across the window.
    const size_t left = mInLen - mInPos;
    if (left > 0 && mInPos > 0) {
        std::memmove(mIn, mIn + mInPos, left);
    }
    mInPos = 0;
    mInLen = left;
    size_t got = 0;
    if (!mRead->read(reinterpret_cast<char*>(mIn + mInLen), kBufBytes - mInLen, got) || got == 0) {
        mInEof = true;
        return false;
    }
    mInLen += got;
    return true;
}

bool JournalFile::beginReplay(Header& header)
{
    mRead = mFs.file(kRun);
    if (!mRead || !mRead->open(false, false)) {
        mRead.reset();
        return false;
    }
    mInPos = mInLen = 0;
    mInEof = false;
    if (!fill() || mInLen < kHeaderBytes || !decodeHeader(mIn, mInLen, header)) {
        mRead.reset();
        return false;
    }
    mInPos = kHeaderBytes;
    // The new journal starts as a copy of the header, no longer parked.
    Header fresh = header;
    fresh.parkedUtc = 0;
    mReplayOut = true;
    if (!openNew(kNew, fresh)) {
        mReplayOut = false;
        mRead.reset();
        return false;
    }
    return true;
}

bool JournalFile::next(Event& e)
{
    for (;;) {
        size_t used = 0;
        const Decode d = decode(mIn + mInPos, mInLen - mInPos, e, used);
        if (d == Decode::Ok) {
            mInPos += used;
            return true;
        }
        if (d == Decode::Bad) {
            return false;
        }
        // NeedMore: read more, or this is a torn tail.
        if (!fill()) {
            return false;
        }
    }
}

void JournalFile::rewrite(const Event& e)
{
    add(e);
}

bool JournalFile::finishReplay()
{
    mRead.reset();
    flush();
    if (!mFile || mFailed) {
        abortReplay();
        return false;
    }
    mFile->close();
    mFile.reset();
    // FAT rename refuses an existing destination: the old journal goes first, and
    // parked() finds run.new if a crash falls between the two steps.
    mFs.remove(kPark);
    mFs.remove(kRun);
    if (!mFs.rename(kNew, kRun)) {
        mFailed = true;
        return false;
    }
    // Carry on writing this run's records after the replayed ones: a second file
    // that is the first, plus what follows. Reopened for write without truncation.
    mFile = mFs.file(kRun);
    if (!mFile || !mFile->open(true, false) || !mFile->seek(mFile->size())) {
        mFile.reset();
        mFailed = true;
        mReplayOut = false;
        return false;
    }
    mReplayOut = false;
    return true;
}

void JournalFile::abortReplay()
{
    if (mReplayOut) {
        if (mFile) {
            mFile->close();
            mFile.reset();
        }
        mFs.remove(kNew);
        mReplayOut = false;
    }
    mRead.reset();
}

} // namespace RunVo2
