/**
 ******************************************************************************
 * @file    Theme.hpp
 * @brief   X Energy's fonts and palette, plus the SDK's drawing helpers.
 *
 * The palette is semantic: screens ask for Palette::kSleep, not a colour, so the
 * look is defined in exactly one place (the fonts are HybridX Streak's). Every
 * value is one of the SDK's 64 display colours (SDK/GUI/Color.hpp), so it
 * renders exactly: the panel keeps two bits per channel.
 ******************************************************************************
 */

#ifndef XENERGY_THEME_HPP
#define XENERGY_THEME_HPP

#include <cstdint>

#include "lvgl.h"

#include "EnergyNow.hpp"   // Energy's levels (the Link copy)

#include "SDK/GUI/Color.hpp"
#include "SDK/GUI/LVGL/Draw.hpp"

namespace Palette
{
using namespace SDK::GUI::Color;

// Every colour is on the panel's grid (each channel 00, 40, 80 or C0): 64 colours, no blending.
constexpr uint32_t kText       = WHITE;
constexpr uint32_t kTextSoft   = GRAY;
constexpr uint32_t kDim        = GRAY_DARK;     ///< tracks, rules, the need line's dashes
// Energy's five levels (hybridx-link's energyLevel; Jon, 11 December 2026).
constexpr uint32_t kFull       = LIME_SOFT;     ///< Fully charged: Energy 80 and over
constexpr uint32_t kEnergised  = CYAN;          ///< 60 to 79
constexpr uint32_t kBalanced   = CYAN_LIGHT;    ///< 40 to 59
constexpr uint32_t kLow        = YELLOW_DARK;   ///< Low: 20 to 39 (amber)
constexpr uint32_t kDrained    = ORANGE_DARK;   ///< under 20
constexpr uint32_t kSleep      = PERIWINKLE;    ///< asleep, time asleep
constexpr uint32_t kNap        = CORNFLOWER;
constexpr uint32_t kRest       = TEAL;
constexpr uint32_t kRaised     = SALMON;        ///< raised heart rate at rest (never "stress")
constexpr uint32_t kHeart      = ROSE_DARK;     ///< the sleeping heart rate trend
constexpr uint32_t kAccent     = YELLOW_DARK;   ///< selection, as the UNA apps' amber

/// Energy's colour, by the same levels as its word (Text::energyWord).
constexpr uint32_t energy(uint8_t e)
{
    constexpr uint32_t kByLevel[HybridXLink::kEnergyLevelCount] = {kDrained, kLow, kBalanced, kEnergised, kFull};
    return kByLevel[HybridXLink::energyLevel(e)];
}
/// Readiness's colour: the same bands.
constexpr uint32_t readiness(uint8_t r)
{
    return energy(r);
}
} // namespace Palette

namespace Theme
{

enum class Font : uint8_t {
    Italic18,
    Medium18,
    Regular14,
    Regular16,
    SemiBold20,
    SemiBold25,
    SemiBold30,
    SemiBold60,   ///< digits only
};

const lv_font_t* font(Font f);

using SDK::LVGL::Draw::rgb;
using SDK::LVGL::Draw::init;
using SDK::LVGL::Draw::applyScreen;
using SDK::LVGL::Draw::setHidden;
using SDK::LVGL::Draw::container;
using SDK::LVGL::Draw::label;
using SDK::LVGL::Draw::box;
using SDK::LVGL::Draw::imageTinted;
using SDK::LVGL::Draw::dot;
using SDK::LVGL::Draw::arc;
using SDK::LVGL::Draw::setArc;
using SDK::LVGL::Draw::setArcColor;

/// Draw::label() with one of the app's faces.
inline lv_obj_t* label(lv_obj_t* parent, Font f, const char* text,
                       int32_t x, int32_t y, int32_t w,
                       lv_text_align_t align = LV_TEXT_ALIGN_CENTER,
                       uint32_t color = SDK::GUI::Color::WHITE)
{
    return SDK::LVGL::Draw::label(parent, font(f), text, x, y, w, align, color);
}

/// Change a label's face.
inline void setFont(lv_obj_t* label, Font f)
{
    lv_obj_set_style_text_font(label, font(f), LV_PART_MAIN);
}

/// Recolour a label.
inline void setColor(lv_obj_t* label, uint32_t color)
{
    lv_obj_set_style_text_color(label, rgb(color), LV_PART_MAIN);
}

} // namespace Theme

#endif // XENERGY_THEME_HPP
