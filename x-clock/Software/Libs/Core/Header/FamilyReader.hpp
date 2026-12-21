/**
 ******************************************************************************
 * @file    FamilyReader.hpp
 * @brief   Reads the family's shared files into what the face needs: every app's activity summary (the
 *          six fixed names, never a listing), Streak's week and training load, X Training's plan and X
 *          Run's VO2max. Pure of the kernel: it talks to IFileSystem, which the host tests fill with an
 *          in-memory tree.
 *
 * What Streak's Gate 0 found on the watch shapes it: exist() comes first (open() of a missing path may
 * report success), every file is read whole into one scratch buffer and a file that does not fit is
 * refused rather than parsed cut, and every decoder range-checks, so a bad file reads as no data and
 * never a crash. Files the family has not written (an app not installed) are simply absent.
 ******************************************************************************
 */

#ifndef HYBRID_CLOCK_FAMILY_READER_HPP
#define HYBRID_CLOCK_FAMILY_READER_HPP

#include <cstddef>
#include <cstdint>

#include "ActivityLink.hpp"
#include "FaceBuilder.hpp"
#include "EnergyNow.hpp"
#include "GlanceView.hpp"
#include "LoadHistory.hpp"
#include "StreakNow.hpp"
#include "TodayFile.hpp"

#include "SDK/Interfaces/IFileSystem.hpp"

namespace HybridClock
{

/// The scratch the reader needs: the largest of the files it reads, and the NUL.
inline constexpr size_t kFamilyScratch = 1664;
static_assert(kFamilyScratch > XTraining::TodayFile::kMaxJsonBytes, "the plan is the largest file");
static_assert(kFamilyScratch > HybridXLink::kMaxBytes, "an activity summary must fit");
static_assert(kFamilyScratch > HybridXLink::kStreakNowMaxBytes, "streak_now.json must fit");
static_assert(kFamilyScratch > HybridXLink::kEnergyNowMaxBytes, "energy_now.json must fit");

struct FamilyData {
    static constexpr size_t kMaxEntries = static_cast<size_t>(HybridXLink::kSlotCount) * HybridXLink::kMaxEntries;

    HybridXLink::Entry entries[kMaxEntries] = {};
    size_t             entryCount = 0;

    HybridXLink::StreakLine streak;
    uint8_t                 minMinutes = 0;
    uint8_t                 scope      = HybridXLink::kScopeAny;
    bool                    hasFigures = false;
    Streak::LoadFigures     figures;

    bool                 hasPlan = false;
    XTraining::TodayData plan;

    bool                 vo2Ok = false;
    RunVo2::Glance::View vo2;
    uint32_t             vo2RunUtc = 0;

    bool                  energyRead = false;   ///< energy_now.json decoded (fresh or not)
    HybridXLink::EnergyNow energy;

    // What was there, for the log.
    uint8_t actFound   = 0;   ///< activity summaries that exist
    uint8_t actRead    = 0;   ///< ... and decoded
    bool    streakFound = false;
    bool    streakRead  = false;
    bool    planFound   = false;
    bool    vo2Found    = false;
    bool    energyFound = false;
};

/// Read everything. @p today is the local day number, or a negative number while the watch has no date (Streak's
/// week cannot be projected then). @p scratch is kFamilyScratch bytes or more.
void readFamily(SDK::Interface::IFileSystem& fs, char* scratch, size_t cap, int32_t today, FamilyData& out);

/// Hand the read data to the builder. @p nowUtc is the watch's UTC (0 if not set), for how old X Run's last run is.
void applyFamily(const FamilyData& d, uint32_t nowUtc, FaceInputs& in);

/// A file read whole into @p buf (NUL-terminated).
struct FileText {
    bool   exists    = false;
    bool   ok        = false;   ///< read, and complete
    bool   truncated = false;
    size_t len       = 0;
};
FileText readText(SDK::Interface::IFileSystem& fs, const char* path, char* buf, size_t cap);

} // namespace HybridClock

#endif // HYBRID_CLOCK_FAMILY_READER_HPP
