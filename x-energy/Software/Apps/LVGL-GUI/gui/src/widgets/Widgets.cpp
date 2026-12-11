/**
 ******************************************************************************
 * @file    Widgets.cpp
 * @brief   X Energy's drawn pieces (see the header).
 ******************************************************************************
 */

#include "gui/widgets/Widgets.hpp"

#include "gui/Audit.hpp"

namespace Widgets
{

namespace
{
SDK::LVGL::WheelMenu::Fonts wheelFonts()
{
    return {Theme::font(Theme::Font::SemiBold25), Theme::font(Theme::Font::Medium18),
            Theme::font(Theme::Font::Italic18)};
}

struct Canvas {
    lv_layer_t* layer;
    int32_t     ox;
    int32_t     oy;

    static Canvas of(lv_event_t* e)
    {
        auto* obj = static_cast<lv_obj_t*>(lv_event_get_current_target(e));
        lv_area_t a;
        lv_obj_get_coords(obj, &a);
        return {lv_event_get_layer(e), a.x1, a.y1};
    }
};

void line(const Canvas& c, int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t width, uint32_t color)
{
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.color = Theme::rgb(color);
    d.opa = LV_OPA_COVER;
    d.width = width;
    d.round_start = 1;
    d.round_end = 1;
    d.p1 = {static_cast<lv_value_precise_t>(c.ox + x1), static_cast<lv_value_precise_t>(c.oy + y1)};
    d.p2 = {static_cast<lv_value_precise_t>(c.ox + x2), static_cast<lv_value_precise_t>(c.oy + y2)};
    lv_draw_line(c.layer, &d);
}

void rect(const Canvas& c, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color, int32_t radius = 0)
{
    if (w <= 0 || h <= 0) {
        return;
    }
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = Theme::rgb(color);
    d.bg_opa = LV_OPA_COVER;
    d.radius = radius;
    const lv_area_t a{c.ox + x, c.oy + y, c.ox + x + w - 1, c.oy + y + h - 1};
    lv_draw_rect(c.layer, &d, &a);
}

void disc(const Canvas& c, int32_t cx, int32_t cy, int32_t r, uint32_t color)
{
    rect(c, cx - r, cy - r, 2 * r, 2 * r, color, LV_RADIUS_CIRCLE);
}

/// A dashed horizontal line.
void dashes(const Canvas& c, int32_t x, int32_t y, int32_t w, uint32_t color)
{
    for (int32_t at = 0; at < w; at += 6) {
        rect(c, x + at, y, at + 3 <= w ? 3 : w - at, 1, color);
    }
}
} // namespace

Wheel::Wheel(lv_obj_t* parent, const Item* items, uint16_t count)
    : SDK::LVGL::WheelMenu(parent, items, count, wheelFonts())
{
}

Title::Title(lv_obj_t* parent, const char* text)
    : SDK::LVGL::Title(parent, Theme::font(Theme::Font::Italic18), text)
{
}

lv_obj_t* text(lv_obj_t* parent, Theme::Font f, const char* t, int32_t x, int32_t y, int32_t w,
               lv_text_align_t align, uint32_t color)
{
    lv_obj_t* l = Theme::label(parent, f, t, x, y, w, align, color);
    Audit::track(l);
    return l;
}

void Row::set(const char* n, const char* v)
{
    lv_label_set_text(name, n);
    lv_label_set_text(value, v);
}

Row row(lv_obj_t* parent, int32_t y, int32_t x, int32_t w)
{
    Row r;
    r.name = text(parent, Theme::Font::Regular16, "", x, y + 1, w * 3 / 4, LV_TEXT_ALIGN_LEFT, Palette::kTextSoft);
    r.value = text(parent, Theme::Font::Medium18, "", x + w / 4, y, w - w / 4, LV_TEXT_ALIGN_RIGHT);
    return r;
}

// --- Curve -------------------------------------------------------------------

Curve::Curve(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h)
    : mW(w)
    , mH(h)
{
    mObj = Theme::container(parent, x, y, w, h);
    lv_obj_add_event_cb(mObj, &Curve::drawCb, LV_EVENT_DRAW_MAIN, this);
}

void Curve::set(const uint8_t* points, uint8_t n)
{
    mN = n > CustomMessage::kCurvePoints ? CustomMessage::kCurvePoints : n;
    for (uint8_t i = 0; i < mN; ++i) {
        mPts[i] = points[i];
    }
    lv_obj_invalidate(mObj);
}

void Curve::drawCb(lv_event_t* e)
{
    auto* self = static_cast<Curve*>(lv_event_get_user_data(e));
    if (self->mN == 0) {
        return;   // nothing yet: no axes either
    }
    const Canvas c = Canvas::of(e);
    const int32_t inner = self->mH - 4;   // room for the dot
    auto yOf = [&](uint8_t v) { return 2 + inner - (static_cast<int32_t>(v > 100 ? 100 : v) * inner) / 100; };
    auto xOf = [&](uint8_t i) {
        return self->mN > 1 ? 2 + (static_cast<int32_t>(i) * (self->mW - 5)) / (self->mN - 1) : self->mW / 2;
    };
    // The floor and the middle, faintly.
    dashes(c, 0, yOf(50), self->mW, Palette::kDim);
    rect(c, 0, self->mH - 1, self->mW, 1, Palette::kDim);
    int last = -1;
    for (uint8_t i = 0; i < self->mN; ++i) {
        const uint8_t v = self->mPts[i];
        if (v == CustomMessage::kNoPoint) {
            last = -1;
            continue;
        }
        if (last >= 0) {
            line(c, xOf(static_cast<uint8_t>(last)), yOf(self->mPts[last]), xOf(i), yOf(v), 2, Palette::energy(v));
        }
        last = i;
    }
    if (last >= 0) {
        disc(c, xOf(static_cast<uint8_t>(last)), yOf(self->mPts[last]), 3, Palette::energy(self->mPts[last]));
    }
}

// --- Bars --------------------------------------------------------------------

Bars::Bars(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h)
    : mX(x)
    , mW(w)
    , mH(h)
{
    mObj = Theme::container(parent, x, y, w, h);
    lv_obj_add_event_cb(mObj, &Bars::drawCb, LV_EVENT_DRAW_MAIN, this);
}

void Bars::set(const uint16_t* values, uint8_t n, uint16_t floor, uint16_t top, uint16_t guide, Style style,
               uint32_t color)
{
    mN = n > kMax ? kMax : n;
    for (uint8_t i = 0; i < mN; ++i) {
        mV[i] = values[i];
    }
    mFloor = floor;
    mTop = top > floor ? top : static_cast<uint16_t>(floor + 1);
    mGuide = guide;
    mStyle = style;
    mColor = color;
    lv_obj_invalidate(mObj);
}

int32_t Bars::centreX(uint8_t i) const
{
    if (mN == 0) {
        return mX + mW / 2;
    }
    const int32_t pitch = mW / mN;
    return mX + (mW - pitch * mN) / 2 + pitch * i + pitch / 2;
}

void Bars::drawCb(lv_event_t* e)
{
    auto* self = static_cast<Bars*>(lv_event_get_user_data(e));
    const Canvas c = Canvas::of(e);
    if (self->mN == 0) {
        return;
    }
    const int32_t span = self->mTop - self->mFloor;
    auto hOf = [&](uint16_t v) {
        const int32_t above = v > self->mFloor ? (v < self->mTop ? v - self->mFloor : span) : 0;
        return (above * (self->mH - 4)) / span;
    };
    const int32_t pitch = self->mW / self->mN;
    const int32_t left = (self->mW - pitch * self->mN) / 2;
    const int32_t barW = pitch > 6 ? pitch - (pitch > 12 ? 4 : 2) : pitch;
    rect(c, 0, self->mH - 1, self->mW, 1, Palette::kDim);
    int32_t lastX = -1, lastY = 0;
    for (uint8_t i = 0; i < self->mN; ++i) {
        const uint16_t v = self->mV[i];
        const int32_t cx = left + pitch * i + pitch / 2;
        if (v == 0) {
            lastX = -1;
            continue;
        }
        const int32_t h = hOf(v);
        if (self->mStyle == Style::Bars) {
            rect(c, cx - barW / 2, self->mH - 1 - (h > 1 ? h : 1), barW, h > 1 ? h : 1, self->mColor);
        } else {
            const int32_t y = self->mH - 3 - h;
            if (lastX >= 0) {
                line(c, lastX, lastY, cx, y, 2, self->mColor);
            }
            disc(c, cx, y, 3, self->mColor);
            lastX = cx;
            lastY = y;
        }
    }
    if (self->mGuide > self->mFloor) {
        const int32_t y = self->mStyle == Style::Bars ? self->mH - 1 - hOf(self->mGuide) : self->mH - 3 - hOf(self->mGuide);
        dashes(c, 0, y, self->mW, Palette::kText);
    }
}

} // namespace Widgets
