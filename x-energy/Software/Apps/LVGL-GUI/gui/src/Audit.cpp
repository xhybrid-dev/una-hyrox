/**
 ******************************************************************************
 * @file    Audit.cpp
 * @brief   The simulator's text-fit audit (see the header).
 ******************************************************************************
 */

#include "gui/Audit.hpp"

#if defined(SIMULATOR)

#include <cstdio>
#include <cstring>

#define LOG_MODULE_PRX      "Audit"
#define LOG_MODULE_LEVEL    LOG_LEVEL_INFO
#include "SDK/UnaLogger/Logger.h"

namespace Audit
{

namespace
{
constexpr int kMax = 64;
lv_obj_t* sLabels[kMax];
int32_t   sClear[kMax];
int       sCount = 0;

void onDelete(lv_event_t* e)
{
    lv_obj_t* o = static_cast<lv_obj_t*>(lv_event_get_target(e));
    for (int i = 0; i < sCount; ++i) {
        if (sLabels[i] == o) {
            --sCount;
            sLabels[i] = sLabels[sCount];
            sClear[i] = sClear[sCount];
            return;
        }
    }
}

bool hidden(const lv_obj_t* o)
{
    for (; o != nullptr; o = lv_obj_get_parent(o)) {
        if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN)) {
            return true;
        }
    }
    return false;
}

int32_t distSq(int32_t x, int32_t y)
{
    const int32_t dx = x - 120;
    const int32_t dy = y - 120;
    return dx * dx + dy * dy;
}
} // namespace

void track(lv_obj_t* label)
{
    if (sCount < kMax) {
        sLabels[sCount] = label;
        sClear[sCount] = kArcClear;
        ++sCount;
        lv_obj_add_event_cb(label, onDelete, LV_EVENT_DELETE, nullptr);
    }
}

void setClear(lv_obj_t* label, int32_t radius)
{
    for (int i = 0; i < sCount; ++i) {
        if (sLabels[i] == label) {
            sClear[i] = radius;
        }
    }
}

int check(const char* where)
{
    int problems = 0;
    // Each shown text's own rectangle, for the overlap check at the end (a row's name and value
    // share a line, and their boxes overlap on purpose: only their texts must not).
    struct Ink {
        const char* text;
        int32_t x0, y0, x1, y1;
    };
    Ink ink[kMax];
    int inks = 0;
    for (int i = 0; i < sCount; ++i) {
        lv_obj_t* o = sLabels[i];
        if (hidden(o)) {
            continue;
        }
        const char* text = lv_label_get_text(o);
        if (text == nullptr || text[0] == '\0') {
            continue;
        }
        lv_obj_update_layout(o);
        lv_area_t a;
        lv_obj_get_coords(o, &a);
        const lv_font_t* font = lv_obj_get_style_text_font(o, LV_PART_MAIN);
        lv_point_t size;
        lv_text_get_size(&size, text, font, lv_obj_get_style_text_letter_space(o, LV_PART_MAIN),
                         lv_obj_get_style_text_line_space(o, LV_PART_MAIN), LV_COORD_MAX, LV_TEXT_FLAG_NONE);

        const int32_t boxW = a.x2 - a.x1 + 1;
        int32_t       x0   = a.x1;
        switch (lv_obj_get_style_text_align(o, LV_PART_MAIN)) {
            case LV_TEXT_ALIGN_CENTER: x0 = a.x1 + (boxW - size.x) / 2; break;
            case LV_TEXT_ALIGN_RIGHT:  x0 = a.x2 + 1 - size.x; break;
            default:                   break;
        }
        const int32_t x1 = x0 + size.x - 1;
        const int32_t y0 = a.y1;
        const int32_t y1 = a.y1 + size.y - 1;

        if (size.x > boxW) {
            LOG_ERROR("%s: '%s' is %d px wide in a %d px box (clipped)\n", where, text,
                      static_cast<int>(size.x), static_cast<int>(boxW));
            ++problems;
        }
        {
            // The letters' own height for the overlap check: from about cap height above the
            // baseline to most of the descender below it (a line's height has room around them).
            const int32_t lineH    = lv_font_get_line_height(font);
            const int32_t baseline = y0 + lineH - font->base_line;
            const int32_t inkTop   = baseline - (lineH - font->base_line) * 3 / 4;
            const bool    tails    = std::strpbrk(text, "gjpqy,;") != nullptr;
            const int32_t inkBot   = baseline + (tails ? font->base_line * 3 / 4 : 1);
            const int32_t lines    = size.y / (lineH > 0 ? lineH : 1);
            ink[inks++] = {text, x0, inkTop, x1, inkBot + (lines > 1 ? (lines - 1) * lineH : 0)};
        }
        const int32_t cx[4] = {x0, x1, x0, x1};
        const int32_t cy[4] = {y0, y0, y1, y1};
        for (int c = 0; c < 4; ++c) {
            if (distSq(cx[c], cy[c]) > sClear[i] * sClear[i]) {
                LOG_ERROR("%s: '%s' reaches (%d,%d), outside its clear radius %d\n", where, text,
                          static_cast<int>(cx[c]), static_cast<int>(cy[c]), static_cast<int>(sClear[i]));
                ++problems;
                break;
            }
        }
    }
    // Text on text: at least 4 px apart across and 2 px down.
    for (int i = 0; i < inks; ++i) {
        for (int j = i + 1; j < inks; ++j) {
            const Ink& p = ink[i];
            const Ink& q = ink[j];
            const bool across = p.x0 <= q.x1 + 4 && q.x0 <= p.x1 + 4;
            const bool down = p.y0 <= q.y1 + 2 && q.y0 <= p.y1 + 2;
            if (across && down) {
                LOG_ERROR("%s: '%s' and '%s' touch\n", where, p.text, q.text);
                ++problems;
            }
        }
    }
    return problems;
}

} // namespace Audit

#endif // SIMULATOR
