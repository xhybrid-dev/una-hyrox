/**
 ******************************************************************************
 * @file    FaceScreen.cpp
 * @brief   Hybrid Clock's screen (see the header).
 ******************************************************************************
 */

#include "gui/screens/FaceScreen.hpp"

#include <cstdio>

#include "SDK/GUI/LVGL/Draw.hpp"

#include "gui/Assets.hpp"
#include "gui/Palette.hpp"

namespace Draw = SDK::LVGL::Draw;
using namespace HybridClock;

namespace
{
// ---- the rim: the week, Monday at twelve o'clock ---------------------------------------------------
constexpr int32_t kOuter   = 114;   ///< the outer edge of the bars and the track (the disc is 120)
constexpr int32_t kBarMax  = 10;    ///< a high day's bar
constexpr int32_t kBarLow  = 5;     ///< a low day's
constexpr int32_t kTrackW  = 2;     ///< the hairline under every day
constexpr int32_t kMoveOut = 102;   ///< the watch's own movement, a hairline inside
constexpr int32_t kMoveW   = 2;
constexpr int32_t kTodayR  = 117;   ///< today's white mark, outside the rim
constexpr int32_t kTodayW  = 3;
constexpr int32_t kGap     = 3;     ///< degrees either side of a day
constexpr int32_t dayStart(int32_t i) { return (i * 360) / 7 + kGap; }
constexpr int32_t dayEnd(int32_t i) { return ((i + 1) * 360) / 7 - kGap; }

// ---- the middle ------------------------------------------------------------------------------------
// Heights are the top of each label's box. The time font's box starts at its digits' top, so the digits
// run kTimeY to about kTimeY + 41; Anton 32's capitals start about 4 px below its box top.
constexpr int32_t kDateY   = 40;    ///< the weekday and date (Space Grotesk Medium 14, tracked)
constexpr int32_t kTimeY   = 62;    ///< the time (Space Grotesk Bold 56)
constexpr int32_t kHourRightColon = 105;   ///< with a colon: the hours end here, the minutes start at kMinLeftColon
constexpr int32_t kMinLeftColon   = 135;
constexpr int32_t kHourRightX     = 98;    ///< with the X (37 px wide) between them
constexpr int32_t kMinLeftX       = 142;
constexpr int32_t kXTop    = 71;    ///< the X image is 28 tall: centred on the digits
constexpr int32_t kXWidth  = 37;
constexpr int32_t kHeadY   = 112;   ///< the headline (Anton 32)
constexpr int32_t kLineY   = 144;   ///< the line under it (Space Grotesk Medium 16)

// ---- the bottom ------------------------------------------------------------------------------------
constexpr int32_t kBandY   = 170;
constexpr int32_t kBandW   = 26;    ///< four zones of kBandW, a gap of kBandGap between: 113 px, centred
constexpr int32_t kBandGap = 3;
constexpr int32_t kBandX   = (240 - (4 * kBandW + 3 * kBandGap)) / 2;
constexpr int32_t kBandH   = 3;
constexpr int32_t kVo2Y    = 178;   ///< the VO2max row: its figure, then its trend, centred together
constexpr int32_t kBarW    = 3;
constexpr int32_t kBarStep = 4;
constexpr int32_t kBarMaxH = 12;
constexpr int32_t kVo2Gap  = 6;     ///< between the figure and the bars

const char* const kWeekday[7]  = {"MON", "TUE", "WED", "THU", "FRI", "SAT", "SUN"};
const char* const kMonthName[12] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};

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

    mDate = Draw::label(mRoot, &sg_medium_14, "", 40, kDateY, 160, LV_TEXT_ALIGN_CENTER, Palette::kSilver);
    lv_obj_set_style_text_letter_space(mDate, 2, LV_PART_MAIN);

    mHour  = Draw::label(mRoot, &sg_bold_56, "--", 0, kTimeY, kHourRightColon, LV_TEXT_ALIGN_RIGHT, Palette::kWhite);
    mMin   = Draw::label(mRoot, &sg_bold_56, "--", kMinLeftColon, kTimeY, 240 - kMinLeftColon, LV_TEXT_ALIGN_LEFT,
                         Palette::kWhite);
    mColon = Draw::label(mRoot, &sg_bold_56, ":", kHourRightColon, kTimeY, kMinLeftColon - kHourRightColon,
                         LV_TEXT_ALIGN_CENTER, Palette::kWhite);
    mX     = Draw::imageTinted(mRoot, &img_xmark_28, (240 - kXWidth) / 2, kXTop, Palette::kYellow);
    Draw::setHidden(mX, true);
    mAmPm  = Draw::label(mRoot, &sg_medium_14, "", 190, kTimeY + 28, 40, LV_TEXT_ALIGN_LEFT, Palette::kSilver);

    mHead = Draw::label(mRoot, &anton_32, "", 20, kHeadY, 200, LV_TEXT_ALIGN_CENTER, Palette::kWhite);
    mLine = Draw::label(mRoot, &sg_medium_16, "", 40, kLineY, 160, LV_TEXT_ALIGN_CENTER, Palette::kSilver);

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
    // The wake flourish arrives with the live service (step 3).
}

void FaceScreen::draw()
{
    const ClockData& c = mModel.clock();
    const FaceView&  v = mModel.view();
    const bool night   = v.night != 0;
    drawRim(v, night);
    drawTime(c, v, night);
    drawBottom(v, night);
}

void FaceScreen::drawRim(const FaceView& v, bool night)
{
    for (int32_t i = 0; i < kDays; ++i) {
        const bool planned = ((v.planned >> i) & 1u) != 0;
        Draw::setArcColor(mTrack[i], planned ? Palette::kSilver : Palette::kSlate);

        const uint8_t lv = v.level[i];
        if (lv == static_cast<uint8_t>(Level::None) || v.fill[i] == 0) {
            Draw::setHidden(mBar[i], true);
        } else {
            const bool high    = lv == static_cast<uint8_t>(Level::High);
            const int32_t span = dayEnd(i) - dayStart(i);
            int32_t end        = dayStart(i) + (span * v.fill[i] + 50) / 100;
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
    if (c.valid) {
        if (c.is12h) {
            const unsigned h12 = c.hour % 12u == 0 ? 12u : c.hour % 12u;
            std::snprintf(h, sizeof(h), "%u", h12);
            lv_label_set_text(mAmPm, c.hour >= 12 ? "PM" : "AM");
        } else {
            std::snprintf(h, sizeof(h), "%02u", static_cast<unsigned>(c.hour));
            lv_label_set_text(mAmPm, "");
        }
        std::snprintf(m, sizeof(m), "%02u", static_cast<unsigned>(c.minute));
        const unsigned wd = c.wday % 7u, mo = (c.month + 11u) % 12u;
        if (c.monthFirst) {
            std::snprintf(d, sizeof(d), "%s %s %u", kWeekday[wd], kMonthName[mo], static_cast<unsigned>(c.mday));
        } else {
            std::snprintf(d, sizeof(d), "%s %u %s", kWeekday[wd], static_cast<unsigned>(c.mday), kMonthName[mo]);
        }
    } else {
        std::snprintf(h, sizeof(h), "--");
        std::snprintf(m, sizeof(m), "--");
        d[0] = '\0';
        lv_label_set_text(mAmPm, "");
    }
    lv_label_set_text(mHour, h);
    lv_label_set_text(mMin, m);
    lv_label_set_text(mDate, d);
    lv_obj_set_style_text_color(mHour, Draw::rgb(ink), LV_PART_MAIN);
    lv_obj_set_style_text_color(mMin, Draw::rgb(ink), LV_PART_MAIN);
    lv_obj_set_style_text_color(mColon, Draw::rgb(ink), LV_PART_MAIN);
    lv_obj_set_style_text_color(mDate, Draw::rgb(night ? Palette::kSlate : Palette::kSilver), LV_PART_MAIN);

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
