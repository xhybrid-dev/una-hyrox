#include "FormBand.hpp"

namespace HybridClock
{

FormBand formBandFor(bool have, const Streak::LoadFigures& f)
{
    FormBand b;
    if (!have) {
        return b;
    }
    const int64_t form = static_cast<int64_t>(f.fitnessX100) - static_cast<int64_t>(f.fatigueX100);
    int64_t whole = form >= 0 ? (form + 50) / 100 : -((-form + 50) / 100);
    whole = whole > 999 ? 999 : (whole < -999 ? -999 : whole);
    b.form = static_cast<int16_t>(whole);
    switch (f.word) {
        case Streak::FormWord::Fresh:         b.zone = FormZone::Fresh; break;
        case Streak::FormWord::Steady:        b.zone = FormZone::Steady; break;
        case Streak::FormWord::Building:      b.zone = FormZone::Building; break;
        case Streak::FormWord::Overreaching:  b.zone = FormZone::EaseOff; break;
        default:                              b.zone = FormZone::Unknown; return b;
    }
    // form / fitness in tenths of a per cent: x1000, then the line (r + 50%) x 1.25 clamped to 0..100.
    const int64_t fit = f.fitnessX100 == 0 ? 1 : static_cast<int64_t>(f.fitnessX100);
    int64_t r1000 = form * 1000 / fit;             // tenths of a per cent
    r1000 = r1000 < -500 ? -500 : (r1000 > 300 ? 300 : r1000);
    int64_t m = (r1000 + 500) * 100 / 800;          // 0..100
    // Hold the marker inside its own zone, so rounding never draws it across a boundary.
    int64_t lo = 0, hi = 100;
    switch (b.zone) {
        case FormZone::EaseOff:  lo = 0;  hi = 24;  break;
        case FormZone::Building: lo = 25; hi = 49;  break;
        case FormZone::Steady:   lo = 50; hi = 74;  break;
        default:                 lo = 75; hi = 100; break;
    }
    b.marker = static_cast<uint8_t>(m < lo ? lo : (m > hi ? hi : m));
    return b;
}

} // namespace HybridClock
