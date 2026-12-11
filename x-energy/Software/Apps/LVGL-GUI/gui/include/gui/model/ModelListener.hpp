/**
 ******************************************************************************
 * @file    ModelListener.hpp
 * @brief   What a screen can hear from the Model. Every hook defaults to nothing.
 ******************************************************************************
 */

#ifndef XENERGY_MODEL_LISTENER_HPP
#define XENERGY_MODEL_LISTENER_HPP

class ModelListener
{
public:
    virtual ~ModelListener() = default;

    /// A new snapshot from the service.
    virtual void onHome() {}
    virtual void onNight() {}
    virtual void onToday() {}
    virtual void onTrends() {}
    virtual void onRegularity() {}
    virtual void onSettings() {}

    /// No button for the screen timeout (Model::kScreenTimeoutSteps).
    virtual void onIdleTimeout() {}

    /// The GUI left the screen (the user opened another app or the launcher).
    virtual void onSuspend() {}
};

#endif // XENERGY_MODEL_LISTENER_HPP
