/**
 ******************************************************************************
 * @file    Commands.hpp
 * @brief   Messages between Hybrid Clock's service and its GUI. Fixed size, each under
 *          the kernel's 256-byte message (asserted in Service.cpp).
 *
 * The service sends snapshots, never deltas: the GUI's queue holds ten messages and is
 * drained only while the face is on screen, so after a spell off screen it sees the last
 * ten sent (Docs/writing-a-clockface.md). The GUI asks for everything again when it
 * resumes, and keeps its own clock in between (FaceClock.hpp), so the time never depends
 * on the service being alive: the probe's service was dead for an hour or more after
 * some apps ran.
 ******************************************************************************
 */

#ifndef HYBRID_CLOCK_COMMANDS_HPP
#define HYBRID_CLOCK_COMMANDS_HPP

#include <cstdint>

#include "SDK/Messages/MessageBase.hpp"
#include "SDK/Messages/MessageTypes.hpp"

#include "FaceView.hpp"

#pragma pack(push, 4)

namespace CustomMessage {

// Service --> GUI
constexpr SDK::MessageType::Type FACE_VIEW  = 0x00000001;
constexpr SDK::MessageType::Type FACE_CLOCK = 0x00000002;
constexpr SDK::MessageType::Type FACE_WAKE  = 0x00000003;

// GUI --> Service
constexpr SDK::MessageType::Type GUI_REFRESH = 0x00000010;
constexpr SDK::MessageType::Type GUI_REPORT  = 0x00000011;
constexpr SDK::MessageType::Type GUI_LIFE    = 0x00000012;

/// Service --> GUI: the rim, the voice, the bottom band, whole.
struct FaceView : public SDK::MessageBase {
    HybridClock::FaceView d;
    FaceView() : SDK::MessageBase(FACE_VIEW) {}
};

/// Service --> GUI: the local time and date, once a minute and on request.
struct FaceClock : public SDK::MessageBase {
    HybridClock::ClockData d;
    FaceClock() : SDK::MessageBase(FACE_CLOCK) {}
};

/// Service --> GUI: the screen was just lit by a raise: play the flourish.
struct FaceWake : public SDK::MessageBase {
    FaceWake() : SDK::MessageBase(FACE_WAKE) {}
};

/// GUI --> Service: "I am back on screen, send everything again."
struct GuiRefresh : public SDK::MessageBase {
    GuiRefresh() : SDK::MessageBase(GUI_REFRESH) {}
};

/// GUI --> Service: every 50 frames while the GUI is being ticked. Running totals since the GUI started.
struct GuiReport : public SDK::MessageBase {
    uint32_t frames   = 0;
    uint16_t resumes  = 0;
    uint16_t suspends = 0;
    uint8_t  clockSource = 0;   ///< 0 the service's last push, 1 the GUI's own reading of time()
    uint8_t  pad[3]   = {};
    GuiReport() : SDK::MessageBase(GUI_REPORT) {}
};

/// GUI --> Service: the kernel gave the display to this face (1) or took it away (2).
struct GuiLife : public SDK::MessageBase {
    uint8_t  kind   = 0;
    uint8_t  pad[3] = {};
    uint32_t frames = 0;
    GuiLife() : SDK::MessageBase(GUI_LIFE) {}
};

} // namespace CustomMessage

#pragma pack(pop)

#endif // HYBRID_CLOCK_COMMANDS_HPP
