/**
 ******************************************************************************
 * @file    GlanceLayout.hpp
 * @brief   What X Energy's glance draws, as control specs: pure, host-tested
 *          (GlanceTest; NOTES "SL3").
 *
 * The area and the control budget come from the watch (RequestGlanceConfig); Jon's
 * gives 240x60 and 32 controls. Only text and filled rectangles draw; words need
 * the 18 or 20 point faces, which hold printable ASCII only (no middle dot), and
 * a SemiBold 20 line is 25 px, a Regular 18 one 23 (HybridX Streak NOTES S4.2-S4.4;
 * X Training's glance). So:
 *   full     line 1 (SemiBold 20): "Energy 68"; line 2 (Regular 18, grey): what
 *            the view says; under them a bar of Energy, 0 to 100, in its band's
 *            colour (X Energy's: 75 up green, 50 up cyan, 25 up amber, else
 *            brown) on a dark track (4 controls);
 *   compact  the two lines alone, centred (no fresh Energy, too few controls, or
 *            a short area);
 *   tiny     line 1 alone.
 * Line 2's wordings come longest first and the longest that fits the 196 px band
 * is used, measured with the faces' own widths (GlanceFontWidths.hpp).
 ******************************************************************************
 */

#ifndef XENERGY_GLANCE_LAYOUT_HPP
#define XENERGY_GLANCE_LAYOUT_HPP

#include <cstdint>

#include "SDK/Glance/GlanceControl.h"

#include "GlanceView.hpp"

namespace EnergyGlance
{

struct Spec {
    enum class Type : uint8_t { Text, Rect };
    Type    type   = Type::Text;
    int16_t x      = 0, y = 0;
    int16_t w      = 0, h = 0;
    uint8_t font   = GLANCE_FONT_POPPINS_REGULAR_18;
    uint8_t colour = GLANCE_COLOR_WHITE;
    uint8_t align  = GLANCE_ALIGN_H_LEFT;
    char    text[GLANCE_TEXT_SIZE + 1] {};
};

struct Layout {
    static constexpr uint8_t kMax = 6;   ///< the full layout uses 4
    Spec    items[kMax] {};
    uint8_t count = 0;
    enum class Kind : uint8_t { Full, Compact, Tiny } kind = Kind::Full;
};

/// Controls the full layout needs: two lines, the bar's track and its fill.
constexpr uint32_t kFullControls = 4;
/// The width words may use, centred (X Training's glance: 22 px in from the list's arcs).
constexpr int16_t kBandW = 196;

/// The words the layout draws: line 1, line 2, and line 1's colour.
struct Words {
    char    head[GLANCE_TEXT_SIZE + 1] {};
    char    line[GLANCE_TEXT_SIZE + 1] {};
    uint8_t headColour = GLANCE_COLOR_WHITE;
};
void words(const View& v, Words& out);

/// Energy's bar colour, by X Energy's bands (Palette::energy).
uint8_t energyColour(uint8_t energy);

/// Lay out @p v in a @p width x @p height area with at most @p maxControls controls.
void layout(const View& v, int16_t width, int16_t height, uint32_t maxControls, Layout& out);

}  // namespace EnergyGlance

#endif  // XENERGY_GLANCE_LAYOUT_HPP
