/**
 ******************************************************************************
 * @file    Record.hpp
 * @brief   A minute as X Energy keeps it on the watch: 16 bytes in a ring file
 *          of ten days, one slot per UTC minute (x-energy/docs/NOTES.md, "SL2").
 *
 * The record carries everything the rules read (Minute), so a recorded day
 * replays exactly (every recorded night is a test), plus the minute's label
 * and Energy once settled. Little-endian, byte by byte, so the host tools read
 * the watch's files as they are.
 *
 * Layout:
 *   0-3   utc (the minute's start, UTC seconds)
 *   4-5   local offset, minutes (local minus UTC)
 *   6     largest 5-second arm step, tenths of a degree, capped at 255
 *   7     the minute's summed angle change, tenths, capped at 255
 *   8     good heart rate (trust 2 or more), bpm; 0 none
 *   9     its lowest; 0 none
 *   10    heart rate at Race's gate, bpm; 0 none
 *   11    flags: MinuteFlag (low four bits), kRecordSettled; the top three bits are zero
 *   12-13 temperature, tenths of a degree C; INT16_MIN none
 *   14    label (Label)
 *   15    Energy at the minute's end, 0 to 100; 255 none
 *
 * The caps lose nothing a rule reads: still is a step of 5 degrees or less,
 * frozen a change under 0.2 degrees (Tests/Host/RecordTest replays the probe
 * week through records and gets the same golden). Pure, no heap.
 ******************************************************************************
 */

#ifndef XENERGY_RECORD_HPP
#define XENERGY_RECORD_HPP

#include <cstddef>
#include <cstdint>

#include "Minute.hpp"

namespace XEnergy
{

constexpr size_t  kRecordBytes   = 16;
constexpr uint8_t kRecordSettled = 0x10;   ///< the label and Energy are final
constexpr uint8_t kNoEnergy      = 255;

/// A minute as the ring keeps it.
struct Stored {
    Minute  minute;
    Label   label   = Label::Unknown;
    uint8_t energy  = kNoEnergy;   ///< whole points at the minute's end
    bool    settled = false;
};

/// The minute's local offset from UTC in minutes, from its local day and minute of day.
int16_t tzOffsetMin(const Minute& m);

void encodeRecord(const Stored& s, uint8_t* out);
/// False for a record that cannot be one of ours (an unwritten slot, garbage, another version).
bool decodeRecord(const uint8_t* in, Stored& s);

namespace Ring
{
constexpr uint32_t kDays        = 10;
constexpr uint32_t kSlots       = kDays * 1440u;
constexpr uint32_t kHeaderBytes = 32;
constexpr uint32_t kFileBytes   = kHeaderBytes + kSlots * kRecordBytes;
constexpr uint8_t  kVersion     = 1;

inline uint32_t slotOf(uint32_t utc)
{
    return (utc / 60u) % kSlots;
}
inline uint32_t offsetOf(uint32_t utc)
{
    return kHeaderBytes + slotOf(utc) * static_cast<uint32_t>(kRecordBytes);
}
/// The record read from @p utc's slot is that minute, not one from an earlier lap of the ring.
inline bool isMinute(const Stored& s, uint32_t utc)
{
    return s.minute.utc / 60u == utc / 60u;
}

/// "XEMR", the version, the record size and the slot count; the rest zero.
void writeHeader(uint8_t* out);
bool headerOk(const uint8_t* in);
} // namespace Ring

} // namespace XEnergy

#endif // XENERGY_RECORD_HPP
