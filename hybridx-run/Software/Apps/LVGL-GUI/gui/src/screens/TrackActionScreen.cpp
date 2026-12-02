/**
 ******************************************************************************
 * @file    TrackActionScreen.cpp
 * @brief   Paused-activity menu (see TrackActionScreen.hpp).
 ******************************************************************************
 */

#include "gui/screens/TrackActionScreen.hpp"
#include "gui/screens/ScreenManager.hpp"
#include "gui/theme/Theme.hpp"
#include "gui/Format.hpp"

namespace
{
constexpr uint32_t kCarouselPeriodMs = 3000;

using Style = WheelMenu::Item::Style;
const WheelMenu::Item kItems[App::MenuNav::TrackView::Action::ID_COUNT] = {
    { Style::Simple, "Resume" },
    { Style::Simple, "End workout" },
    { Style::Simple, "Resume later" },
    { Style::Simple, "Summary" },
    { Style::Simple, "Save & End" },
    { Style::Simple, "Discard" },
};
} // namespace

TrackActionScreen::TrackActionScreen(Model& model)
    : Screen(model)
{
}

uint16_t TrackActionScreen::itemAt(uint16_t row) const
{
    return row < mRows ? mRowId[row] : static_cast<uint16_t>(Menu::ID_RESUME);
}

void TrackActionScreen::build()
{
    // End workout shows only while a structured workout runs. Resume later only in a plain run: a
    // structured workout's or Intervals' engine is not replayed (NOTES, "Resume later").
    mWorkoutMode = mModel.getTrackData().workoutMode;
    const bool plain = !mWorkoutMode && !mModel.getTrackData().intervalsMode;
    uint16_t count = 0;
    for (uint16_t i = 0; i < Menu::ID_COUNT; ++i) {
        if ((i == Menu::ID_END_WORKOUT && !mWorkoutMode) || (i == Menu::ID_RESUME_LATER && !plain)) {
            continue;
        }
        mRowId[count]  = i;
        mItems[count++] = kItems[i];
    }
    mRows = count;
    // Surrounding item text sits 6 px higher than the default (TrackActionView).
    mMenu    = std::make_unique<WheelMenu>(mRoot, mItems, count, -6);
    mButtons = std::make_unique<Widgets::Buttons>(mRoot);
    mButtons->set(Widgets::Buttons::NONE, Widgets::Buttons::NONE,
                  Widgets::Buttons::AMBER, Widgets::Buttons::NONE);
    mPause    = std::make_unique<Widgets::PauseIndicator>(mRoot, 200);
    mCarousel = std::make_unique<Widgets::InfoCarousel>(mRoot, 40, 0);
    mCarousel->setPeriodMs(kCarouselPeriodMs);
    mCarousel->setCallback(&TrackActionScreen::carouselCb, this);
    mParkFail = Theme::label(mRoot, Theme::Font::Regular16, "Couldn't keep run", 30, 168, 180,
                             LV_TEXT_ALIGN_CENTER, SDK::GUI::Color::RED);
    lv_obj_add_flag(mParkFail, LV_OBJ_FLAG_HIDDEN);
}

void TrackActionScreen::onParkResult(uint8_t code)
{
    if (!mParking) {
        return;
    }
    mParking = false;
    if (code == static_cast<uint8_t>(CustomMessage::ParkResult::Code::Ok)) {
        // Parked: nothing of the run is registered; the app closes and the next opening asks.
        mModel.exitApp();
        return;
    }
    lv_obj_remove_flag(mParkFail, LV_OBJ_FLAG_HIDDEN);   // refused: the run is as it was, still paused
}

void TrackActionScreen::onShow()
{
    mIsImperial = mModel.isUnitsImperial();
    onTrackData(mModel.getTrackData());
    mModel.resetIdleTimer();
    mMenu->select(mModel.menu().track.action.get());
    mCarousel->setCount(4);
    mModel.trackPause();
}

void TrackActionScreen::onHide()
{
    mModel.menu().track.action.set(mMenu->selected());
}

void TrackActionScreen::onKey(uint8_t code)
{
    namespace Btn = SDK::GUI::Button;
    switch (code) {
        case Btn::L1: mMenu->prev(); break;
        case Btn::L2: mMenu->next(); break;

        // Save & End / Discard / End workout start a hold-to-confirm the
        // moment R1 goes down; the countdown screen runs while R1 stays held.
        case Btn::R1_PRESS:
            switch (itemAt(mMenu->selected())) {
                case Menu::ID_END_WORKOUT:
                    mModel.setHoldConfirmMode(Model::HoldConfirmMode::EndWorkout);
                    ScreenManager::instance().goTo(ScreenId::TrackHoldConfirm);
                    break;
                case Menu::ID_SAVE:
                    mModel.setHoldConfirmMode(Model::HoldConfirmMode::Finish);
                    ScreenManager::instance().goTo(ScreenId::TrackHoldConfirm);
                    break;
                case Menu::ID_DISCARD:
                    mModel.setHoldConfirmMode(Model::HoldConfirmMode::Discard);
                    ScreenManager::instance().goTo(ScreenId::TrackHoldConfirm);
                    break;
                default:
                    break;
            }
            break;

        case Btn::R1:
            switch (itemAt(mMenu->selected())) {
                case Menu::ID_RESUME:
                    mModel.trackResume();
                    ScreenManager::instance().goTo(ScreenId::Track);
                    break;
                case Menu::ID_RESUME_LATER:
                    if (!mParking) {
                        mParking = true;
                        lv_obj_add_flag(mParkFail, LV_OBJ_FLAG_HIDDEN);
                        mModel.parkTrack();   // the answer comes as onParkResult
                    }
                    break;
                case Menu::ID_SUMMARY:
                    ScreenManager::instance().goTo(ScreenId::TrackSummary);
                    break;
                default:
                    break;
            }
            break;

        default:
            break;
    }
}

void TrackActionScreen::onTrackData(const Track::Data& data)
{
    mPause->setTime(data.totalTime);
    mAvgPaceConv   = Fmt::paceUnits(data.avgPace, mIsImperial);
    mDistanceConv  = Fmt::distUnits(data.distance, mIsImperial);
    mAvgHr         = data.avgHR;
    mElevationConv = mIsImperial ? SDK::Utils::metersToFeet(data.elevation) : data.elevation;
    mCarousel->refresh();
}

void TrackActionScreen::carouselCb(void* user, int16_t index)
{
    static_cast<TrackActionScreen*>(user)->updateCarousel(index);
}

void TrackActionScreen::updateCarousel(int16_t index)
{
    char buf[16];
    switch (index) {
        case 0:
            mCarousel->setTitle("AVG. PACE");
            Fmt::pace(buf, sizeof(buf), mAvgPaceConv);
            break;
        case 1:
            mCarousel->setTitle("DISTANCE");
            Fmt::distanceTotal(buf, sizeof(buf), mDistanceConv);
            break;
        case 2:
            mCarousel->setTitle("AVG. HR");
            Fmt::heartRate(buf, sizeof(buf), mAvgHr);
            break;
        case 3:
            mCarousel->setTitle("ELEVATION");
            snprintf(buf, sizeof(buf), "%d", static_cast<int>(mElevationConv));
            break;
        default:
            return;
    }
    mCarousel->setValue(buf);
}
