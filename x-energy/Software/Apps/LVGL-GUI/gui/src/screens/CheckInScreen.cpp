/**
 ******************************************************************************
 * @file    CheckInScreen.cpp
 * @brief   The check-in (see the header).
 ******************************************************************************
 */

#include "gui/screens/CheckInScreen.hpp"

#include "CheckIn.hpp"
#include "Text.hpp"

#include "gui/screens/ScreenManager.hpp"

using Style = Widgets::Wheel::Item::Style;

uint8_t CheckInScreen::tagBit(uint8_t item)
{
    switch (item) {
        case kCaffeine: return XEnergy::kTagCaffeine;
        case kAlcohol:  return XEnergy::kTagAlcohol;
        case kLateMeal: return XEnergy::kTagLateMeal;
        case kUnwell:   return XEnergy::kTagUnwell;
        default:        return 0;
    }
}

void CheckInScreen::build()
{
    if (!mTags) {
        for (uint8_t i = 0; i < kFeels; ++i) {
            mItems[i] = {Style::Simple, XEnergy::feelWord(static_cast<uint8_t>(i + 1))};
        }
        mTitle = std::make_unique<Widgets::Title>(mRoot, "How you feel");
        mMenu = std::make_unique<Widgets::Wheel>(mRoot, mItems, kFeels);
        mMenu->setCircular(false);
    } else {
        mItems[kSave] = {Style::Tip, "Save"};
        mItems[kSave].tip = XEnergy::feelWord(mModel.checkFeel);
        mItems[kSave].tipColor = Palette::kTextSoft;
        for (uint8_t i = kCaffeine; i < kTagItems; ++i) {
            mItems[i] = {Style::Toggle, XEnergy::Text::tagWord(tagBit(i))};
            mItems[i].toggleState = (mModel.checkTags & tagBit(i)) != 0;
        }
        mTitle = std::make_unique<Widgets::Title>(mRoot, "Anything else");
        mMenu = std::make_unique<Widgets::Wheel>(mRoot, mItems, kTagItems);
    }
    mButtons = std::make_unique<Widgets::Buttons>(mRoot);
    mButtons->set(Widgets::Buttons::WHITE, Widgets::Buttons::WHITE,
                  mTags ? Widgets::Buttons::GREEN : Widgets::Buttons::AMBER, Widgets::Buttons::WHITE);
}

void CheckInScreen::onShow()
{
    if (!mTags) {
        const uint8_t feel = mModel.checkFeel >= 1 && mModel.checkFeel <= kFeels ? mModel.checkFeel : 3;
        mMenu->select(static_cast<uint16_t>(feel - 1));
    } else {
        mMenu->select(kSave);
    }
    mModel.resetIdleTimer();
}

void CheckInScreen::onKey(uint8_t code)
{
    namespace Btn = SDK::GUI::Button;
    switch (code) {
        case Btn::L1: mMenu->prev(); break;
        case Btn::L2: mMenu->next(); break;
        case Btn::R1:
            if (!mTags) {
                mModel.checkFeel = static_cast<uint8_t>(mMenu->selected() + 1);
                ScreenManager::instance().goTo(ScreenId::CheckInTags);
            } else if (mMenu->selected() == kSave) {
                mModel.checkIn(mModel.checkFeel, mModel.checkTags);
                mModel.listPage = 0;
                ScreenManager::instance().goTo(ScreenId::Today);
            } else {
                const uint8_t item = static_cast<uint8_t>(mMenu->selected());
                mModel.checkTags = static_cast<uint8_t>(mModel.checkTags ^ tagBit(item));
                mItems[item].toggleState = (mModel.checkTags & tagBit(item)) != 0;
                mMenu->refresh();
            }
            break;
        case Btn::R2:
            ScreenManager::instance().goTo(mTags ? ScreenId::CheckIn : ScreenId::Menu);
            break;
        default:
            break;
    }
}

void CheckInScreen::onIdleTimeout()
{
    ScreenManager::instance().goTo(ScreenId::Home);
}
