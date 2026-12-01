/**
 ******************************************************************************
 * @file    Service.hpp
 * @brief   Hybrid Clock's service. A face's service, as the SDK's faces have it: it lives as
 *          long as its GUI does (it leaves on COMMAND_APP_NOTIF_GUI_STOP, or after a five
 *          second grace if no GUI ever comes up). Step 1 (the brand pipeline) keeps it to
 *          that; the real work (the files, the sensors, the light) arrives in step 3.
 ******************************************************************************
 */

#ifndef HYBRID_CLOCK_SERVICE_HPP
#define HYBRID_CLOCK_SERVICE_HPP

#include <cstdint>

#include "SDK/Kernel/KernelProviderService.hpp"

#include "Commands.hpp"

class Service
{
public:
    explicit Service(SDK::Kernel& kernel);
    virtual ~Service() = default;

    void run();

private:
    SDK::Kernel& mKernel;
    bool         mGuiStarted = false;
};

#endif // HYBRID_CLOCK_SERVICE_HPP
