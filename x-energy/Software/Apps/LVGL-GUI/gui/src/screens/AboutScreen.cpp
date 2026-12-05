/**
 ******************************************************************************
 * @file    AboutScreen.cpp
 * @brief   About (see the header).
 ******************************************************************************
 */

#include "gui/screens/AboutScreen.hpp"

#include <cstdio>

#include "gui/screens/ScreenManager.hpp"

void AboutScreen::build()
{
    mTitle = std::make_unique<Widgets::Title>(mRoot, "About");
    Widgets::text(mRoot, Theme::Font::SemiBold25, "X Energy", 30, 58, 180);
    mVersion = Widgets::text(mRoot, Theme::Font::Regular16, "", 30, 94, 180, LV_TEXT_ALIGN_CENTER, Palette::kTextSoft);
    mDays = Widgets::text(mRoot, Theme::Font::Regular16, "", 30, 118, 180, LV_TEXT_ALIGN_CENTER, Palette::kTextSoft);
    Widgets::text(mRoot, Theme::Font::Regular14, "A wellness app,", 40, 150, 160);
    Widgets::text(mRoot, Theme::Font::Regular14, "not a medical device.", 40, 168, 160);
    mButtons = std::make_unique<Widgets::Buttons>(mRoot);
    mButtons->set(Widgets::Buttons::NONE, Widgets::Buttons::NONE, Widgets::Buttons::NONE,
                  Widgets::Buttons::WHITE);
    update();
}

void AboutScreen::update()
{
    const CustomMessage::SettingsData& s = mModel.settings();
    char line[40];
    std::snprintf(line, sizeof(line), "Version %s", s.version[0] ? s.version : "-");
    lv_label_set_text(mVersion, line);
    std::snprintf(line, sizeof(line), "%u day%s recorded", static_cast<unsigned>(s.daysRecorded),
                  s.daysRecorded == 1 ? "" : "s");
    lv_label_set_text(mDays, line);
}

void AboutScreen::onKey(uint8_t code)
{
    if (code == SDK::GUI::Button::R2) {
        ScreenManager::instance().goTo(ScreenId::Settings);
    }
}

void AboutScreen::onIdleTimeout()
{
    ScreenManager::instance().goTo(ScreenId::Home);
}
