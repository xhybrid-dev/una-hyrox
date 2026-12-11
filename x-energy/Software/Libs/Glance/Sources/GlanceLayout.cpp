/**
 ******************************************************************************
 * @file    GlanceLayout.cpp
 * @brief   What X Energy's glance draws (see the header).
 ******************************************************************************
 */

#include "GlanceLayout.hpp"

#include <cstdio>
#include <cstring>

#include "GlanceFontWidths.hpp"

namespace EnergyGlance
{

namespace
{
constexpr int16_t kHead          = 25;   ///< SEMIBOLD_20's line
constexpr int16_t kLine          = 23;   ///< REGULAR_18's
constexpr int16_t kTwoLineHeight = kHead + kLine;   ///< 48
constexpr int16_t kBarTop        = kTwoLineHeight + 3;
constexpr int16_t kBarH          = 8;
constexpr int16_t kFullHeight    = kBarTop + kBarH + 1;   ///< 60
constexpr int16_t kBarW          = 160;

constexpr int kCandidates = 3;

/// A set of wordings, longest first.
struct Choices {
    char    s[kCandidates][GLANCE_TEXT_SIZE + 1] {};
    uint8_t n = 0;

    template <typename... A>
    void add(const char* fmt, A... args)
    {
        if (n < kCandidates) {
            if constexpr (sizeof...(A) == 0) {
                std::snprintf(s[n], sizeof(s[n]), "%s", fmt);
            } else {
                std::snprintf(s[n], sizeof(s[n]), fmt, args...);
            }
            ++n;
        }
    }
};

/// The first wording that fits @p limit px, else the last cut from its end until it does.
void pick(const Choices& c, const uint8_t (&table)[95], int limit, char* out)
{
    const char* best = c.n > 0 ? c.s[c.n - 1] : "";
    for (uint8_t i = 0; i < c.n; ++i) {
        if (Fonts::width(c.s[i], table) <= limit) {
            best = c.s[i];
            break;
        }
    }
    std::snprintf(out, GLANCE_TEXT_SIZE + 1, "%s", best);
    for (size_t n = std::strlen(out); n > 0 && Fonts::width(out, table) > limit; --n) {
        out[n - 1] = '\0';
    }
}

void wordChoices(const View& v, Choices& head, Choices& line, uint8_t& headColour)
{
    headColour = GLANCE_COLOR_WHITE;
    const unsigned e = v.energy;
    switch (v.state) {
        case State::NoFile:
            head.add("X Energy");
            line.add("Open X Energy");
            break;
        case State::ClockUnset:
            head.add("X Energy");
            line.add("Set the watch's date");
            line.add("Date not set");
            break;
        case State::NotRunning:
            head.add("X Energy");
            line.add("Open X Energy");
            break;
        case State::Stale:
            headColour = GLANCE_COLOR_GRAY;
            head.add("Energy %u", e);
            line.add("At %02u:%02u", static_cast<unsigned>(v.atMinute / 60), static_cast<unsigned>(v.atMinute % 60));
            break;
        case State::Learning: {
            head.add("Energy %u", e);
            const unsigned night = v.learnNights < 3 ? v.learnNights + 1u : 3u;
            line.add("Learning: night %u of 3", night);
            line.add("Learning %u of 3", night);
            break;
        }
        case State::Morning: {
            head.add("Energy %u", e);
            const unsigned h = v.asleepMin / 60u, m = v.asleepMin % 60u, r = v.readiness;
            // "Slept 5h59, readiness 63" is 218 px, past the 196 px band (Gate SL3).
            line.add("Slept %uh%02u, ready %u", h, m, r);
            line.add("Readiness %u", r);
            break;
        }
        case State::Now: {
            head.add("Energy %u", e);
            // Energy's level in a word (Jon, 11 December 2026: "Low", not "Awake"); the state
            // only while Energy is not being measured (charging, off the wrist, no data).
            const char* word = HybridXLink::energyLevelShown(v.energyState, v.charging)
                                   ? HybridXLink::energyLevelWord(v.energy)
                                   : HybridXLink::energyStateWord(v.energyState, v.charging);
            if (v.hasWake && !v.charging) {
                // "woke 81", not "woke on 81": "Balanced, woke on 81" is 197 px, one past the band,
                // and one wording for every level reads the same all day. "Fully charged" stands
                // alone (with its waking, 204 px); at 80 and over the waking is close to it anyway.
                line.add("%s, woke %u", word, static_cast<unsigned>(v.wakeEnergy));
            }
            line.add("%s", word);
            break;
        }
    }
}

Spec& add(Layout& out)
{
    Spec& s = out.items[out.count < Layout::kMax ? out.count++ : Layout::kMax - 1];
    s       = Spec{};
    return s;
}

void text(Layout& out, int16_t x, int16_t y, int16_t w, int16_t h, const char* str, uint8_t font, uint8_t colour)
{
    Spec& s  = add(out);
    s.type   = Spec::Type::Text;
    s.x      = x;
    s.y      = y;
    s.w      = w;
    s.h      = h;
    s.font   = font;
    s.colour = colour;
    s.align  = GLANCE_ALIGN_H_CENTER;
    std::snprintf(s.text, sizeof(s.text), "%s", str);
}

void rect(Layout& out, int16_t x, int16_t y, int16_t w, int16_t h, uint8_t colour)
{
    Spec& s  = add(out);
    s.type   = Spec::Type::Rect;
    s.x      = x;
    s.y      = y;
    s.w      = w;
    s.h      = h;
    s.colour = colour;
}

/// A bar of Energy makes sense only for a fresh figure.
bool hasBar(const View& v)
{
    return v.state == State::Morning || v.state == State::Learning || v.state == State::Now;
}
}  // namespace

uint8_t energyColour(uint8_t energy)
{
    // By Energy's five levels, as the app's ring (hybridx-link's energyLevel).
    static constexpr uint8_t kByLevel[HybridXLink::kEnergyLevelCount] = {
        GLANCE_COLOR_BROWN, GLANCE_COLOR_YELLOW_DARK, GLANCE_COLOR_CYAN_LIGHT, GLANCE_COLOR_CYAN, GLANCE_COLOR_GREEN,
    };
    return kByLevel[HybridXLink::energyLevel(energy)];
}

void words(const View& v, Words& out)
{
    out = Words{};
    Choices head, line;
    wordChoices(v, head, line, out.headColour);
    pick(head, Fonts::kSemiBold20, kBandW, out.head);
    pick(line, Fonts::kRegular18, kBandW, out.line);
}

void layout(const View& v, int16_t width, int16_t height, uint32_t maxControls, Layout& out)
{
    out = Layout{};
    Words w;
    words(v, w);

    const int16_t bw = width < kBandW ? width : kBandW;
    const int16_t bx = static_cast<int16_t>((width - bw) / 2);

    if (height < kTwoLineHeight || maxControls < 2) {
        out.kind        = Layout::Kind::Tiny;
        const int16_t h = height < kHead ? height : kHead;
        text(out, bx, static_cast<int16_t>((height - h) / 2), bw, h, w.head, GLANCE_FONT_POPPINS_SEMIBOLD_20,
             w.headColour);
        return;
    }
    if (!hasBar(v) || maxControls < kFullControls || width < kBandW || height < kFullHeight) {
        out.kind          = Layout::Kind::Compact;
        const int16_t top = static_cast<int16_t>((height - kTwoLineHeight) / 2);
        text(out, bx, top, bw, kHead, w.head, GLANCE_FONT_POPPINS_SEMIBOLD_20, w.headColour);
        text(out, bx, static_cast<int16_t>(top + kHead), bw, kLine, w.line, GLANCE_FONT_POPPINS_REGULAR_18,
             GLANCE_COLOR_GRAY);
        return;
    }

    out.kind          = Layout::Kind::Full;
    const int16_t top = static_cast<int16_t>((height - kFullHeight) / 2);
    text(out, bx, top, bw, kHead, w.head, GLANCE_FONT_POPPINS_SEMIBOLD_20, w.headColour);
    text(out, bx, static_cast<int16_t>(top + kHead), bw, kLine, w.line, GLANCE_FONT_POPPINS_REGULAR_18,
         GLANCE_COLOR_GRAY);
    const int16_t by = static_cast<int16_t>(top + kBarTop);
    const int16_t x0 = static_cast<int16_t>((width - kBarW) / 2);
    rect(out, x0, by, kBarW, kBarH, GLANCE_COLOR_GRAY_DARK);
    const uint8_t e    = v.energy > 100 ? 100 : v.energy;
    int32_t       fill = static_cast<int32_t>(kBarW) * e / 100;
    if (fill < 2) {
        fill = 2;   // a sliver shows even at 0, so the bar reads as a bar
    }
    rect(out, x0, by, static_cast<int16_t>(fill), kBarH, energyColour(e));
}

}  // namespace EnergyGlance
