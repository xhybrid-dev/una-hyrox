/**
 ******************************************************************************
 * @file    AppConfigFields.hpp
 * @brief   X Energy's settings the companion phone app can edit (NOTES "SL2").
 ******************************************************************************
 * Declared here in C++ and again in Resources/app-manifest.json. The two must
 * agree; CI checks that with
 *   validate_app_config.py --check Resources/app-manifest.json \
 *       --check-bounds Software/Libs/App/Sources/AppConfigFields.cpp
 * Keep the table one entry per line with plain literals: the form the checker
 * parses (una-sdk Docs/app-config-fields.md 5.1). The watch's Settings screen
 * writes the same file (AppConfig set and save, as HybridX Streak's Opens on),
 * and the service reads it again each time the app opens, because a resident
 * service otherwise keeps the values it started with (ibid. 7.2).
 ******************************************************************************
 */

#ifndef XENERGY_APP_CONFIG_FIELDS_HPP
#define XENERGY_APP_CONFIG_FIELDS_HPP

#include <cstddef>
#include <cstdint>

#include "SDK/AppConfig/AppConfig.hpp"

namespace XEnergyConfig
{

/// The values file the companion app writes, as declared by "configFile".
constexpr const char* kFileName = "app_config.json";

constexpr const char* kSleepNeedMin  = "sleepNeedMin";
constexpr const char* kBatterySaver  = "batterySaver";

constexpr int32_t kNeedDefault = 480;   ///< 8 hours (Jon, 5 December 2026)
constexpr int32_t kNeedMin     = 360;
constexpr int32_t kNeedMax     = 600;
constexpr int32_t kNeedStep    = 15;

extern const SDK::AppConfig::Field kFields[];
extern const size_t kFieldCount;

} // namespace XEnergyConfig

#endif // XENERGY_APP_CONFIG_FIELDS_HPP
