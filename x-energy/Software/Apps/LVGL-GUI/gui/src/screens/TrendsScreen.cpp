/**
 ******************************************************************************
 * @file    TrendsScreen.cpp
 * @brief   The last fortnight (see the header).
 ******************************************************************************
 */

#include "gui/screens/TrendsScreen.hpp"

#include <cstdio>

#include "Text.hpp"

#include "gui/screens/ScreenManager.hpp"

namespace
{
constexpr int32_t kGraphX = 40;
constexpr int32_t kGraphY = 60;
constexpr int32_t kGraphW = 160;
constexpr int32_t kGraphH = 76;

const char* dayLetter(uint8_t weekdayMon0)
{
    static const char* const kLetters[7] = {"M", "T", "W", "T", "F", "S", "S"};
    return weekdayMon0 < 7 ? kLetters[weekdayMon0] : "";
}
} // namespace

bool TrendsScreen::isLastNight(const CustomMessage::TrendsData& t) const
{
    // The newest settled night is last night once it has settled (about 100 minutes after
    // waking); until then it is the night before. Today's date is the latest minute's.
    const CustomMessage::TodayData& d = mModel.today();
    return t.nights > 0 && d.valid && d.day > 0 && t.lastDay == d.day - 1;
}

void TrendsScreen::build()
{
    mTitle = std::make_unique<Widgets::Title>(mRoot, "");
    mBars = std::make_unique<Widgets::Bars>(mRoot, kGraphX, kGraphY, kGraphW, kGraphH);
    for (uint8_t i = 0; i < kWeek; ++i) {
        mDays[i] = Widgets::text(mRoot, Theme::Font::Regular14, "", 0, kGraphY + kGraphH + 2, 16,
                                 LV_TEXT_ALIGN_CENTER, Palette::kTextSoft);
    }
    mLine1 = Widgets::text(mRoot, Theme::Font::Medium18, "", 30, 160, 180);
    mLine2 = Widgets::text(mRoot, Theme::Font::Regular14, "", 44, 184, 152, LV_TEXT_ALIGN_CENTER,
                           Palette::kTextSoft);
    for (int i = 0; i < kRows; ++i) {
        mRows[i] = Widgets::row(mRoot, 56 + 26 * i);
    }
    mButtons = std::make_unique<Widgets::Buttons>(mRoot);
    mButtons->set(Widgets::Buttons::WHITE, Widgets::Buttons::WHITE, Widgets::Buttons::NONE,
                  Widgets::Buttons::WHITE);
    update();
}

void TrendsScreen::showGraph(bool on)
{
    Theme::setHidden(mLine1, !on);
    Theme::setHidden(mLine2, !on);
    for (uint8_t i = 0; i < kWeek; ++i) {
        Theme::setHidden(mDays[i], !on);
        lv_label_set_text(mDays[i], "");
    }
    for (int i = 0; i < kRows; ++i) {
        Theme::setHidden(mRows[i].name, on);
        Theme::setHidden(mRows[i].value, on);
    }
    if (!on) {
        mBars->set(nullptr, 0, 0, 1, 0, Widgets::Bars::Style::Bars, Palette::kDim);
    }
}

void TrendsScreen::update()
{
    if (mModel.trendsPage >= kPages) {
        mModel.trendsPage = 0;
    }
    switch (mModel.trendsPage) {
        case 0: sleepPage(); break;
        case 1: heartPage(); break;
        case 2: wakePage(); break;
        default: regularityPage(); break;
    }
}

void TrendsScreen::sleepPage()
{
    using namespace XEnergy;
    const CustomMessage::TrendsData& t = mModel.trends();
    mTitle->setText("Time asleep");
    showGraph(true);
    // The last seven nights: the arrays are filled from the end.
    const uint8_t n = t.nights < kWeek ? t.nights : kWeek;
    const uint8_t from = static_cast<uint8_t>(CustomMessage::TrendsData::kNights - n);
    uint16_t v[kWeek] = {};
    uint16_t top = static_cast<uint16_t>(t.needMin + 60);
    uint32_t sum = 0;
    uint8_t found = 0;
    for (uint8_t i = 0; i < n; ++i) {
        v[i] = t.asleepMin[from + i];
        if (v[i] > top) {
            top = v[i];
        }
        if (v[i] > 0) {
            sum += v[i];
            ++found;
        }
    }
    mBars->set(v, n, 0, top, t.needMin, Widgets::Bars::Style::Bars, Palette::kSleep);
    for (uint8_t i = 0; i < n; ++i) {
        // Each night under the morning it ended on.
        const int32_t morning = t.lastDay - t.dayOffset[from + i] + 1;
        lv_label_set_text(mDays[i], dayLetter(Text::weekdayOf(morning)));
        lv_obj_set_x(mDays[i], mBars->centreX(i) - 8);
    }
    char a[16], b[16], line[40];
    if (found == 0) {
        lv_label_set_text(mLine1, t.valid ? "No nights yet" : "");
        Theme::setColor(mLine1, Palette::kText);
    } else {
        Text::duration((sum + found / 2) / found, a, sizeof(a));
        std::snprintf(line, sizeof(line), "Average %s", a);
        lv_label_set_text(mLine1, line);
        Theme::setColor(mLine1, Palette::kSleep);
    }
    Text::duration(t.needMin, b, sizeof(b));
    std::snprintf(line, sizeof(line), "Need %s", b);
    lv_label_set_text(mLine2, line);
}

void TrendsScreen::heartPage()
{
    using namespace XEnergy;
    const CustomMessage::TrendsData& t = mModel.trends();
    mTitle->setText("Night heart");
    showGraph(true);
    const uint8_t n = t.nights;
    const uint8_t from = static_cast<uint8_t>(CustomMessage::TrendsData::kNights - n);
    uint16_t lo = t.normalX10 ? t.normalX10 : 0xFFFF;
    uint16_t hi = t.normalX10;
    uint16_t last = 0;
    bool newest = false;   // the last known is last night's (else an older one's)
    for (uint8_t i = 0; i < n; ++i) {
        const uint16_t x = t.lowest30X10[from + i];
        if (x == 0) {
            continue;
        }
        lo = x < lo ? x : lo;
        hi = x > hi ? x : hi;
        last = x;
        newest = i + 1 == n && isLastNight(t);
    }
    if (hi == 0) {
        mBars->set(nullptr, 0, 0, 1, 0, Widgets::Bars::Style::Dots, Palette::kHeart);
        lv_label_set_text(mLine1, t.valid ? "No nights yet" : "");
        lv_label_set_text(mLine2, "");
        return;
    }
    // Whole beats around the range, at least 10 bpm tall.
    uint16_t floor = static_cast<uint16_t>((lo / 10u) * 10u);
    floor = floor >= 30 ? static_cast<uint16_t>(floor - 30) : 0;
    uint16_t top = static_cast<uint16_t>(((hi + 9u) / 10u) * 10u + 30u);
    if (top < floor + 100u) {
        top = static_cast<uint16_t>(floor + 100u);
    }
    mBars->set(&t.lowest30X10[from], n, floor, top, t.normalX10, Widgets::Bars::Style::Dots, Palette::kHeart);
    char a[12], b[12], line[40];
    if (last) {
        Text::tenths(last, a, sizeof(a));
        std::snprintf(line, sizeof(line), newest ? "Last night %s" : "Latest %s", a);
        lv_label_set_text(mLine1, line);
        Theme::setColor(mLine1, Palette::kHeart);
    } else {
        lv_label_set_text(mLine1, "");
    }
    if (t.normalX10) {
        Text::tenths(t.normalX10, b, sizeof(b));
        std::snprintf(line, sizeof(line), "Normal now %s", b);
    } else {
        std::snprintf(line, sizeof(line), "Lowest 30m a night");
    }
    lv_label_set_text(mLine2, line);
}

void TrendsScreen::wakePage()
{
    using namespace XEnergy;
    const CustomMessage::TrendsData& t = mModel.trends();
    mTitle->setText("On waking");
    showGraph(true);
    const uint8_t n = t.nights;
    const uint8_t from = static_cast<uint8_t>(CustomMessage::TrendsData::kNights - n);
    uint16_t v[CustomMessage::TrendsData::kNights] = {};
    uint8_t last = CustomMessage::kNoPoint;
    unsigned known = 0;    // the mornings with a bar (nights not found have none)
    bool newest = false;   // the last known is last night's (else an older one's)
    for (uint8_t i = 0; i < n; ++i) {
        const uint8_t e = t.energyWake[from + i];
        // 0 is a gap to the bars, so a (rare) 0 on waking shows as 1.
        v[i] = e == CustomMessage::kNoPoint ? 0 : (e == 0 ? 1 : e);
        if (e != CustomMessage::kNoPoint) {
            last = e;
            ++known;
            newest = i + 1 == n && isLastNight(t);
        }
    }
    mBars->set(v, n, 0, 100, 50, Widgets::Bars::Style::Bars, Palette::kEnergised);
    char line[40];
    if (last != CustomMessage::kNoPoint) {
        std::snprintf(line, sizeof(line), newest ? "This morning %u" : "Latest %u", static_cast<unsigned>(last));
        lv_label_set_text(mLine1, line);
        Theme::setColor(mLine1, Palette::energy(last));
    } else {
        lv_label_set_text(mLine1, t.valid ? "No mornings yet" : "");
        Theme::setColor(mLine1, Palette::kText);
    }
    std::snprintf(line, sizeof(line), known == 1 ? "Energy, %u morning" : "Energy, %u mornings", known);
    lv_label_set_text(mLine2, line);
}

void TrendsScreen::regularityPage()
{
    using namespace XEnergy;
    const CustomMessage::RegularityData& r = mModel.regularity();
    mTitle->setText("Regularity");
    showGraph(false);
    char v[24];
    if (r.sri != INT16_MIN) {
        std::snprintf(v, sizeof(v), "%d", static_cast<int>(r.sri));
    } else {
        std::snprintf(v, sizeof(v), "-");
    }
    mRows[0].set("Regularity", v);
    if (r.bedMean != CustomMessage::kNoMinute) {
        Text::clock(r.bedMean, v, sizeof(v));
    } else {
        std::snprintf(v, sizeof(v), "-");
    }
    mRows[1].set("Bedtime", v);
    if (r.wakeMean != CustomMessage::kNoMinute) {
        Text::clock(r.wakeMean, v, sizeof(v));
    } else {
        std::snprintf(v, sizeof(v), "-");
    }
    mRows[2].set("Wake", v);
    if (r.nights >= 2) {
        Text::duration((static_cast<uint32_t>(r.bedSpread) + r.wakeSpread + 1u) / 2u, v, sizeof(v));
    } else {
        std::snprintf(v, sizeof(v), "-");
    }
    mRows[3].set("Varies by", v);
    if (r.nights > 0) {
        Text::roughDuration(static_cast<uint32_t>(r.debt7 > 0 ? r.debt7 : 0), v, sizeof(v));
    } else {
        std::snprintf(v, sizeof(v), "-");
    }
    mRows[4].set("Sleep debt", v);
}

void TrendsScreen::onKey(uint8_t code)
{
    namespace Btn = SDK::GUI::Button;
    switch (code) {
        case Btn::L1:
            mModel.trendsPage = static_cast<uint8_t>((mModel.trendsPage + kPages - 1) % kPages);
            update();
            break;
        case Btn::L2:
            mModel.trendsPage = static_cast<uint8_t>((mModel.trendsPage + 1) % kPages);
            update();
            break;
        case Btn::R2:
            ScreenManager::instance().goTo(ScreenId::Menu);
            break;
        default:
            break;
    }
}

void TrendsScreen::onIdleTimeout()
{
    ScreenManager::instance().goTo(ScreenId::Home);
}
