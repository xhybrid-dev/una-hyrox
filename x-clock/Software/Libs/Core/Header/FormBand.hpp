/**
 ******************************************************************************
 * @file    FormBand.hpp
 * @brief   Form against fitness as the face's four-zone band and its marker.
 *
 * The zones are Streak's own (LoadMath::wordFor), so the face never says what Streak does not:
 *   ease off  form below -30% of fitness   (Streak: Overreaching)
 *   building  -30% up to -10%
 *   steady    within 10%
 *   fresh     above +10%
 * and nothing before the 14-day warm-up (Streak: Learning), or with no load yet. The marker runs
 * across the band's 0..100: every zone is 20 points of form-over-fitness wide, so one line maps
 * -50% to 0 and +30% to 100 (held at the ends), and a zone is a quarter of the band.
 ******************************************************************************
 */

#ifndef HYBRID_CLOCK_FORM_BAND_HPP
#define HYBRID_CLOCK_FORM_BAND_HPP

#include <cstdint>

#include "FaceView.hpp"
#include "LoadHistory.hpp"

namespace HybridClock
{

struct FormBand {
    FormZone zone   = FormZone::Unknown;
    uint8_t  marker = 0;     ///< 0..100 across the band; 0 while Unknown
    int16_t  form   = 0;     ///< whole points of form (fitness - fatigue), for a line of text
};

/// From Streak's figures. @p have is false when Streak has saved no load window.
FormBand formBandFor(bool have, const Streak::LoadFigures& f);

} // namespace HybridClock

#endif // HYBRID_CLOCK_FORM_BAND_HPP
