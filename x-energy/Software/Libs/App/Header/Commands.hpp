/**
 ******************************************************************************
 * @file    Commands.hpp
 * @brief   Messages between X Energy's service and its GUI (NOTES "SL2").
 *
 * Each is fixed-size, well under the kernel's 256 bytes, and a whole snapshot,
 * so the GUI keeps a copy of each and draws from it. The GUI's queue holds ten
 * messages (Docs/writing-a-clockface.md, "The GUI stops draining"): the service
 * sends six when the app opens and three a minute while it is open. Plain data,
 * header-only: the GUI links no library source.
 ******************************************************************************
 */

#ifndef XENERGY_COMMANDS_HPP
#define XENERGY_COMMANDS_HPP

#include "SDK/Messages/MessageBase.hpp"
#include "SDK/Messages/MessageTypes.hpp"

#include <cstdint>

#pragma pack(push, 4)

namespace CustomMessage {

// Service --> GUI
constexpr SDK::MessageType::Type HOME       = 0x00000001;
constexpr SDK::MessageType::Type NIGHT      = 0x00000002;
constexpr SDK::MessageType::Type TODAY      = 0x00000003;
constexpr SDK::MessageType::Type TRENDS     = 0x00000004;
constexpr SDK::MessageType::Type REGULARITY = 0x00000005;
constexpr SDK::MessageType::Type SETTINGS   = 0x00000006;

// GUI --> Service
constexpr SDK::MessageType::Type CHECK_IN  = 0x00000010;
constexpr SDK::MessageType::Type SET_SAVER = 0x00000011;
constexpr SDK::MessageType::Type SET_NEED  = 0x00000012;
constexpr SDK::MessageType::Type REFRESH   = 0x00000013;

constexpr uint8_t  kNoPoint     = 255;     ///< no Energy for that point
constexpr uint8_t  kCurvePoints = 144;     ///< the last 24 hours, ten minutes a point
constexpr uint16_t kNoMinute    = 0xFFFF;
constexpr uint8_t  kLearnNights = 3;       ///< nights before the normals are known (Baselines)

// ---------------------------------------------------------------------------------------------
// Home: Energy now and the last 24 hours
// ---------------------------------------------------------------------------------------------

enum HomeFlag : uint8_t {
    kHomeStarted   = 1u << 0,   ///< at least one minute recorded
    kHomeClockOk   = 1u << 1,   ///< the watch's clock has a date
    kHomeCharging  = 1u << 2,
    kHomeMorning   = 1u << 3,   ///< this morning's readiness is shown
    kHomeSoFar     = 1u << 4,   ///< ... and last night is not settled yet
    kHomeSaver     = 1u << 5,   ///< Battery saver is on
};

struct HomeData {
    uint32_t utc         = 0;          ///< the last minute's start
    uint16_t minuteOfDay = 0;          ///< its local time
    uint8_t  energy      = kNoPoint;   ///< whole points now
    uint8_t  label       = 0;          ///< XEnergy::Label of the last minute
    uint8_t  flags       = 0;          ///< HomeFlag
    uint8_t  learnNights = 0;          ///< nights the normals have so far
    uint8_t  readiness   = 0;          ///< this morning's (kHomeMorning)
    uint8_t  driver      = 0;          ///< XEnergy::Driver
    uint8_t  curve[kCurvePoints] = {}; ///< oldest first; the last is now; kNoPoint where none
    uint8_t  valid       = 0;          ///< 1 once the service has sent one
    uint8_t  pad[3]      = {};
};

struct Home : public SDK::MessageBase {
    HomeData d;
    Home() : SDK::MessageBase(HOME) {}
};

// ---------------------------------------------------------------------------------------------
// Last night
// ---------------------------------------------------------------------------------------------

enum NightFlag : uint8_t {
    kNightAny        = 1u << 0,   ///< there is a night to show
    kNightFound      = 1u << 1,   ///< a main sleep was found
    kNightReadiness  = 1u << 2,
    kNightHeartKnown = 1u << 3,
    kNightMotion     = 1u << 4,   ///< movement data in the small hours
    kNightSoFar      = 1u << 5,   ///< not settled yet
};

struct NightData {
    int32_t  day          = 0;   ///< the evening's date
    uint16_t startMinute  = 0;
    uint16_t endMinute    = 0;
    uint16_t asleepMin    = 0;
    uint16_t wasoMin      = 0;
    uint16_t sleepHrX10   = 0;
    uint16_t lowest30X10  = 0;
    uint16_t normalX10    = 0;   ///< the lowest 30 minutes' normal (0 still learning)
    uint16_t floorMin     = 0;   ///< minutes on the 40 bpm floor
    uint16_t needMin      = 480;
    int16_t  tempX10      = INT16_MIN;
    int16_t  tempNormX10  = INT16_MIN;
    int16_t  debt7        = 0;
    uint8_t  awakenings   = 0;
    uint8_t  efficiencyPct = 0;
    uint8_t  readiness    = 0;
    uint8_t  driver       = 0;
    uint8_t  energyBed    = kNoPoint;
    uint8_t  energyWake   = kNoPoint;
    uint8_t  flags        = 0;   ///< NightFlag
    uint8_t  learnNights  = 0;
    uint8_t  valid        = 0;
    uint8_t  pad[3]       = {};
};

struct Night : public SDK::MessageBase {
    NightData d;
    Night() : SDK::MessageBase(NIGHT) {}
};

// ---------------------------------------------------------------------------------------------
// Today
// ---------------------------------------------------------------------------------------------

enum TodayFlag : uint8_t {
    kTodayAny     = 1u << 0,   ///< a known minute today
    kTodayCheckIn = 1u << 1,   ///< a check-in today
    kTodaySinceWake = 1u << 2, ///< energyMin and energyMax are since this morning's waking, not the whole day
};

struct TodaySpell {
    uint16_t startMinute = 0;
    uint16_t minutes     = 0;
    uint8_t  kind        = 0;   ///< XEnergy::SpellKind
    uint8_t  hr          = 0;
};

struct TodayData {
    static constexpr uint8_t kSpells = 16;
    int32_t    day            = 0;
    uint16_t   restingX10     = 0;
    uint16_t   restingNormX10 = 0;
    uint16_t   napMin         = 0;
    uint16_t   restMin        = 0;
    uint16_t   raisedMin      = 0;
    uint16_t   checkInMinute  = kNoMinute;
    uint8_t    energyNow      = kNoPoint;
    uint8_t    energyMin      = kNoPoint;   ///< since waking (kTodaySinceWake), else the day's
    uint8_t    energyMax      = kNoPoint;
    uint8_t    flags          = 0;   ///< TodayFlag
    uint8_t    learnNights    = 0;
    uint8_t    feel           = 0;
    uint8_t    tags           = 0;   ///< XEnergy::CheckInTag
    uint8_t    spellCount     = 0;   ///< in spells[], the newest kept
    uint8_t    spellTotal     = 0;   ///< the day's, all told
    uint8_t    valid          = 0;
    uint8_t    pad[2]         = {};
    TodaySpell spells[kSpells] = {};
};

struct Today : public SDK::MessageBase {
    TodayData d;
    Today() : SDK::MessageBase(TODAY) {}
};

// ---------------------------------------------------------------------------------------------
// Trends: the last fourteen nights
// ---------------------------------------------------------------------------------------------

struct TrendsData {
    static constexpr uint8_t kNights = 14;
    int32_t  lastDay    = 0;   ///< the newest night's date
    uint16_t needMin    = 480;
    uint16_t normalX10  = 0;   ///< the lowest 30 minutes' normal now
    uint8_t  nights     = 0;   ///< filled from the end of the arrays
    uint8_t  valid      = 0;
    uint8_t  pad[2]     = {};
    uint16_t asleepMin[kNights]   = {};   ///< oldest first; 0 none found
    uint16_t lowest30X10[kNights] = {};   ///< 0 unknown
    uint8_t  energyWake[kNights]  = {};   ///< kNoPoint unknown
    uint8_t  dayOffset[kNights]   = {};   ///< lastDay minus each night's date
};

struct Trends : public SDK::MessageBase {
    TrendsData d;
    Trends() : SDK::MessageBase(TRENDS) {}
};

/// Regularity over the last seven days; bed and wake times and the debt over the last seven nights found.
struct RegularityData {
    int16_t  sri          = INT16_MIN;   ///< -100 to 100; INT16_MIN not enough data
    uint16_t bedMean      = kNoMinute;   ///< minute of day
    uint16_t wakeMean     = kNoMinute;
    uint16_t bedSpread    = 0;           ///< minutes (standard deviation)
    uint16_t wakeSpread   = 0;
    int16_t  debt7        = 0;           ///< minutes
    uint16_t needMin      = 480;
    uint8_t  sriDays      = 0;           ///< whole days that counted
    uint8_t  nights       = 0;           ///< nights in the times and the debt (at most seven)
    uint8_t  valid        = 0;
    uint8_t  pad[3]       = {};
};

struct Regularity : public SDK::MessageBase {
    RegularityData d;
    Regularity() : SDK::MessageBase(REGULARITY) {}
};

// ---------------------------------------------------------------------------------------------
// Settings and About
// ---------------------------------------------------------------------------------------------

struct SettingsData {
    uint16_t needMin      = 480;
    uint16_t daysRecorded = 0;
    uint16_t starts       = 0;
    uint8_t  saver        = 0;
    uint8_t  clockOk      = 0;
    uint32_t writeErrors  = 0;
    char     version[16]  = {};
    uint8_t  valid        = 0;
    uint8_t  pad[3]       = {};
};

struct Settings : public SDK::MessageBase {
    SettingsData d;
    Settings() : SDK::MessageBase(SETTINGS) {}
};

// ---------------------------------------------------------------------------------------------
// GUI --> Service
// ---------------------------------------------------------------------------------------------

struct CheckIn : public SDK::MessageBase {
    uint8_t feel = 0;   ///< 1 to 5
    uint8_t tags = 0;   ///< XEnergy::CheckInTag
    CheckIn() : SDK::MessageBase(CHECK_IN) {}
};

struct SetSaver : public SDK::MessageBase {
    uint8_t on = 0;
    SetSaver() : SDK::MessageBase(SET_SAVER) {}
};

struct SetNeed : public SDK::MessageBase {
    uint16_t minutes = 480;
    SetNeed() : SDK::MessageBase(SET_NEED) {}
};

/// Everything again (the GUI asks when a screen it builds has no data yet).
struct Refresh : public SDK::MessageBase {
    Refresh() : SDK::MessageBase(REFRESH) {}
};

static_assert(sizeof(Home) <= 256, "a message must fit the kernel's 256 bytes");
static_assert(sizeof(Night) <= 256, "a message must fit the kernel's 256 bytes");
static_assert(sizeof(Today) <= 256, "a message must fit the kernel's 256 bytes");
static_assert(sizeof(Trends) <= 256, "a message must fit the kernel's 256 bytes");
static_assert(sizeof(Regularity) <= 256, "a message must fit the kernel's 256 bytes");
static_assert(sizeof(Settings) <= 256, "a message must fit the kernel's 256 bytes");

} // namespace CustomMessage

#pragma pack(pop)

#endif // XENERGY_COMMANDS_HPP
