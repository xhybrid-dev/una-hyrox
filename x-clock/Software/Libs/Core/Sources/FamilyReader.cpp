#include "FamilyReader.hpp"

#include <cstring>
#include <new>

namespace HybridClock
{

using SDK::Interface::IFileSystem;

FileText readText(IFileSystem& fs, const char* path, char* buf, size_t cap)
{
    FileText r;
    if (buf != nullptr && cap > 0) {
        buf[0] = '\0';
    }
    if (path == nullptr || buf == nullptr || cap < 2) {
        return r;
    }
    r.exists = fs.exist(path);
    if (!r.exists) {
        return r;
    }
    IFileSystem::ObjectInfo info {};
    const bool haveInfo = fs.objectInfo(path, info);
    auto file = fs.file(path);
    if (!file || !file->open(false, false)) {
        return r;
    }
    size_t got = 0;
    const bool ok = file->read(buf, cap - 1, got);
    file->close();
    if (!ok || got > cap - 1) {
        buf[0] = '\0';
        return r;
    }
    buf[got] = '\0';
    r.len    = got;
    // A file bigger than the buffer was cut: never parse half of one.
    r.truncated = haveInfo && info.size > got;
    r.ok        = !r.truncated;
    if (r.truncated) {
        buf[0] = '\0';
        r.len  = 0;
    }
    return r;
}

void readFamily(IFileSystem& fs, char* scratch, size_t cap, int32_t today, FamilyData& out)
{
    // Rebuilt in place: a FamilyData is several kilobytes, and a temporary would sit on the service's small stack.
    out.~FamilyData();
    new (&out) FamilyData();

    // Streak's week first: its projector takes each app's file as it is read.
    HybridXLink::StreakNow now;
    bool haveNow = false;
    {
        const FileText t = readText(fs, HybridXLink::kStreakNowPath, scratch, cap);
        out.streakFound  = t.exists;
        if (t.ok && HybridXLink::decodeStreakNow(scratch, t.len, now)) {
            haveNow         = true;
            out.streakRead  = true;
            out.minMinutes  = now.minMinutes;
            out.scope       = now.scope;
        }
    }
    const bool project = haveNow && today >= 0;

    // The projector is the larger part of the stack here (about 1.5 KB); built once, in this scope.
    HybridXLink::StreakProjector projector(now, project ? today : 0);

    HybridXLink::ActivityFile file;
    for (uint8_t i = 0; i < HybridXLink::kSlotCount; ++i) {
        const FileText t = readText(fs, HybridXLink::kSlotPaths[i], scratch, cap);
        if (!t.exists) {
            continue;
        }
        ++out.actFound;
        if (!t.ok || !HybridXLink::decode(scratch, t.len, file)) {
            continue;
        }
        ++out.actRead;
        if (project) {
            projector.add(file);
        }
        for (uint8_t k = 0; k < file.count && out.entryCount < FamilyData::kMaxEntries; ++k) {
            out.entries[out.entryCount++] = file.entries[k];
        }
    }
    if (project) {
        out.streak = projector.result();
        Streak::LoadFigures f;
        if (projector.loadFigures(f)) {
            out.hasFigures = true;
            out.figures    = f;
        }
    }

    {
        const FileText t = readText(fs, XTraining::TodayFile::kPath, scratch, cap);
        out.planFound    = t.exists;
        if (t.ok && XTraining::TodayFile::read(scratch, t.len, out.plan)) {
            out.hasPlan = true;
        }
    }
    {
        const FileText t = readText(fs, RunVo2::Glance::kSharedFile, scratch, cap);
        out.vo2Found     = t.exists;
        if (t.ok && RunVo2::Glance::makeView(scratch, t.len, out.vo2)) {
            out.vo2Ok = true;
            uint32_t utc = 0;
            if (vo2RunUtc(scratch, t.len, utc)) {
                out.vo2RunUtc = utc;
            }
        }
    }
    {
        // X Energy (F5): taken as it stands; whether it is fresh is judged when the face is built.
        const FileText t = readText(fs, HybridXLink::kEnergyNowPath, scratch, cap);
        out.energyFound  = t.exists;
        if (t.ok && HybridXLink::decodeEnergyNow(scratch, t.len, out.energy)) {
            out.energyRead = true;
        }
    }
}

void applyFamily(const FamilyData& d, uint32_t nowUtc, FaceInputs& in)
{
    in.entries    = d.entries;
    in.entryCount = d.entryCount;
    in.streak     = d.streak;
    in.hasFigures = d.hasFigures;
    in.figures    = d.figures;
    in.minMinutes = d.minMinutes;
    in.scope      = d.scope;
    in.plan       = d.hasPlan ? &d.plan : nullptr;
    in.vo2Ok      = d.vo2Ok;
    in.vo2        = d.vo2;
    in.vo2AgeSec  = ageSeconds(nowUtc, d.vo2RunUtc);
    in.energy     = d.energyRead ? &d.energy : nullptr;
    in.nowUtc     = nowUtc;
}

} // namespace HybridClock
