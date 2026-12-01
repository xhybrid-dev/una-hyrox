/**
 ******************************************************************************
 * @file    Service.cpp
 * @brief   Hybrid Clock's service (see the header).
 ******************************************************************************
 */

#include "Service.hpp"

#include "SDK/Messages/CommandMessages.hpp"
#include "SDK/Messages/MessageGuard.hpp"

#define LOG_MODULE_PRX      "HybridClock"
#define LOG_MODULE_LEVEL    LOG_LEVEL_INFO
#include "SDK/UnaLogger/Logger.h"

static_assert(sizeof(CustomMessage::FaceView) <= 256, "a message must fit the kernel's 256 bytes");
static_assert(sizeof(CustomMessage::FaceClock) <= 256, "a message must fit the kernel's 256 bytes");
static_assert(sizeof(CustomMessage::GuiReport) <= 256, "a message must fit the kernel's 256 bytes");
static_assert(sizeof(CustomMessage::GuiLife) <= 256, "a message must fit the kernel's 256 bytes");

namespace
{
constexpr uint32_t kStartupGraceMs = 5000;   ///< a GUI that has not come up by then is not coming
}

Service::Service(SDK::Kernel& kernel)
    : mKernel(SDK::KernelProviderService::GetInstance().getKernel())
{
    (void)kernel;
}

void Service::run()
{
    LOG_INFO("Hybrid Clock service started\n");
    const uint32_t startMs = mKernel.sys.getTimeMs();
    while (true) {
        uint32_t wait = 60000u;
        if (!mGuiStarted) {
            const uint32_t elapsed = static_cast<uint32_t>(mKernel.sys.getTimeMs() - startMs);
            if (elapsed >= kStartupGraceMs) {
                LOG_INFO("no GUI came up: leaving\n");
                return;
            }
            wait = kStartupGraceMs - elapsed;
        }
        SDK::MessageBase* msg = nullptr;
        if (!mKernel.comm.getMessage(msg, wait)) {
            continue;
        }
        bool leave = false;
        switch (msg->getType()) {
            case SDK::MessageType::COMMAND_APP_STOP:
            case SDK::MessageType::COMMAND_APP_NOTIF_GUI_STOP:
                leave = true;   // a face's service is its GUI's
                break;
            case SDK::MessageType::COMMAND_APP_NOTIF_GUI_RUN:
                mGuiStarted = true;
                break;
            default:
                break;
        }
        mKernel.comm.releaseMessage(msg);
        if (leave) {
            return;
        }
    }
}
