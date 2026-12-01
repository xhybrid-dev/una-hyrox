/**
 ******************************************************************************
 * @file    FaceConfig.hpp
 * @brief   Hybrid Clock's settings, from face.txt in the face's own folder (put there over USB;
 *          read at start and at midnight). Until the store phase gives them a phone page, this is
 *          how the activity-level rule is adjusted (Jon, 2 December 2026: "an adjustable approach").
 *
 * One setting a line, "key = value", case-insensitive keys, anything else ignored:
 *     high   = 3.0     a day scores "high" at this many times Streak's fitness figure (1.0 to 10.0)
 *     low    = 0.25    ... and "low" from this many times (0.05 up to just under high)
 *     floor  = 1.5     points a minute that a gym session (X Workout's strength, circuit and free
 *                      kinds) counts at least, since its heart rate understates it (0 to 5.0)
 *     light  = on      on, off or auto (auto: on for an odd local day, as the probe's light.txt did)
 *     light_ms = 3000  how long a raise lights the screen, 1000 to 10000
 *     quiet  = 22-6    the hours with no light, "from-to" (equal means none)
 * A bad value keeps that setting's default.
 ******************************************************************************
 */

#ifndef HYBRID_CLOCK_FACE_CONFIG_HPP
#define HYBRID_CLOCK_FACE_CONFIG_HPP

#include <cstddef>
#include <cstdint>

#include "LightPolicy.hpp"

namespace HybridClock
{

struct FaceConfig {
    uint16_t    highX100 = 300;   ///< times fitness, hundredths
    uint16_t    lowX100  = 25;
    uint16_t    floorX10 = 15;    ///< points a minute, tenths
    LightConfig light;            ///< the face lights on every raise (the probe alternated days to measure; the face does not)

    FaceConfig() { light.setting = LightSetting::On; }
};

/// The defaults when there is no file; a file may set any of them.
FaceConfig parseFaceText(const char* text, size_t len);

} // namespace HybridClock

#endif // HYBRID_CLOCK_FACE_CONFIG_HPP
