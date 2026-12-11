/**
 ******************************************************************************
 * @file    Widgets.hpp
 * @brief   X Energy's drawn pieces, and the SDK's menu, title and button hints
 *          in the app's faces.
 *
 * Each drawn piece is one LVGL object that paints flat shapes in its draw
 * callback (the panel has 64 colours and no blending), so a graph costs no
 * image RAM and only a few objects from the LVGL pool.
 ******************************************************************************
 */

#ifndef XENERGY_WIDGETS_HPP
#define XENERGY_WIDGETS_HPP

#include <cstdint>

#include "lvgl.h"

#include "SDK/GUI/LVGL/Buttons.hpp"
#include "SDK/GUI/LVGL/Title.hpp"
#include "SDK/GUI/LVGL/WheelMenu.hpp"

#include "Commands.hpp"
#include "gui/theme/Theme.hpp"

namespace Widgets
{

using Buttons = SDK::LVGL::Buttons;

/// The SDK's scroll-wheel menu in the app's faces: SemiBold 25 selected, Medium 18 around it,
/// Italic 18 hints (as HybridX Streak).
class Wheel : public SDK::LVGL::WheelMenu
{
public:
    Wheel(lv_obj_t* parent, const Item* items, uint16_t count);
};

/// The SDK's screen title (text over a short rule) in Italic 18.
class Title : public SDK::LVGL::Title
{
public:
    Title(lv_obj_t* parent, const char* text);
};

/// A label in one of the app's faces, tracked by the simulator's text-fit audit (Audit.hpp).
lv_obj_t* text(lv_obj_t* parent, Theme::Font f, const char* t, int32_t x, int32_t y, int32_t w,
               lv_text_align_t align = LV_TEXT_ALIGN_CENTER, uint32_t color = Palette::kText);

/// A row of a list: a name on the left, its value on the right, between x 34 and 206 (clear of
/// the bezel from y 56 to 186). Each may take three quarters of the line; the audit checks the
/// two never touch.
struct Row {
    lv_obj_t* name  = nullptr;
    lv_obj_t* value = nullptr;
    void set(const char* n, const char* v);
};
Row row(lv_obj_t* parent, int32_t y, int32_t x = 34, int32_t w = 172);

/// The last 24 hours of Energy: a line through ten-minute points (0 at the bottom, 100 at the
/// top), broken where there is none, each step in its band's colour, with a dot at now.
class Curve
{
public:
    Curve(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h);
    void set(const uint8_t* points, uint8_t n);

private:
    static void drawCb(lv_event_t* e);
    lv_obj_t* mObj = nullptr;
    uint8_t   mPts[CustomMessage::kCurvePoints] = {};
    uint8_t   mN = 0;
    int32_t   mW = 0;
    int32_t   mH = 0;
};

/// Bars (or dots joined by a line), oldest first, on a scale from @p floor to @p top, with an
/// optional guide line (the need, the normal). A 0 value is a gap.
class Bars
{
public:
    enum class Style : uint8_t { Bars, Dots };
    static constexpr uint8_t kMax = 14;

    Bars(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h);
    void set(const uint16_t* values, uint8_t n, uint16_t floor, uint16_t top, uint16_t guide, Style style,
             uint32_t color);
    /// The bar or dot centre of item @p i (for labels under it).
    int32_t centreX(uint8_t i) const;

private:
    static void drawCb(lv_event_t* e);
    lv_obj_t* mObj = nullptr;
    uint16_t  mV[kMax] = {};
    uint8_t   mN = 0;
    uint16_t  mFloor = 0;
    uint16_t  mTop = 1;
    uint16_t  mGuide = 0;
    Style     mStyle = Style::Bars;
    uint32_t  mColor = Palette::kText;
    int32_t   mX = 0;
    int32_t   mW = 0;
    int32_t   mH = 0;
};

} // namespace Widgets

#endif // XENERGY_WIDGETS_HPP
