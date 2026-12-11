/**
 ******************************************************************************
 * @file    ScreenManager.cpp
 * @brief   Owns the active screen and switches between them (see the header).
 ******************************************************************************
 */

#include "gui/screens/ScreenManager.hpp"

#include "lvgl.h"

#define LOG_MODULE_PRX      "ScreenManager"
#define LOG_MODULE_LEVEL    LOG_LEVEL_INFO
#include "SDK/UnaLogger/Logger.h"

#include "gui/model/Model.hpp"
#include "gui/screens/AboutScreen.hpp"
#include "gui/screens/CheckInScreen.hpp"
#include "gui/screens/HomeScreen.hpp"
#include "gui/screens/MenuScreen.hpp"
#include "gui/screens/NeedScreen.hpp"
#include "gui/screens/NightDetailScreen.hpp"
#include "gui/screens/NightScreen.hpp"
#include "gui/screens/Screen.hpp"
#include "gui/screens/SettingsScreen.hpp"
#include "gui/screens/TodayListScreen.hpp"
#include "gui/screens/TodayScreen.hpp"
#include "gui/screens/TrendsScreen.hpp"

ScreenManager& ScreenManager::instance()
{
    static ScreenManager sInstance;
    return sInstance;
}

void ScreenManager::start(Model& model, ScreenId first)
{
    mModel = &model;
    switchNow(first);
}

void ScreenManager::goTo(ScreenId id)
{
    mPending = id;
    if (!mPendingSet) {
        if (lv_async_call(&ScreenManager::asyncCb, this) != LV_RESULT_OK) {
            LOG_ERROR("Switch to screen %u could not be scheduled\n", static_cast<unsigned>(id));
            return;
        }
        mPendingSet = true;
    }
}

void ScreenManager::asyncCb(void* user)
{
    auto* self = static_cast<ScreenManager*>(user);
    self->mPendingSet = false;
    self->switchNow(self->mPending);
}

void ScreenManager::switchNow(ScreenId id)
{
    Screen* next = create(id);
    if (!next) {
        LOG_WARNING("No screen for id %u\n", static_cast<unsigned>(id));
        return;
    }

    // The old screen goes before the new one is built, so the two never share the LVGL pool.
    // A bare placeholder is the active screen for the moment in between; nothing is drawn
    // until this call returns, so it is never seen.
    Screen* old = mCurrent;
    lv_obj_t* placeholder = nullptr;
    if (old) {
        old->onHide();
        mModel->bind(nullptr);
        placeholder = lv_obj_create(nullptr);
        lv_screen_load(placeholder);
        delete old;
        mCurrent = nullptr;
    }

    next->create();
    lv_screen_load(next->root());
    mCurrent = next;
    mCurrentId = id;
    if (placeholder) {
        lv_obj_delete(placeholder);
    }

    mModel->bind(next);
    next->onShow();

    lv_mem_monitor_t mon;
    lv_mem_monitor(&mon);
    LOG_INFO("LVGL pool: %u/%u B used, peak %u%%, frag %u%%\n",
             static_cast<unsigned>(mon.total_size - mon.free_size),
             static_cast<unsigned>(mon.total_size),
             static_cast<unsigned>(mon.max_used) * 100u / static_cast<unsigned>(mon.total_size),
             static_cast<unsigned>(mon.frag_pct));
}

Screen* ScreenManager::create(ScreenId id)
{
    Model& m = *mModel;
    switch (id) {
        case ScreenId::Home:        return new HomeScreen(m);
        case ScreenId::Night:       return new NightScreen(m);
        case ScreenId::NightDetail: return new NightDetailScreen(m);
        case ScreenId::Today:       return new TodayScreen(m);
        case ScreenId::TodayList:   return new TodayListScreen(m);
        case ScreenId::Menu:        return new MenuScreen(m);
        case ScreenId::Trends:      return new TrendsScreen(m);
        case ScreenId::CheckIn:     return new CheckInScreen(m, false);
        case ScreenId::CheckInTags: return new CheckInScreen(m, true);
        case ScreenId::Settings:    return new SettingsScreen(m);
        case ScreenId::Need:        return new NeedScreen(m);
        case ScreenId::About:       return new AboutScreen(m);
    }
    return nullptr;
}
