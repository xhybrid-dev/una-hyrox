#include "WeekGrades.hpp"

#include "CivilDate.hpp"
#include "FaceClock.hpp"

namespace HybridClock
{

void gradeWeek(FaceView& v, int32_t today, const HybridXLink::Entry* entries, size_t entryCount, const FaceConfig& cfg,
               const Thresholds& t, const DayHistory& history, const XTraining::TodayData* plan)
{
    for (uint8_t i = 0; i < kDays; ++i) {
        v.level[i] = static_cast<uint8_t>(Level::None);
        v.fill[i]  = 0;
        v.move[i]  = 0;
    }
    v.planned = 0;
    const int32_t first = today - weekdayOfDay(today);   // Monday
    for (uint8_t i = 0; i < kDays; ++i) {
        const int32_t day = first + i;
        if (day <= today) {
            const Grade g = gradeDay(dayScore(entries, entryCount, day, cfg), t);
            v.level[i]    = static_cast<uint8_t>(g.level);
            v.fill[i]     = g.fill;
            v.move[i]     = history.moveFill(day);
        }
        if (day >= today && plan != nullptr && plan->plan != 0) {
            const XTraining::TodayDay* d = plan->find(yyyymmdd(day));
            if (d != nullptr && d->kind != XTraining::Kind::Rest && d->status == XTraining::TodayStatus::ToCome &&
                (plan->pausedFrom == 0 || yyyymmdd(day) < plan->pausedFrom)) {
                v.planned = static_cast<uint8_t>(v.planned | (1u << i));
            }
        }
    }
}

} // namespace HybridClock
