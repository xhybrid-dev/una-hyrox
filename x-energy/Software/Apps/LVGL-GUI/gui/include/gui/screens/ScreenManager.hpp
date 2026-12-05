/**
 ******************************************************************************
 * @file    ScreenManager.hpp
 * @brief   Owns the active screen and switches between them.
 *
 * HybridX Streak's (from HybridX Race): a switch is requested with goTo() and
 * performed on the next lv_timer_handler() pass, never inside the callback
 * that asked, so a screen is never deleted under its own feet. The old screen
 * is freed before the new one is built, so two never share the LVGL pool; the
 * pool's peak is logged on every switch.
 ******************************************************************************
 */

#ifndef XENERGY_SCREEN_MANAGER_HPP
#define XENERGY_SCREEN_MANAGER_HPP

#include <cstdint>

class Model;
class Screen;

enum class ScreenId : uint8_t {
    Home,          ///< Energy now, the last 24 hours, this morning's readiness
    Night,         ///< last night
    NightDetail,   ///< last night in full
    Today,         ///< today so far
    TodayList,     ///< today's naps, rest and raised heart rate at rest
    Menu,          ///< Trends, Check-in, Settings
    Trends,        ///< sleep, heart, Energy on waking, regularity
    CheckIn,       ///< how do you feel?
    CheckInTags,   ///< anything to note?
    Settings,      ///< Battery saver, Sleep need, About
    Need,          ///< the sleep need
    About,         ///< version, days recorded, a wellness app
};

class ScreenManager
{
public:
    static ScreenManager& instance();

    void start(Model& model, ScreenId first);
    void goTo(ScreenId id);
    ScreenId current() const { return mCurrentId; }
    Screen* screen() const { return mCurrent; }   ///< the screen on show (the audit presses its keys)

private:
    ScreenManager() = default;

    static void asyncCb(void* user);
    void switchNow(ScreenId id);
    Screen* create(ScreenId id);

    Model*   mModel      = nullptr;
    Screen*  mCurrent    = nullptr;
    ScreenId mCurrentId  = ScreenId::Home;
    ScreenId mPending    = ScreenId::Home;
    bool     mPendingSet = false;
};

#endif // XENERGY_SCREEN_MANAGER_HPP
