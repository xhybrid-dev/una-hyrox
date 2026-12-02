#include "ActivityScore.hpp"

namespace HybridClock
{

bool isGymSport(HybridXLink::Sport s)
{
    return s == HybridXLink::Sport::Strength || s == HybridXLink::Sport::Workout || s == HybridXLink::Sport::Hybrid;
}

uint32_t sessionScore(const HybridXLink::Entry& e, const FaceConfig& cfg)
{
    uint32_t score = e.load;
    if (isGymSport(e.sport)) {
        // minutes x floor, rounded: durationSec / 60 x floorX10 / 10 = durationSec x floorX10 / 600
        const uint64_t floorPts = (static_cast<uint64_t>(e.durationSec) * cfg.floorX10 + 300u) / 600u;
        if (floorPts > score) {
            score = static_cast<uint32_t>(floorPts > 0xFFFFu ? 0xFFFFu : floorPts);
        }
    }
    return score;
}

int32_t localDay(const HybridXLink::Entry& e)
{
    return static_cast<int32_t>(e.localStart() / 86400u);
}

uint32_t dayScore(const HybridXLink::Entry* entries, size_t count, int32_t day, const FaceConfig& cfg)
{
    uint32_t sum = 0;
    for (size_t i = 0; i < count; ++i) {
        if (localDay(entries[i]) == day) {
            sum += sessionScore(entries[i], cfg);
        }
    }
    return sum;
}

Thresholds thresholds(uint32_t fitnessX100, const FaceConfig& cfg)
{
    const uint64_t fit = fitnessX100 < kFitnessFloorX100 ? kFitnessFloorX100 : fitnessX100;
    Thresholds t;
    // points = fitness x multiple: (fitX100 / 100) x (multX100 / 100) = fitX100 x multX100 / 10000, rounded
    t.high = static_cast<uint32_t>((fit * cfg.highX100 + 5000u) / 10000u);
    t.low  = static_cast<uint32_t>((fit * cfg.lowX100 + 5000u) / 10000u);
    if (t.low < 1) {
        t.low = 1;
    }
    if (t.high <= t.low) {
        t.high = t.low + 1;
    }
    return t;
}

Grade gradeDay(uint32_t score, const Thresholds& t)
{
    Grade g;
    if (score < t.low) {
        return g;   // none
    }
    if (score >= t.high) {
        g.level = Level::High;
        g.fill  = 100;
        return g;
    }
    g.level = Level::Low;
    uint32_t f = (score * 100u + t.high / 2u) / t.high;
    g.fill = static_cast<uint8_t>(f < kMinFill ? kMinFill : (f > 99u ? 99u : f));
    return g;
}

} // namespace HybridClock
