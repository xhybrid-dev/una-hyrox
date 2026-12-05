/**
 ******************************************************************************
 * @file    CheckIn.hpp
 * @brief   The optional check-in (Jon, 5 December 2026): how you feel, 1 to 5,
 *          and a few tags, logged as a line. What you say, not what the watch
 *          measures: it is shown beside the numbers, never turned into a score.
 *
 * Pure, header-only (the GUI shows the words), no heap.
 ******************************************************************************
 */

#ifndef XENERGY_CHECK_IN_HPP
#define XENERGY_CHECK_IN_HPP

#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace XEnergy
{

enum CheckInTag : uint8_t {
    kTagCaffeine = 1u << 0,
    kTagAlcohol  = 1u << 1,
    kTagLateMeal = 1u << 2,
    kTagUnwell   = 1u << 3,
    kTagAll      = 0x0F,
};

struct CheckIn {
    uint32_t utc  = 0;
    uint8_t  feel = 0;   ///< 1 (very stressed) to 5 (calm); 0 not given
    uint8_t  tags = 0;   ///< CheckInTag
};

/// 1 to 5, as the wearer reads them.
inline const char* feelWord(uint8_t feel)
{
    switch (feel) {
        case 1: return "Very stressed";
        case 2: return "Stressed";
        case 3: return "OK";
        case 4: return "Good";
        case 5: return "Calm";
    }
    return "";
}

/// "utc,feel,tags\n"; returns the length, 0 if @p cap is too small or the check-in is invalid.
inline size_t formatCheckIn(const CheckIn& c, char* out, size_t cap)
{
    if (out == nullptr || cap == 0 || c.feel < 1 || c.feel > 5) {
        return 0;
    }
    const int n = std::snprintf(out, cap, "%lu,%u,%u\n", static_cast<unsigned long>(c.utc),
                                static_cast<unsigned>(c.feel), static_cast<unsigned>(c.tags & kTagAll));
    if (n <= 0 || static_cast<size_t>(n) >= cap) {
        out[0] = '\0';
        return 0;
    }
    return static_cast<size_t>(n);
}

/// Parses one line written by formatCheckIn. False on anything else.
inline bool parseCheckIn(const char* line, size_t len, CheckIn& out)
{
    if (line == nullptr) {
        return false;
    }
    uint32_t v[3] = {0, 0, 0};
    size_t field = 0;
    bool digits = false;
    for (size_t i = 0; i < len && line[i] != '\0' && line[i] != '\n' && line[i] != '\r'; ++i) {
        const char ch = line[i];
        if (ch == ',') {
            if (!digits || ++field > 2) {
                return false;
            }
            digits = false;
        } else if (ch >= '0' && ch <= '9') {
            if (v[field] > 429496728u) {
                return false;
            }
            v[field] = v[field] * 10u + static_cast<uint32_t>(ch - '0');
            digits = true;
        } else {
            return false;
        }
    }
    if (field != 2 || !digits || v[1] < 1 || v[1] > 5 || v[2] > kTagAll) {
        return false;
    }
    out.utc = v[0];
    out.feel = static_cast<uint8_t>(v[1]);
    out.tags = static_cast<uint8_t>(v[2]);
    return true;
}

} // namespace XEnergy

#endif // XENERGY_CHECK_IN_HPP
