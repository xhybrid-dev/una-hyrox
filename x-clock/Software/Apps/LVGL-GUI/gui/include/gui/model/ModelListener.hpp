/**
 ******************************************************************************
 * @file    ModelListener.hpp
 * @brief   What Hybrid Clock's screen hears from its model.
 ******************************************************************************
 */

#ifndef MODEL_LISTENER_HPP
#define MODEL_LISTENER_HPP

class ModelListener
{
public:
    virtual ~ModelListener() = default;

    /// A new view or a new time.
    virtual void onChanged() {}
    /// The screen was lit by a raise: play the flourish.
    virtual void onWake() {}
    /// Once a frame (10 a second), for what animates.
    virtual void onFrame() {}
};

#endif // MODEL_LISTENER_HPP
