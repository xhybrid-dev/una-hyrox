/**
 ******************************************************************************
 * @file    StateCodec.hpp
 * @brief   X Energy's state.bin: everything the resident app needs after a
 *          restart, beside the minute ring (x-energy/docs/NOTES.md, "SL2").
 *
 * "XEST", a version, the payload's length, the payload, then a CRC-32 of all
 * before it. Little-endian, byte by byte, so the host tools read the watch's
 * file as it is. The payload is the Tracker's state, the History and a few of
 * the app's own values. Written through SafeFile (tmp, then bak, then the file)
 * every 5 minutes and at each settle. Pure, no heap.
 ******************************************************************************
 */

#ifndef XENERGY_STATE_CODEC_HPP
#define XENERGY_STATE_CODEC_HPP

#include <cstddef>
#include <cstdint>

#include "CheckIn.hpp"
#include "History.hpp"
#include "Tracker.hpp"

namespace XEnergy
{

constexpr uint16_t kStateVersion  = 1;
constexpr size_t   kStateMaxBytes = 4096;

/// The app's own values that outlive a restart.
struct AppExtras {
    CheckIn  lastCheckIn;
    uint32_t firstUtc = 0;   ///< the first minute ever recorded
    uint16_t starts   = 0;   ///< times the service has started
    uint8_t  zones[5] = {};  ///< the watch's heart-rate zones last used (energy_replay reads them)
};

enum class StateLoad : uint8_t {
    Ok,
    Empty,          ///< no bytes: a first start
    NotOurs,        ///< the wrong magic
    OtherVersion,   ///< ours, from another version
    Corrupt,        ///< the length, the CRC or a value is wrong
};

/// Returns the bytes written, 0 if @p cap is too small.
size_t encodeState(const TrackerState& t, const History& h, const AppExtras& x, uint8_t* out, size_t cap);

/// Anything but Ok leaves all three empty (a first start).
StateLoad decodeState(const uint8_t* in, size_t len, TrackerState& t, History& h, AppExtras& x);

} // namespace XEnergy

#endif // XENERGY_STATE_CODEC_HPP
