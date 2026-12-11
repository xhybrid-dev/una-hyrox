/**
 ******************************************************************************
 * @file    Assets.hpp
 * @brief   Declarations of the generated brand fonts and image under assets/ (written by
 *          assets/gen_assets.py: Space Grotesk Bold and Medium, Anton, and the HybridX blade X).
 ******************************************************************************
 */

#ifndef ASSETS_HPP
#define ASSETS_HPP

#include "lvgl.h"

// The generated definitions are C, so the names must not be mangled.
#ifdef __cplusplus
extern "C" {
#endif

LV_FONT_DECLARE(sg_time);        // the time: Space Grotesk Bold, digits and the colon (size: gen_assets.py TIME_PX)
LV_FONT_DECLARE(sg_bold_20);     // emphasis (VO2max's number)
LV_FONT_DECLARE(sg_medium_16);   // the line under the headline
LV_FONT_DECLARE(sg_medium_14);   // the date, small labels
LV_FONT_DECLARE(anton_head);     // the headline: Anton, capitals, digits and punctuation (size: gen_assets.py HEAD_PX)
LV_IMAGE_DECLARE(img_xmark_26);  // the blade X, alpha only, tinted when drawn

#ifdef __cplusplus
} // extern "C"
#endif

#endif // ASSETS_HPP
