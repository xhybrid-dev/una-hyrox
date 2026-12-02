/**
 ******************************************************************************
 * @file    FaceStore.hpp
 * @brief   The face's own small files, in its own folder: face.txt (settings, put there over USB) and
 *          history.txt (the watch's own movement, a fortnight of "day,active" lines). Pure of the kernel.
 *
 * The history is written to a new file and swapped in, so a reboot mid-write leaves one good copy; a
 * file that does not read starts an empty history, never a crash.
 ******************************************************************************
 */

#ifndef HYBRID_CLOCK_FACE_STORE_HPP
#define HYBRID_CLOCK_FACE_STORE_HPP

#include <cstddef>
#include <cstdint>

#include "DayHistory.hpp"
#include "FaceConfig.hpp"

#include "SDK/Interfaces/IFileSystem.hpp"

namespace HybridClock
{

inline constexpr const char* kConfigPath     = "face.txt";
inline constexpr const char* kHistoryPath    = "history.txt";
inline constexpr const char* kHistoryNewPath = "history.new";
inline constexpr size_t      kStoreScratch   = 320;   ///< a fortnight is about 140 bytes; face.txt a few lines

/// face.txt, or the defaults when it is absent or unreadable. @p found tells which.
FaceConfig loadConfig(SDK::Interface::IFileSystem& fs, char* scratch, size_t cap, bool* found = nullptr);

/// history.txt (or the new copy a crash left behind). False: none read, the history is empty.
bool loadHistory(SDK::Interface::IFileSystem& fs, char* scratch, size_t cap, DayHistory& h);

/// Write history.txt. False if it could not be written.
bool saveHistory(SDK::Interface::IFileSystem& fs, char* scratch, size_t cap, const DayHistory& h);

} // namespace HybridClock

#endif // HYBRID_CLOCK_FACE_STORE_HPP
