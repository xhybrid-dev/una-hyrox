/**
 ******************************************************************************
 * @file    NightScreen.cpp
 * @brief   Last night (see the header).
 ******************************************************************************
 */

#include "gui/screens/NightScreen.hpp"

#include <cstdio>

#include "CivilDate.hpp"
#include "Morning.hpp"
#include "Text.hpp"

#include "gui/screens/Pages.hpp"
#include "gui/screens/ScreenManager.hpp"

void NightScreen::build()
{
    using Theme::Font;
    mTitle = std::make_unique<Widgets::Title>(mRoot, "Last night");
    mDate = Widgets::text(mRoot, Font::Regular16, "", 30, 52, 180, LV_TEXT_ALIGN_CENTER, Palette::kTextSoft);
    mAsleep = Widgets::text(mRoot, Font::SemiBold30, "", 30, 72, 180, LV_TEXT_ALIGN_CENTER, Palette::kSleep);
    mNeed = Widgets::text(mRoot, Font::Regular16, "", 30, 108, 180, LV_TEXT_ALIGN_CENTER, Palette::kTextSoft);
    mWindow = Widgets::text(mRoot, Font::Medium18, "", 30, 130, 180);
    mReadiness = Widgets::text(mRoot, Font::Medium18, "", 30, 156, 180);
    mDriver = Widgets::text(mRoot, Font::Regular14, "", 44, 182, 152, LV_TEXT_ALIGN_CENTER, Palette::kTextSoft);
    mButtons = std::make_unique<Widgets::Buttons>(mRoot);
    mButtons->set(Widgets::Buttons::WHITE, Widgets::Buttons::WHITE, Widgets::Buttons::AMBER,
                  Widgets::Buttons::WHITE);
    update();
}

void NightScreen::update()
{
    using namespace XEnergy;
    const CustomMessage::NightData& n = mModel.night();
    char buf[48];
    char a[16], b[16];

    if (!(n.flags & CustomMessage::kNightAny)) {
        lv_label_set_text(mDate, "");
        lv_label_set_text(mAsleep, "No night yet");
        Theme::setFont(mAsleep, Theme::Font::SemiBold20);
        Theme::setColor(mAsleep, Palette::kTextSoft);
        lv_label_set_text(mNeed, "");
        lv_label_set_text(mWindow, "Wear it tonight");
        lv_label_set_text(mReadiness, "");
        Text::learning(n.learnNights, CustomMessage::kLearnNights, buf, sizeof(buf));
        lv_label_set_text(mDriver, n.valid ? buf : "");
        return;
    }
    const CivilDate d = civilFromDays(n.day);
    std::snprintf(buf, sizeof(buf), "%s %u %s%s", Text::weekdayShort(Text::weekdayOf(n.day)),
                  static_cast<unsigned>(d.day), monthShort(static_cast<uint8_t>(d.month)),
                  (n.flags & CustomMessage::kNightSoFar) ? ", so far" : "");
    lv_label_set_text(mDate, buf);
    if (n.flags & CustomMessage::kNightFound) {
        Text::duration(n.asleepMin, buf, sizeof(buf));
        lv_label_set_text(mAsleep, buf);
        Theme::setFont(mAsleep, Theme::Font::SemiBold30);
        Theme::setColor(mAsleep, Palette::kSleep);
        if (n.asleepMin + 1 < n.needMin) {
            Text::duration(static_cast<uint32_t>(n.needMin - n.asleepMin), b, sizeof(b));
            std::snprintf(buf, sizeof(buf), "%s short of need", b);
        } else {
            Text::duration(n.needMin, a, sizeof(a));
            std::snprintf(buf, sizeof(buf), "Need of %s met", a);
        }
        lv_label_set_text(mNeed, buf);
        Text::clock(n.startMinute, a, sizeof(a));
        Text::clock(n.endMinute, b, sizeof(b));
        std::snprintf(buf, sizeof(buf), "%s - %s", a, b);
        lv_label_set_text(mWindow, buf);
    } else {
        lv_label_set_text(mAsleep, "No sleep found");
        Theme::setFont(mAsleep, Theme::Font::SemiBold20);
        Theme::setColor(mAsleep, Palette::kTextSoft);
        lv_label_set_text(mNeed, (n.flags & CustomMessage::kNightMotion) ? "" : "No movement data");
        lv_label_set_text(mWindow, "");
    }
    if (n.flags & CustomMessage::kNightReadiness) {
        std::snprintf(buf, sizeof(buf), "Readiness %u", static_cast<unsigned>(n.readiness));
        lv_label_set_text(mReadiness, buf);
        Theme::setColor(mReadiness, Palette::readiness(n.readiness));
    } else {
        lv_label_set_text(mReadiness, "");
    }
    if (n.learnNights < CustomMessage::kLearnNights) {
        Text::learning(n.learnNights, CustomMessage::kLearnNights, buf, sizeof(buf));
        lv_label_set_text(mDriver, buf);
    } else {
        // The driver goes with readiness: none in the small hours of a night so far.
        lv_label_set_text(mDriver, (n.flags & CustomMessage::kNightReadiness)
                                       ? Text::driverWord(static_cast<Driver>(n.driver)) : "");
    }
}

void NightScreen::onKey(uint8_t code)
{
    namespace Btn = SDK::GUI::Button;
    if (Pages::turn(ScreenId::Night, code)) {
        return;
    }
    if (code == Btn::R1 && (mModel.night().flags & CustomMessage::kNightFound)) {
        mModel.detailPage = 0;
        ScreenManager::instance().goTo(ScreenId::NightDetail);
    } else if (code == Btn::R2) {
        ScreenManager::instance().goTo(ScreenId::Home);
    }
}

void NightScreen::onIdleTimeout()
{
    ScreenManager::instance().goTo(ScreenId::Home);
}
