/**
 ******************************************************************************
 * @file    ParkedRunScreen.cpp
 * @brief   Resume later: what to do with a parked run (see the header).
 ******************************************************************************
 */

#include "gui/screens/ParkedRunScreen.hpp"
#include "gui/screens/ScreenManager.hpp"
#include "gui/theme/Theme.hpp"

#include <cstdio>

using namespace SDK::GUI;

namespace
{
using Style = WheelMenu::Item::Style;

/// "Parked just now", "Parked 42 min ago", "Parked 3 h ago", "Parked 2 d ago".
void parkedText(char* out, size_t n, uint32_t m)
{
    if (m < 1u) {
        std::snprintf(out, n, "Parked just now");
    } else if (m < 60u) {
        std::snprintf(out, n, "Parked %u min ago", static_cast<unsigned>(m));
    } else if (m < 2u * 24u * 60u) {
        std::snprintf(out, n, "Parked %u h ago", static_cast<unsigned>(m / 60u));
    } else {
        std::snprintf(out, n, "Parked %u d ago", static_cast<unsigned>(m / (24u * 60u)));
    }
}
} // namespace

ParkedRunScreen::ParkedRunScreen(Model& model)
    : Screen(model)
{
}

void ParkedRunScreen::build()
{
    mItems[ID_RESUME]  = { Style::Simple, "Resume" };
    mItems[ID_DISCARD] = { Style::Simple, "Discard" };
    mMenu    = std::make_unique<WheelMenu>(mRoot, mItems, ID_COUNT, -6);
    mButtons = std::make_unique<Widgets::Buttons>(mRoot);
    mButtons->set(Widgets::Buttons::NONE, Widgets::Buttons::NONE,
                  Widgets::Buttons::AMBER, Widgets::Buttons::NONE);
    mTitle   = std::make_unique<Widgets::Title>(mRoot, "PARKED RUN");
    mInfo    = Theme::label(mRoot, Theme::Font::Regular16, "", 20, 52, 200, LV_TEXT_ALIGN_CENTER, Color::GRAY);
}

void ParkedRunScreen::onShow()
{
    mResuming = false;
    char line[32];
    parkedText(line, sizeof(line), mModel.parkedAgoMin());
    lv_label_set_text(mInfo, line);
    mMenu->select(ID_RESUME);
    mModel.resetIdleTimer();
}

void ParkedRunScreen::onKey(uint8_t code)
{
    namespace Btn = SDK::GUI::Button;
    if (mResuming) {
        return;   // the replay is under way
    }
    switch (code) {
        case Btn::L1: mMenu->prev(); break;
        case Btn::L2: mMenu->next(); break;

        // Discard is a hold, as everywhere in the app: a parked run is hours of someone's run.
        case Btn::R1_PRESS:
            if (mMenu->selected() == ID_DISCARD) {
                mModel.setHoldConfirmMode(Model::HoldConfirmMode::DiscardParked);
                ScreenManager::instance().goTo(ScreenId::TrackHoldConfirm);
            }
            break;

        case Btn::R1:
            if (mMenu->selected() == ID_RESUME) {
                mResuming = true;
                lv_label_set_text(mInfo, "Resuming...");
                mModel.answerParkedRun(true);
            }
            break;

        default:
            break;
    }
    mModel.resetIdleTimer();
}

void ParkedRunScreen::onTrackState(const Track::State& state)
{
    // The replay is done and the run is back, paused: on to its menu.
    if (mResuming && state == Track::State::PAUSED) {
        ScreenManager::instance().goTo(ScreenId::TrackAction);
    }
}

void ParkedRunScreen::onParkResult(uint8_t /*code*/)
{
    // The journal could not be read: the service dropped the run, so the app opens as usual.
    if (mResuming) {
        ScreenManager::instance().goTo(ScreenId::Main);
    }
}
