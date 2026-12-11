/**
 ******************************************************************************
 * @file    TodayScreen.cpp
 * @brief   Today so far (see the header).
 ******************************************************************************
 */

#include "gui/screens/TodayScreen.hpp"

#include <cstdio>

#include "CheckIn.hpp"
#include "Text.hpp"

#include "gui/screens/Pages.hpp"
#include "gui/screens/ScreenManager.hpp"

void TodayScreen::build()
{
    using Theme::Font;
    mTitle = std::make_unique<Widgets::Title>(mRoot, "Today");
    mRangeName = Widgets::text(mRoot, Font::Regular16, "Energy, low to high", 30, 52, 180, LV_TEXT_ALIGN_CENTER,
                               Palette::kTextSoft);
    mRange = Widgets::text(mRoot, Font::SemiBold30, "", 30, 72, 180);
    mResting = Widgets::text(mRoot, Font::Regular16, "", 16, 110, 208);
    static const char* const kNames[3] = {"Naps", "Rest", "Raised"};
    static const uint32_t kColours[3] = {Palette::kNap, Palette::kRest, Palette::kRaised};
    for (int i = 0; i < 3; ++i) {
        mValue[i] = Widgets::text(mRoot, Font::Medium18, "", 22 + 66 * i, 136, 64, LV_TEXT_ALIGN_CENTER, kColours[i]);
        mName[i] = Widgets::text(mRoot, Font::Regular14, kNames[i], 22 + 66 * i, 158, 64, LV_TEXT_ALIGN_CENTER,
                                 Palette::kTextSoft);
    }
    mBottom = Widgets::text(mRoot, Font::Regular14, "", 44, 182, 152, LV_TEXT_ALIGN_CENTER, Palette::kTextSoft);
    mButtons = std::make_unique<Widgets::Buttons>(mRoot);
    mButtons->set(Widgets::Buttons::WHITE, Widgets::Buttons::WHITE, Widgets::Buttons::AMBER,
                  Widgets::Buttons::WHITE);
    update();
}

void TodayScreen::update()
{
    using namespace XEnergy;
    const CustomMessage::TodayData& t = mModel.today();
    char buf[48], a[12], b[12];
    lv_label_set_text(mRangeName, (t.flags & CustomMessage::kTodaySinceWake) ? "Energy since waking"
                                                                             : "Energy, low to high");
    if (t.flags & CustomMessage::kTodayAny) {
        std::snprintf(buf, sizeof(buf), "%u - %u", static_cast<unsigned>(t.energyMin),
                      static_cast<unsigned>(t.energyMax));
    } else {
        std::snprintf(buf, sizeof(buf), "-");
    }
    lv_label_set_text(mRange, buf);
    if (t.restingX10 > 0 && t.restingNormX10 > 0) {
        Text::wholeOfTenths(t.restingX10, a, sizeof(a));
        Text::wholeOfTenths(t.restingNormX10, b, sizeof(b));
        std::snprintf(buf, sizeof(buf), "Resting %s, normal %s", a, b);
    } else if (t.restingX10 > 0) {
        Text::wholeOfTenths(t.restingX10, a, sizeof(a));
        std::snprintf(buf, sizeof(buf), "Resting heart rate %s", a);
    } else {
        std::snprintf(buf, sizeof(buf), "Resting heart rate -");
    }
    lv_label_set_text(mResting, buf);
    const uint16_t mins[3] = {t.napMin, t.restMin, t.raisedMin};
    for (int i = 0; i < 3; ++i) {
        Text::shortDuration(mins[i], buf, sizeof(buf));
        lv_label_set_text(mValue[i], buf);
    }
    if (t.learnNights < CustomMessage::kLearnNights) {
        Text::learning(t.learnNights, CustomMessage::kLearnNights, buf, sizeof(buf));
    } else if (t.flags & CustomMessage::kTodayCheckIn) {
        std::snprintf(buf, sizeof(buf), "Felt: %s", feelWord(t.feel));
    } else {
        buf[0] = '\0';
    }
    lv_label_set_text(mBottom, buf);
}

void TodayScreen::onKey(uint8_t code)
{
    namespace Btn = SDK::GUI::Button;
    if (Pages::turn(ScreenId::Today, code)) {
        return;
    }
    if (code == Btn::R1) {
        mModel.listPage = 0;
        ScreenManager::instance().goTo(ScreenId::TodayList);
    } else if (code == Btn::R2) {
        ScreenManager::instance().goTo(ScreenId::Home);
    }
}

void TodayScreen::onIdleTimeout()
{
    ScreenManager::instance().goTo(ScreenId::Home);
}
