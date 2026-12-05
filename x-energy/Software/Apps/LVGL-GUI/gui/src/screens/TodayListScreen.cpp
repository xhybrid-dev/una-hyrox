/**
 ******************************************************************************
 * @file    TodayListScreen.cpp
 * @brief   Today's spells and check-in (see the header).
 ******************************************************************************
 */

#include "gui/screens/TodayListScreen.hpp"

#include <cstdio>

#include "CheckIn.hpp"
#include "Day.hpp"
#include "Text.hpp"

#include "gui/screens/ScreenManager.hpp"

namespace
{
const char* kindWord(uint8_t kind)
{
    switch (static_cast<XEnergy::SpellKind>(kind)) {
        case XEnergy::SpellKind::Nap:        return "Nap";
        case XEnergy::SpellKind::Rest:       return "Rest";
        case XEnergy::SpellKind::RaisedRest: return "Raised";
    }
    return "";
}
} // namespace

void TodayListScreen::build()
{
    mTitle = std::make_unique<Widgets::Title>(mRoot, "Today");
    for (int i = 0; i < kRows; ++i) {
        mRows[i] = Widgets::row(mRoot, 56 + 26 * i);
    }
    mEmpty = Widgets::text(mRoot, Theme::Font::Regular16, "", 30, 100, 180, LV_TEXT_ALIGN_CENTER, Palette::kTextSoft);
    mButtons = std::make_unique<Widgets::Buttons>(mRoot);
    update();
}

uint8_t TodayListScreen::lines() const
{
    const CustomMessage::TodayData& t = mModel.today();
    return static_cast<uint8_t>(t.spellCount + ((t.flags & CustomMessage::kTodayCheckIn) ? 1 : 0));
}

uint8_t TodayListScreen::pages() const
{
    const uint8_t n = lines();
    return static_cast<uint8_t>(n == 0 ? 1 : (n + kRows - 1) / kRows);
}

void TodayListScreen::update()
{
    using namespace XEnergy;
    const CustomMessage::TodayData& t = mModel.today();
    if (mModel.listPage >= pages()) {
        mModel.listPage = 0;
    }
    const bool more = pages() > 1;
    mButtons->set(more ? Widgets::Buttons::WHITE : Widgets::Buttons::NONE,
                  more ? Widgets::Buttons::WHITE : Widgets::Buttons::NONE, Widgets::Buttons::NONE,
                  Widgets::Buttons::WHITE);
    char name[32], value[16], clock[8];
    if (lines() == 0) {
        for (int i = 0; i < kRows; ++i) {
            mRows[i].set("", "");
        }
        if (t.learnNights < CustomMessage::kLearnNights) {
            char line[32];
            Text::learning(t.learnNights, CustomMessage::kLearnNights, line, sizeof(line));
            lv_label_set_text(mEmpty, line);
        } else {
            lv_label_set_text(mEmpty, "No naps or rest yet");
        }
        return;
    }
    lv_label_set_text(mEmpty, "");
    for (int i = 0; i < kRows; ++i) {
        const int k = mModel.listPage * kRows + i;
        if (k < t.spellCount) {
            const CustomMessage::TodaySpell& s = t.spells[k];
            Text::clock(s.startMinute, clock, sizeof(clock));
            std::snprintf(name, sizeof(name), "%s %s", clock, kindWord(s.kind));
            Text::shortDuration(s.minutes, value, sizeof(value));
            mRows[i].set(name, value);
        } else if (k == t.spellCount && (t.flags & CustomMessage::kTodayCheckIn)) {
            mRows[i].set("Felt", feelWord(t.feel));
        } else {
            mRows[i].set("", "");
        }
    }
}

void TodayListScreen::onKey(uint8_t code)
{
    namespace Btn = SDK::GUI::Button;
    switch (code) {
        case Btn::L1:
            mModel.listPage = static_cast<uint8_t>((mModel.listPage + pages() - 1) % pages());
            update();
            break;
        case Btn::L2:
            mModel.listPage = static_cast<uint8_t>((mModel.listPage + 1) % pages());
            update();
            break;
        case Btn::R2:
            ScreenManager::instance().goTo(ScreenId::Today);
            break;
        default:
            break;
    }
}

void TodayListScreen::onIdleTimeout()
{
    ScreenManager::instance().goTo(ScreenId::Home);
}
