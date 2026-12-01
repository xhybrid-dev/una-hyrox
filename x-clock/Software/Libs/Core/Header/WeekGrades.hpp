/**
 * @file    WeekGrades.hpp
 * @brief   The rim: this week's seven days graded (none, low, high), their movement hairline, and which
 *          future days have a session planned in X Training.
 *
 * The week is Monday to Sunday, as Streak's and the plan's are. Days after today are blank, today is
 * graded as far as it has gone (a session finished an hour ago counts), and a planned day is a day
 * from today on that X Training has a session for that is still to come.
 */

#ifndef HYBRID_CLOCK_WEEK_GRADES_HPP
#define HYBRID_CLOCK_WEEK_GRADES_HPP

#include <cstddef>
#include <cstdint>

#include "ActivityScore.hpp"
#include "DayHistory.hpp"
#include "FaceConfig.hpp"
#include "FaceView.hpp"
#include "TodayFile.hpp"

namespace HybridClock
{

/// Fill level[], fill[], move[] and planned of @p v for the week that contains @p today (a local day number).
/// @p plan is null when X Training is not installed or has no file.
void gradeWeek(FaceView& v, int32_t today, const HybridXLink::Entry* entries, size_t entryCount, const FaceConfig& cfg,
               const Thresholds& t, const DayHistory& history, const XTraining::TodayData* plan);

} // namespace HybridClock

#endif // HYBRID_CLOCK_WEEK_GRADES_HPP
