/**
 ******************************************************************************
 * @file    FaceScreen.cpp
 * @brief   Hybrid Clock's screen (see the header).
 ******************************************************************************
 */

#include "gui/screens/FaceScreen.hpp"

#include <cstdio>

#include "SDK/GUI/LVGL/Draw.hpp"

#include "FaceText.hpp"

#include "gui/Assets.hpp"
#include "gui/Layout.hpp"
#include "gui/Palette.hpp"

namespace Draw = SDK::LVGL::Draw;
using namespace HybridClock;

using namespace Layout;

namespace
{
uint32_t zoneColour(int zone, bool night)
{
    uint32_t c = Palette::kSlate;
    switch (zone) {
        case 0: c = Palette::kOrange; break;
        case 1: c = Palette::kOlive;  break;
        case 2: c = Palette::kYellow; break;
        default: c = Palette::kGreen; break;
    }
    return night ? Palette::dim(c) : c;
}
} // namespace

FaceScreen::FaceScreen(Model& model)
    : mModel(model)
{
    mRoot = lv_obj_create(nullptr);
    Draw::applyScreen(mRoot);
    const int32_t cx = SDK::LVGL::kCx, cy = SDK::LVGL::kCy;

    // Radii are centre-line: Draw::arc sizes the widget to radius + (width + 1) / 2, so a bar made at the
    // widest width keeps its outer edge when its width is narrowed later.
    for (int32_t i = 0; i < kDays; ++i) {
        mTrack[i] = Draw::arc(mRoot, cx, cy, kOuter - (kTrackW + 1) / 2, kTrackW, dayStart(i), dayEnd(i),
                              Palette::kSlate, false);
        mBar[i]   = Draw::arc(mRoot, cx, cy, kOuter - (kBarMax + 1) / 2, kBarMax, dayStart(i), dayEnd(i),
                              Palette::kYellow, false);
        mMove[i]  = Draw::arc(mRoot, cx, cy, kMoveOut - (kMoveW + 1) / 2, kMoveW, dayStart(i), dayEnd(i),
                              Palette::kTeal, false);
        Draw::setHidden(mBar[i], true);
        Draw::setHidden(mMove[i], true);
    }
    mToday = Draw::arc(mRoot, cx, cy, kTodayR, kTodayW, dayStart(0), dayEnd(0), Palette::kWhite, false);
    Draw::setHidden(mToday, true);

    mDate = Draw::label(mRoot, &sg_medium_14, "", kDateX, kDateY, kDateW, LV_TEXT_ALIGN_CENTER, Palette::kWhite);
    lv_obj_set_style_text_letter_space(mDate, 2, LV_PART_MAIN);

    mHour  = Draw::label(mRoot, &sg_time, "--", 0, kTimeY, kHourRightColon, LV_TEXT_ALIGN_RIGHT, Palette::kWhite);
    mMin   = Draw::label(mRoot, &sg_time, "--", kMinLeftColon, kTimeY, 240 - kMinLeftColon, LV_TEXT_ALIGN_LEFT,
                         Palette::kWhite);
    mColon = Draw::label(mRoot, &sg_time, ":", kHourRightColon, kTimeY, kMinLeftColon - kHourRightColon,
                         LV_TEXT_ALIGN_CENTER, Palette::kWhite);
    lv_obj_set_style_text_letter_space(mHour, kTimeLetterSpace, LV_PART_MAIN);
    lv_obj_set_style_text_letter_space(mMin, kTimeLetterSpace, LV_PART_MAIN);
    lv_obj_set_style_text_letter_space(mColon, kTimeLetterSpace, LV_PART_MAIN);
    mX     = Draw::imageTinted(mRoot, &img_xmark_26, (240 - kXWidth) / 2, kXTop, Palette::kYellow);
    Draw::setHidden(mX, true);
    mAmPm  = Draw::label(mRoot, &sg_medium_14, "", kAmPmX, kAmPmY, kAmPmW, LV_TEXT_ALIGN_CENTER, Palette::kSilver);

    mHead = Draw::label(mRoot, &anton_head, "", kHeadX, kHeadY, kHeadW, LV_TEXT_ALIGN_CENTER, Palette::kWhite);
    mLine = Draw::label(mRoot, &sg_medium_16, "", kLineX, kLineY, kLineW, LV_TEXT_ALIGN_CENTER, Palette::kSilver);

    for (int32_t z = 0; z < 4; ++z) {
        mBand[z] = Draw::box(mRoot, kBandX + z * (kBandW + kBandGap), kBandY, kBandW, kBandH, Palette::kSlate, 0);
        Draw::setHidden(mBand[z], true);
    }
    mMarker = Draw::box(mRoot, kBandX, kBandY - 4, 2, 11, Palette::kWhite, 0);
    Draw::setHidden(mMarker, true);

    mVo2 = Draw::label(mRoot, &sg_medium_14, "", 40, kVo2Y, 80, LV_TEXT_ALIGN_LEFT, Palette::kSilver);
    Draw::setHidden(mVo2, true);
    for (uint8_t i = 0; i < kTrendMax; ++i) {
        mTrend[i] = Draw::box(mRoot, 150, kVo2Y + 16, kBarW, 2, Palette::kTeal, 0);
        Draw::setHidden(mTrend[i], true);
    }

    // X Energy (F5): the gauge at six o'clock, and the morning row in the VO2max row's place.
    mGaugeTrack = Draw::arc(mRoot, cx, cy, kGaugeR, kGaugeW, kGaugeRight, kGaugeLeft, Palette::kSlate, false);
    mGaugeFill  = Draw::arc(mRoot, cx, cy, kGaugeR, kGaugeW, kGaugeRight, kGaugeLeft, Palette::kFull, false);
    Draw::setHidden(mGaugeTrack, true);
    Draw::setHidden(mGaugeFill, true);
    mReady   = Draw::label(mRoot, &sg_medium_14, "", kLineX, kVo2Y, 40, LV_TEXT_ALIGN_LEFT, Palette::kSilver);
    mMorning = Draw::label(mRoot, &sg_medium_14, "", kLineX, kVo2Y, kLineW, LV_TEXT_ALIGN_LEFT, Palette::kSilver);
    Draw::setHidden(mReady, true);
    Draw::setHidden(mMorning, true);

    mModel.bind(this);
    draw();
}

FaceScreen::~FaceScreen()
{
    mModel.bind(nullptr);
    lv_obj_delete(mRoot);
}

void FaceScreen::onChanged()
{
    draw();
}

void FaceScreen::onWake()
{
    mWake = 0;
    drawRim(mModel.view(), mModel.view().night != 0);
}

void FaceScreen::onFrame()
{
    if (mWake < 0) {
        return;
    }
    ++mWake;
    if (mWake > kWakeFrames) {
        mWake = -1;   // done: the rim is whole again (the draw below puts every bar at its full length)
    }
    drawRim(mModel.view(), mModel.view().night != 0);
}

void FaceScreen::draw()
{
    const ClockData& c = mModel.clock();
    const FaceView&  v = mModel.view();
    const bool night   = v.night != 0;
    drawRim(v, night);
    drawTime(c, v, night);
    drawBottom(v, night);
    drawEnergy(v, night);
}

void FaceScreen::drawEnergy(const FaceView& v, bool night)
{
    const bool gauge = v.energy <= 100;
    Draw::setHidden(mGaugeTrack, !gauge);
    if (!gauge || v.energyShown == 0 || v.energy == 0) {
        Draw::setHidden(mGaugeFill, true);
    } else {
        // From the left end towards the right, in proportion to Energy; at least a degree so 1 still shows.
        int32_t span = (2 * kGaugeHalf * v.energy + 50) / 100;
        span = span < 1 ? 1 : span;
        Draw::setArc(mGaugeFill, kGaugeLeft - span, kGaugeLeft);
        const uint32_t col = Palette::energy(v.energy);
        Draw::setArcColor(mGaugeFill, night ? Palette::dim(col) : col);
        Draw::setHidden(mGaugeFill, false);
    }
    if (gauge) {
        Draw::setArcColor(mGaugeTrack, night ? Palette::dim(Palette::kSlate) : Palette::kSlate);
    }
}

void FaceScreen::drawRim(const FaceView& v, bool night)
{
    for (int32_t i = 0; i < kDays; ++i) {
        const bool planned = ((v.planned >> i) & 1u) != 0;
        Draw::setArcColor(mTrack[i], planned ? Palette::kSilver : Palette::kSlate);

        // The flourish: each day's bar grows over four frames, a frame after the day before it.
        int32_t progress = 100;
        if (mWake >= 0) {
            progress = (mWake - i) * 25;
            progress = progress < 0 ? 0 : (progress > 100 ? 100 : progress);
        }
        const uint8_t lv = v.level[i];
        if (lv == static_cast<uint8_t>(Level::None) || v.fill[i] == 0 || progress == 0) {
            Draw::setHidden(mBar[i], true);
        } else {
            const bool high    = lv == static_cast<uint8_t>(Level::High);
            const int32_t span = dayEnd(i) - dayStart(i);
            int32_t end        = dayStart(i) + (span * v.fill[i] * progress + 5000) / 10000;
            if (end <= dayStart(i)) {
                end = dayStart(i) + 1;
            }
            lv_obj_set_style_arc_width(mBar[i], high ? kBarMax : kBarLow, LV_PART_MAIN);
            uint32_t col = high ? Palette::kYellow : Palette::kOlive;
            Draw::setArcColor(mBar[i], night ? Palette::dim(col) : col);
            Draw::setArc(mBar[i], dayStart(i), end);
            Draw::setHidden(mBar[i], false);
        }

        if (v.move[i] == 0) {
            Draw::setHidden(mMove[i], true);
        } else {
            const int32_t span = dayEnd(i) - dayStart(i);
            int32_t end        = dayStart(i) + (span * v.move[i] + 50) / 100;
            if (end <= dayStart(i)) {
                end = dayStart(i) + 1;
            }
            Draw::setArcColor(mMove[i], night ? Palette::kTealD : Palette::kTeal);
            Draw::setArc(mMove[i], dayStart(i), end);
            Draw::setHidden(mMove[i], false);
        }
    }
    if (v.today >= 0 && v.today < kDays) {
        Draw::setArc(mToday, dayStart(v.today), dayEnd(v.today));
        Draw::setArcColor(mToday, night ? Palette::kSilver : Palette::kWhite);
        Draw::setHidden(mToday, false);
    } else {
        Draw::setHidden(mToday, true);
    }
}

void FaceScreen::drawTime(const ClockData& c, const FaceView& v, bool night)
{
    const uint32_t ink = night ? Palette::kSilver : Palette::kWhite;
    char h[8], m[8], d[24];
    const char* ampm = "";
    timeText(c, h, sizeof(h), m, sizeof(m), &ampm);
    dateText(c, d, sizeof(d));
    lv_label_set_text(mAmPm, ampm);
    lv_label_set_text(mHour, h);
    lv_label_set_text(mMin, m);
    lv_label_set_text(mDate, d);
    lv_obj_set_style_text_color(mHour, Draw::rgb(ink), LV_PART_MAIN);
    lv_obj_set_style_text_color(mMin, Draw::rgb(ink), LV_PART_MAIN);
    lv_obj_set_style_text_color(mColon, Draw::rgb(ink), LV_PART_MAIN);
    lv_obj_set_style_text_color(mDate, Draw::rgb(night ? Palette::kSilver : Palette::kWhite), LV_PART_MAIN);   // bright: Jon, 2 Dec

    // The colon turns into the blade X once a session has counted today, and the digits close in round it.
    const bool x = v.trained != 0;
    Draw::setHidden(mX, !x);
    Draw::setHidden(mColon, x);
    const int32_t hourRight = x ? kHourRightX : kHourRightColon;
    const int32_t minLeft   = x ? kMinLeftX : kMinLeftColon;
    lv_obj_set_width(mHour, hourRight);
    lv_obj_set_pos(mMin, minLeft, kTimeY);
    lv_obj_set_width(mMin, 240 - minLeft);
    if (x) {
        Draw::tint(mX, night ? Palette::dim(Palette::kYellow) : Palette::kYellow);
    }

    lv_label_set_text(mHead, v.head);
    lv_obj_set_style_text_color(mHead, Draw::rgb(Palette::tone(v.tone, night)), LV_PART_MAIN);
    lv_label_set_text(mLine, v.line);
    lv_obj_set_style_text_color(mLine, Draw::rgb(night ? Palette::kSlate : Palette::kSilver), LV_PART_MAIN);
}

void FaceScreen::drawBottom(const FaceView& v, bool night)
{
    const bool haveForm = v.formZone >= 0 && v.formZone < 4;
    for (int32_t z = 0; z < 4; ++z) {
        Draw::setHidden(mBand[z], !haveForm);
        if (haveForm) {
            lv_obj_set_style_bg_color(mBand[z], Draw::rgb(z == v.formZone ? zoneColour(z, night) : Palette::kSlate),
                                      LV_PART_MAIN);
        }
    }
    Draw::setHidden(mMarker, !haveForm);
    if (haveForm) {
        const int32_t total = 4 * kBandW + 3 * kBandGap;
        lv_obj_set_pos(mMarker, kBandX + (total * v.formMarker) / 100 - 1, kBandY - 4);
    }

    // On a morning with X Energy (F5) the bottom row is the night's sleep instead of the VO2max.
    if (v.bottom == static_cast<uint8_t>(BottomRow::Morning)) {
        // Readiness in its level's colour, then the night in silver, the pair centred on the disc.
        char a[8], b[kLineChars];
        morningParts(v, a, sizeof(a), b, sizeof(b));
        lv_point_t sa{0, 0}, sb{0, 0};
        lv_text_get_size(&sa, a, &sg_medium_14, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        lv_text_get_size(&sb, b, &sg_medium_14, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        const int32_t left = (240 - (sa.x + sb.x)) / 2;
        lv_label_set_text(mReady, a);
        lv_label_set_text(mMorning, b);
        lv_obj_set_pos(mReady, left, kVo2Y);
        lv_obj_set_width(mReady, sa.x + 2);
        lv_obj_set_pos(mMorning, left + sa.x, kVo2Y);
        lv_obj_set_width(mMorning, sb.x + 2);
        const uint32_t readyInk = Palette::energy(v.readiness);
        lv_obj_set_style_text_color(mReady, Draw::rgb(night ? Palette::dim(readyInk) : readyInk), LV_PART_MAIN);
        lv_obj_set_style_text_color(mMorning, Draw::rgb(night ? Palette::kSlate : Palette::kSilver), LV_PART_MAIN);
        Draw::setHidden(mReady, a[0] == '\0');
        Draw::setHidden(mMorning, b[0] == '\0');
        Draw::setHidden(mVo2, true);
        for (uint8_t i = 0; i < kTrendMax; ++i) {
            Draw::setHidden(mTrend[i], true);
        }
        return;
    }
    Draw::setHidden(mReady, true);
    Draw::setHidden(mMorning, true);

    // The VO2max row: "VO2 50.7" in yellow if it rose since the run before (orange if it fell), then its trend,
    // the pair centred on the disc.
    if (v.vo2x10 > 0) {
        char t[16];
        std::snprintf(t, sizeof(t), "VO2 %d.%d", v.vo2x10 / 10, v.vo2x10 % 10);
        lv_label_set_text(mVo2, t);
        uint32_t ink = Palette::kSilver;
        if (v.vo2delta10 > 0) {
            ink = Palette::kYellow;
        } else if (v.vo2delta10 < 0) {
            ink = Palette::kOrange;
        }
        lv_obj_set_style_text_color(mVo2, Draw::rgb(night ? Palette::dim(ink) : ink), LV_PART_MAIN);
        lv_point_t size;
        lv_text_get_size(&size, t, &sg_medium_14, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        const int32_t bars  = v.trendCount > 8 ? 8 : v.trendCount;
        const int32_t total = size.x + (bars > 0 ? kVo2Gap + bars * kBarStep - (kBarStep - kBarW) : 0);
        const int32_t left  = (240 - total) / 2;
        lv_obj_set_pos(mVo2, left, kVo2Y);
        lv_obj_set_width(mVo2, size.x + 2);
        Draw::setHidden(mVo2, false);
        const int32_t base = kVo2Y + 16;
        for (uint8_t i = 0; i < kTrendMax; ++i) {
            if (i < bars) {
                // the last `bars` points of the trend, oldest on the left
                const uint8_t src = static_cast<uint8_t>(v.trendCount - bars + i);
                const int32_t h   = (v.trend[src] * kBarMaxH + 19) / 20;
                lv_obj_set_pos(mTrend[i], left + size.x + kVo2Gap + i * kBarStep, base - h);
                lv_obj_set_size(mTrend[i], kBarW, h);
                lv_obj_set_style_bg_color(mTrend[i], Draw::rgb(night ? Palette::kTealD : Palette::kTeal), LV_PART_MAIN);
                Draw::setHidden(mTrend[i], false);
            } else {
                Draw::setHidden(mTrend[i], true);
            }
        }
    } else {
        Draw::setHidden(mVo2, true);
        for (uint8_t i = 0; i < kTrendMax; ++i) {
            Draw::setHidden(mTrend[i], true);
        }
    }
}
