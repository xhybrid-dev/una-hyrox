/**
 ******************************************************************************
 * @file    Audit.cpp
 * @brief   The text-fit audit (see the header). Simulator only: the watch build does not compile it.
 *
 * For every row of text the face can show it takes the worst-case strings (every weekday and month, every
 * hour and minute, every headline and line the voice can say, the widest plan rows) and measures each with
 * the real font: the ink's width and the glyphs' real top and bottom. A row passes if
 *   - its text is no wider than the label box it is drawn in (a wider one would be clipped), and
 *   - all four corners of its ink are inside the safe radius (Layout::kSafeRadius) of the disc's centre,
 *     clear of the rim's bars and the movement hairline.
 * Then a worst-case face (12 hour time, the longest date, headline and line) is checked for overlaps between
 * rows: the time, AM/PM, the headline, the line, the VO2 row and the form band.
 ******************************************************************************
 */

#ifdef HYBRIDCLOCK_SIMULATOR

#include "gui/Audit.hpp"

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "lvgl.h"

#include "FaceClock.hpp"
#include "FaceMood.hpp"
#include "FaceText.hpp"
#include "gui/Assets.hpp"
#include "gui/Layout.hpp"

using namespace Layout;

namespace
{
struct Rect {
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;   // [x0, x1) x [y0, y1)
};

struct Ink {
    int  width = 0;             // the text's advance width, as LVGL lays it out (what the label box clips)
    int  left = 0, right = 0;   // the ink's own extent from the text's start (glyph bearings, not advances)
    int  top = 0, bottom = 0;   // from the box's top, ink only
    bool any = false;
    bool missing = false;       // a character the font does not have: LVGL would draw an empty box (a "tofu") in its place
};

Ink measure(const lv_font_t* f, int letterSpace, const std::string& text)
{
    Ink r;
    lv_point_t size;
    lv_text_get_size(&size, text.c_str(), f, letterSpace, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    r.width = size.x;
    const int baseline = f->line_height - f->base_line;
    r.top = 1 << 20;
    r.bottom = -(1 << 20);
    r.left = 1 << 20;
    r.right = -(1 << 20);
    int pen = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        const uint32_t next = i + 1 < text.size() ? static_cast<uint8_t>(text[i + 1]) : 0;
        lv_font_glyph_dsc_t d;
        if (!lv_font_get_glyph_dsc(f, &d, static_cast<uint8_t>(text[i]), next)) {
            r.missing = true;
            continue;
        }
        if (d.is_placeholder) {
            r.missing = true;
        }
        if (d.box_h != 0 && d.box_w != 0) {
            const int bottom = baseline - d.ofs_y;
            const int top    = bottom - static_cast<int>(d.box_h);
            r.top    = top < r.top ? top : r.top;
            r.bottom = bottom > r.bottom ? bottom : r.bottom;
            r.left   = pen + d.ofs_x < r.left ? pen + d.ofs_x : r.left;
            r.right  = pen + d.ofs_x + static_cast<int>(d.box_w) > r.right ? pen + d.ofs_x + static_cast<int>(d.box_w) : r.right;
            r.any    = true;
        }
        pen += static_cast<int>(d.adv_w) + letterSpace;
    }
    return r;
}

/// How far inside the safe radius the text's ink stays, pixel by pixel: the font's own glyph bitmaps, placed as LVGL places
/// them (the pen advances by each glyph's advance, kerning included, plus the letter space). Positive is clear.
double inkMargin(const lv_font_t* f, int letterSpace, const std::string& text, int left, int boxTop)
{
    double worst = 0;
    int pen = left;
    const int baseline = boxTop + f->line_height - f->base_line;
    for (size_t i = 0; i < text.size(); ++i) {
        const uint32_t next = i + 1 < text.size() ? static_cast<uint8_t>(text[i + 1]) : 0;
        lv_font_glyph_dsc_t d;
        if (!lv_font_get_glyph_dsc(f, &d, static_cast<uint8_t>(text[i]), next)) {
            continue;
        }
        if (d.box_w > 0 && d.box_h > 0) {
            lv_draw_buf_t* buf = lv_draw_buf_create(d.box_w, d.box_h, LV_COLOR_FORMAT_A8, LV_STRIDE_AUTO);
            if (buf != nullptr) {
                lv_font_get_glyph_bitmap(&d, buf);
                const uint8_t* px = static_cast<const uint8_t*>(buf->data);
                const int stride  = static_cast<int>(buf->header.stride);
                const int gx = pen + d.ofs_x;
                const int gy = baseline - d.ofs_y - static_cast<int>(d.box_h);
                for (int y = 0; y < static_cast<int>(d.box_h); ++y) {
                    for (int x = 0; x < static_cast<int>(d.box_w); ++x) {
                        if (px[y * stride + x] == 0) {
                            continue;
                        }
                        const double dx = gx + x + 0.5 - 120.0, dy = gy + y + 0.5 - 120.0;
                        const double dist = std::sqrt(dx * dx + dy * dy);
                        worst = dist > worst ? dist : worst;
                    }
                }
                lv_font_glyph_release_draw_data(&d);
                lv_draw_buf_destroy(buf);
            }
        }
        pen += static_cast<int>(d.adv_w) + letterSpace;
    }
    return kSafeRadius - worst;
}

double cornerMargin(const Rect& r)
{
    // the safe radius minus the farthest corner's distance from the disc's centre (120, 120)
    double worst = 0;
    const int xs[2] = {r.x0, r.x1};
    const int ys[2] = {r.y0, r.y1};
    for (int x : xs) {
        for (int y : ys) {
            const double dx = x - 120.0, dy = y - 120.0;
            const double d  = std::sqrt(dx * dx + dy * dy);
            worst = d > worst ? d : worst;
        }
    }
    return kSafeRadius - worst;
}

int  gFail = 0;
int  gRows = 0;
Rect gaugeRect;   // the gauge's bounding box below its ends (set by the gauge check, used in the overlaps)

struct RowSpec {
    const char*          name;
    const lv_font_t*     font;
    int                  letterSpace;
    lv_text_align_t      align;
    int                  boxX, boxW, y;   // the label box: left, width, top
    std::vector<std::string> texts;
    bool                     boxClear = false;   // free text (a plan row from a file): even a clipped, full box must stay inside the disc
};

Rect inkRect(const RowSpec& s, const Ink& k)
{
    Rect r;
    int left = s.boxX;
    if (s.align == LV_TEXT_ALIGN_CENTER) {
        left = s.boxX + (s.boxW - k.width) / 2;
    } else if (s.align == LV_TEXT_ALIGN_RIGHT) {
        left = s.boxX + s.boxW - k.width;
    }
    r.x0 = left + k.left;    // the ink, not the advance
    r.x1 = left + k.right;
    r.y0 = s.y + k.top;
    r.y1 = s.y + k.bottom;
    return r;
}

void audit(const RowSpec& s)
{
    int    widest = -1, tightestIdx = -1;
    double tightest = 1e9;
    std::string widestText, tightText, missingText;
    for (const std::string& t : s.texts) {
        const Ink k = measure(s.font, s.letterSpace, t);
        if (k.missing && missingText.empty()) {
            missingText = t;
        }
        if (!k.any) {
            continue;
        }
        const Rect r = inkRect(s, k);
        const double m = inkMargin(s.font, s.letterSpace, t, r.x0, s.y);
        if (k.width > widest) {
            widest     = k.width;
            widestText = t;
        }
        if (m < tightest) {
            tightest    = m;
            tightText   = t;
            tightestIdx = k.width;
        }
    }
    ++gRows;
    bool fitsBox  = widest <= s.boxW;
    bool fitsDisc = tightest >= 0;
    if (s.boxClear) {
        // the label's whole box, at the height of this font's ink: whatever the text, the clip keeps it in here
        Rect b;
        b.x0 = s.boxX;
        b.x1 = s.boxX + s.boxW;
        b.y0 = s.y + s.font->line_height / 5;
        b.y1 = s.y + s.font->line_height * 4 / 5;
        const double m = cornerMargin(b);
        fitsDisc = fitsDisc && m >= 0;
        std::printf("      %-15s the label box [%d..%d] is %+5.1f px inside the safe radius\n", s.name, b.x0, b.x1, m);
    }
    const bool ok       = fitsBox && fitsDisc && missingText.empty();
    if (!ok) {
        ++gFail;
    }
    if (!missingText.empty()) {
        std::printf("      %-15s FAIL: the font has no glyph for a character of \"%s\"\n", s.name, missingText.c_str());
    }
    std::printf("%s  %-15s %4zu strings  widest %3d px of a %3d px box (\"%s\")  tightest on the disc %+5.1f px (\"%s\", %d px)\n",
                ok ? "PASS" : "FAIL", s.name, s.texts.size(), widest, s.boxW, widestText.c_str(), tightest, tightText.c_str(),
                tightestIdx);
}

std::vector<std::string> numbers(int from, int to, const char* fmt)
{
    std::vector<std::string> v;
    for (int i = from; i <= to; ++i) {
        char b[16];
        std::snprintf(b, sizeof(b), fmt, i);
        v.push_back(b);
    }
    return v;
}

/// A template whose '#' stands for a digit: every digit in every place (tabular digits make 8 the widest, but this does not assume it).
void withDigits(std::vector<std::string>& out, const char* tpl)
{
    bool any = false;
    for (const char* p = tpl; *p; ++p) {
        any = any || *p == '#';
    }
    if (!any) {
        out.push_back(tpl);
        return;
    }
    for (char d = '0'; d <= '9'; ++d) {
        std::string s = tpl;
        for (char& c : s) {
            if (c == '#') {
                c = d;
            }
        }
        out.push_back(s);
    }
}

bool intersects(const Rect& a, const Rect& b, int gap)
{
    return a.x0 < b.x1 + gap && b.x0 < a.x1 + gap && a.y0 < b.y1 + gap && b.y0 < a.y1 + gap;
}

void pairCheck(const char* what, const Rect& a, const Rect& b, int gap = 1)
{
    ++gRows;
    const bool clash = intersects(a, b, gap);
    if (clash) {
        ++gFail;
    }
    std::printf("%s  %-34s [%d..%d x %d..%d] and [%d..%d x %d..%d]\n", clash ? "FAIL" : "PASS", what, a.x0, a.x1, a.y0, a.y1,
                b.x0, b.x1, b.y0, b.y1);
}
} // namespace

int runTextAudit()
{
    using namespace HybridClock;
    std::printf("Hybrid Clock text-fit audit: safe radius %d px, label boxes clip beyond their width\n\n", kSafeRadius);

    // ---- the date: every weekday, month and day, both orders ------------------------------------------
    std::vector<std::string> dates;
    for (uint8_t w = 0; w < 7; ++w) {
        for (uint8_t m = 1; m <= 12; ++m) {
            for (uint8_t d = 1; d <= 31; ++d) {
                for (uint8_t mf = 0; mf < 2; ++mf) {
                    ClockData c;
                    c.valid = 1;
                    c.wday = w;
                    c.month = m;
                    c.mday = d;
                    c.monthFirst = mf;
                    char b[24];
                    dateText(c, b, sizeof(b));
                    dates.push_back(b);
                }
            }
        }
    }
    audit({"date", &sg_medium_14, 2, LV_TEXT_ALIGN_CENTER, kDateX, kDateW, kDateY, dates});

    // ---- the time ---------------------------------------------------------------------------------------
    std::vector<std::string> h24 = numbers(0, 23, "%02d"), h12 = numbers(1, 12, "%d"), mins = numbers(0, 59, "%02d");
    std::vector<std::string> hours = h24;
    hours.insert(hours.end(), h12.begin(), h12.end());
    hours.push_back("--");   // before the first reading from the service
    mins.push_back("--");
    audit({"hours + colon", &sg_time, kTimeLetterSpace, LV_TEXT_ALIGN_RIGHT, 0, kHourRightColon, kTimeY, hours});
    audit({"hours + X", &sg_time, kTimeLetterSpace, LV_TEXT_ALIGN_RIGHT, 0, kHourRightX, kTimeY, hours});
    audit({"minutes + colon", &sg_time, kTimeLetterSpace, LV_TEXT_ALIGN_LEFT, kMinLeftColon, 240 - kMinLeftColon, kTimeY, mins});
    audit({"minutes + X", &sg_time, kTimeLetterSpace, LV_TEXT_ALIGN_LEFT, kMinLeftX, 240 - kMinLeftX, kTimeY, mins});
    audit({"AM / PM", &sg_medium_14, 0, LV_TEXT_ALIGN_CENTER, kAmPmX, kAmPmW, kAmPmY, {"AM", "PM"}});

    // ---- the headline ------------------------------------------------------------------------------------
    std::vector<std::string> heads;
    for (uint8_t k = 0; k < XTraining::kKindCount; ++k) {
        heads.push_back(kindHead(static_cast<XTraining::Kind>(k)));
    }
    for (const char* t : {"CHARGING", "LOW BATTERY", "RACE DAY", "# DAYS OUT", "# DAY OUT", "WORK IS DONE", "ENGINE +#.#", "WEEK COMPLETE",
                          "DONE", "STILL ON", "REST UP", "# TO GO", "FRESH LEGS", "FIRST X", "# OF #", "## OF ##", "### OF ###", "# THIS WEEK",
                          "## THIS WEEK", "# SESSION", "# SESSIONS", "## SESSIONS", "TIME FOR REST"}) {
        withDigits(heads, t);
    }
    audit({"headline", &anton_head, 0, LV_TEXT_ALIGN_CENTER, kHeadX, kHeadW, kHeadY, heads, true});

    // ---- the line under it -------------------------------------------------------------------------------
    std::vector<std::string> lines;
    for (const char* t : {"###%", "Keep it easy.", "Go and enjoy it.", "Focus on recovery", "VO2max, from X Run", "Session logged.",
                          "Rest is training.", "###-week streak", "##### this week", "### of ### this week", "# days left this week",
                          "# day left this week", "Form +###", "this week", "Form +### steady", "Form -### building", "Form +### fresh",
                          "Form -### ease off", "Learning: day ## of 14", "No load yet", "Energy ##, drained"}) {
        withDigits(lines, t);
    }
    {
        // Plan rows go through planLine, which drops the pace when both would be longer than kPlanLineChars.
        struct Row { const char* what; const char* pace; };
        static const Row rows[] = {{"20 min", "4:16/km"}, {"4 x 4 min", "4:18/km"}, {"100 min, 20 fast", "12:34/mi"},
                                   {"10 x 400 m", "1:25/400"}, {"8 x 30 s hills", ""}, {"60 min easy", "5:30/km"},
                                   {"45 min, 10 fast", "4:59/km"}};
        for (const Row& r : rows) {
            XTraining::TodayDay d;
            std::snprintf(d.what, sizeof(d.what), "%s", r.what);
            std::snprintf(d.pace, sizeof(d.pace), "%s", r.pace);
            char b[kLineChars];
            planLine(d, b, sizeof(b));
            lines.push_back(b);
        }
    }
    {
        // "5-week streak" at its widest: five digits
        lines.push_back("65535-week streak");
        lines.push_back("88888-week streak");
        static const char* const wd[7] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
        for (const char* d : wd) {
            for (uint8_t k = 0; k < XTraining::kKindCount; ++k) {
                lines.push_back(std::string("Next: ") + d + " " + kindWord(static_cast<XTraining::Kind>(k)));
            }
        }
    }
    audit({"line", &sg_medium_16, 0, LV_TEXT_ALIGN_CENTER, kLineX, kLineW, kLineY, lines, true});

    // ---- the VO2max row: its figure, then its trend, centred together ----------------------------------
    {
        const int bars = 8;
        const int barsW = bars * kBarStep - (kBarStep - kBarW);
        std::vector<std::string> vo2;
        for (int v = 0; v <= 999; v += 1) {
            char b[16];
            std::snprintf(b, sizeof(b), "VO2 %d.%d", v / 10, v % 10);
            vo2.push_back(b);
        }
        double tightest = 1e9;
        int widest = 0;
        std::string wt;
        for (const std::string& t : vo2) {
            const Ink k = measure(&sg_medium_14, 0, t);
            const int total = k.width + kVo2Gap + barsW;
            const int left = (240 - total) / 2;
            Rect r;
            r.x0 = left;
            r.x1 = left + total;
            r.y0 = kVo2Y + k.top < kVo2Y + 16 - kBarMaxH ? kVo2Y + k.top : kVo2Y + 16 - kBarMaxH;
            r.y1 = kVo2Y + k.bottom > kVo2Y + 16 ? kVo2Y + k.bottom : kVo2Y + 16;
            const double m = cornerMargin(r);
            if (m < tightest) {
                tightest = m;
                wt = t;
            }
            widest = total > widest ? total : widest;
        }
        ++gRows;
        const bool ok = tightest >= 0;
        gFail += ok ? 0 : 1;
        std::printf("%s  %-14s %4zu strings  widest %3d px with 8 bars  tightest on the disc %+5.1f px (\"%s\")\n", ok ? "PASS" : "FAIL",
                    "VO2 row", vo2.size(), widest, tightest, wt.c_str());
    }

    // ---- X Energy (F5): the morning row, in the VO2max row's place --------------------------------------------
    // Readiness 0 to 100, a night up to 16 hours, a shortfall or surplus up to 12 hours (the need is 3 to 12 hours),
    // every digit in every place; and each part alone, as a morning with less to say shows it.
    std::vector<std::string> mornings;
    for (const char* t : {"###  1#h##  -1#h##", "###  1#h##  +1#h##", "###  #h##  -#h##", "###", "1#h##", "1#h##  -1#h##",
                          "###  1#h##"}) {
        withDigits(mornings, t);
    }
    audit({"morning row", &sg_medium_14, 0, LV_TEXT_ALIGN_CENTER, kLineX, kLineW, kVo2Y, mornings});

    // ---- X Energy (F5): the gauge, clear of the movement hairline and of every row above it ---------------------
    {
        // Its outer edge against the hairline's inner edge (kMoveOut - kMoveW = 100), with a pixel to spare.
        const int outer = kGaugeR + (kGaugeW + 1) / 2;
        const int inner = kGaugeR - kGaugeW / 2;
        const bool clearRim = outer <= kMoveOut - kMoveW - 2;
        ++gRows;
        gFail += clearRim ? 0 : 1;
        std::printf("%s  %-14s radius %d..%d, the hairline's inner edge %d\n", clearRim ? "PASS" : "FAIL", "gauge / rim", inner, outer,
                    kMoveOut - kMoveW);
        // The gauge's highest point is at its ends (kGaugeHalf from six o'clock, on the inner edge).
        const double pi   = 3.14159265358979;
        const double endY = 120.0 + inner * std::cos(kGaugeHalf * pi / 180.0);
        const double endX = inner * std::sin(kGaugeHalf * pi / 180.0);
        Rect g;
        g.x0 = static_cast<int>(120.0 - endX - 2);
        g.x1 = static_cast<int>(120.0 + endX + 2);
        g.y0 = static_cast<int>(endY);
        g.y1 = 120 + outer;
        gaugeRect = g;
        std::printf("      gauge: %d degrees either side of six o'clock; its ends at y %.1f, x +/-%.1f\n", kGaugeHalf, endY, endX);
    }

    // ---- the form band and its marker -------------------------------------------------------------------
    {
        Rect r;
        r.x0 = kBandX;
        r.x1 = kBandX + 4 * kBandW + 3 * kBandGap;
        r.y0 = kBandY - 4;
        r.y1 = kBandY + 7;
        const double m = cornerMargin(r);
        ++gRows;
        gFail += m >= 0 ? 0 : 1;
        std::printf("%s  %-14s band %d px wide, marker 11 px tall                    tightest on the disc %+5.1f px\n",
                    m >= 0 ? "PASS" : "FAIL", "form band", r.x1 - r.x0, m);
    }

    // ---- rows against their neighbours, in the worst-case face --------------------------------------------
    std::printf("\nOverlaps in the worst-case face (12 hour time, the widest of each row):\n");
    {
        auto rectOf = [](const RowSpec& s, const std::string& t) {
            const Ink k = measure(s.font, s.letterSpace, t);
            return inkRect(s, k);
        };
        const RowSpec date{"", &sg_medium_14, 2, LV_TEXT_ALIGN_CENTER, kDateX, kDateW, kDateY, {}};
        const RowSpec hr{"", &sg_time, kTimeLetterSpace, LV_TEXT_ALIGN_RIGHT, 0, kHourRightColon, kTimeY, {}};
        const RowSpec mn{"", &sg_time, kTimeLetterSpace, LV_TEXT_ALIGN_LEFT, kMinLeftColon, 240 - kMinLeftColon, kTimeY, {}};
        const RowSpec hrX{"", &sg_time, kTimeLetterSpace, LV_TEXT_ALIGN_RIGHT, 0, kHourRightX, kTimeY, {}};
        const RowSpec mnX{"", &sg_time, kTimeLetterSpace, LV_TEXT_ALIGN_LEFT, kMinLeftX, 240 - kMinLeftX, kTimeY, {}};
        const RowSpec ap{"", &sg_medium_14, 0, LV_TEXT_ALIGN_CENTER, kAmPmX, kAmPmW, kAmPmY, {}};
        const RowSpec hd{"", &anton_head, 0, LV_TEXT_ALIGN_CENTER, kHeadX, kHeadW, kHeadY, {}};
        const RowSpec ln{"", &sg_medium_16, 0, LV_TEXT_ALIGN_CENTER, kLineX, kLineW, kLineY, {}};

        const Rect rDate = rectOf(date, "WED 28 SEP");
        const Rect rHr   = rectOf(hr, "12");
        const Rect rMn   = rectOf(mn, "59");
        const Rect rHrX  = rectOf(hrX, "12");
        const Rect rMnX  = rectOf(mnX, "59");
        const Rect rAp   = rectOf(ap, "PM");
        const Rect rHd   = rectOf(hd, "WEEK COMPLETE");
        const Rect rLn   = rectOf(ln, "Next: Wed Easy strides");
        Rect rX;
        rX.x0 = (240 - kXWidth) / 2;
        rX.x1 = rX.x0 + kXWidth;
        rX.y0 = kXTop;
        rX.y1 = kXTop + kXHeight;
        Rect rBand;
        rBand.x0 = kBandX;
        rBand.x1 = kBandX + 4 * kBandW + 3 * kBandGap;
        rBand.y0 = kBandY - 4;
        rBand.y1 = kBandY + 7;
        Rect rVo2;
        rVo2.x0 = 60;
        rVo2.x1 = 180;
        rVo2.y0 = kVo2Y + 4;
        rVo2.y1 = kVo2Y + 16;
        // hours, colon (the colon sits between: 105..135) and minutes
        pairCheck("date / hours", rDate, rHr);
        pairCheck("date / minutes", rDate, rMn);
        pairCheck("hours / minutes (colon)", rHr, rMn);
        pairCheck("hours / the X", rHrX, rX);
        pairCheck("the X / minutes", rX, rMnX);
        pairCheck("AM/PM / hours", rAp, rHr);
        pairCheck("AM/PM / minutes", rAp, rMn);
        pairCheck("AM/PM / headline", rAp, rHd, 0);
        pairCheck("AM/PM / the X", rAp, rX, 0);
        pairCheck("hours / headline", rHr, rHd, 0);
        pairCheck("minutes / headline", rMn, rHd, 0);
        pairCheck("headline / line", rHd, rLn, 0);
        pairCheck("line / form band", rLn, rBand, 0);
        pairCheck("form band / VO2 row", rBand, rVo2, 0);

        // F5: the morning row sits where the VO2max row does; the gauge below both. The VO2 row at its widest (VO2 99.9 and
        // eight bars) and the morning row at its widest, measured as the rows above.
        const RowSpec mo{"", &sg_medium_14, 0, LV_TEXT_ALIGN_CENTER, kLineX, kLineW, kVo2Y, {}};
        const Rect rMorning = rectOf(mo, "100  18h88  -18h88");
        Rect rVo2Ink;
        {
            const Ink k = measure(&sg_medium_14, 0, "VO2 88.8");
            const int total = k.width + kVo2Gap + 8 * kBarStep - (kBarStep - kBarW);
            rVo2Ink.x0 = (240 - total) / 2;
            rVo2Ink.x1 = rVo2Ink.x0 + total;
            rVo2Ink.y0 = kVo2Y + k.top;
            rVo2Ink.y1 = kVo2Y + 16;
        }
        pairCheck("form band / morning row", rBand, rMorning, 0);
        pairCheck("VO2 row / gauge", rVo2Ink, gaugeRect, 1);
        pairCheck("morning row / gauge", rMorning, gaugeRect, 1);
    }

    std::printf("\n%d checks, %d failed\n", gRows, gFail);
    return gFail == 0 ? 0 : 1;
}

#endif // HYBRIDCLOCK_SIMULATOR
