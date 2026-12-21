#include "FaceConfig.hpp"

namespace HybridClock
{

namespace
{
bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\r'; }
char lower(char c) { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + 32) : c; }

/// A decimal like "3", "3.0" or "0.25" as hundredths, up to two decimals read. False if it is anything else.
bool decimalX100(const char* s, size_t n, uint32_t& out)
{
    size_t i = 0;
    uint32_t whole = 0, frac = 0, fracDigits = 0;
    bool any = false;
    for (; i < n && s[i] >= '0' && s[i] <= '9'; ++i) {
        whole = whole * 10u + static_cast<uint32_t>(s[i] - '0');
        if (whole > 9999u) {
            return false;
        }
        any = true;
    }
    if (i < n && s[i] == '.') {
        ++i;
        for (; i < n && s[i] >= '0' && s[i] <= '9'; ++i) {
            if (fracDigits < 2) {
                frac = frac * 10u + static_cast<uint32_t>(s[i] - '0');
                ++fracDigits;
            }
            any = true;
        }
    }
    if (!any || i != n) {
        return false;
    }
    if (fracDigits == 1) {
        frac *= 10u;
    }
    out = whole * 100u + frac;
    return true;
}

bool wordIs(const char* s, size_t n, const char* w)
{
    size_t k = 0;
    for (; k < n && w[k] != '\0'; ++k) {
        if (lower(s[k]) != w[k]) {
            return false;
        }
    }
    return k == n && w[k] == '\0';
}

bool uintOf(const char* s, size_t n, uint32_t& out)
{
    if (n == 0 || n > 5) {
        return false;
    }
    uint32_t v = 0;
    for (size_t i = 0; i < n; ++i) {
        if (s[i] < '0' || s[i] > '9') {
            return false;
        }
        v = v * 10u + static_cast<uint32_t>(s[i] - '0');
    }
    out = v;
    return true;
}
} // namespace

FaceConfig parseFaceText(const char* text, size_t len)
{
    FaceConfig c;
    if (text == nullptr) {
        return c;
    }
    size_t i = 0;
    while (i < len) {
        // One line [i, e).
        size_t e = i;
        while (e < len && text[e] != '\n' && text[e] != '\0') {
            ++e;
        }
        size_t a = i, b = e;
        while (a < b && isSpace(text[a])) {
            ++a;
        }
        while (b > a && isSpace(text[b - 1])) {
            --b;
        }
        size_t eq = a;
        while (eq < b && text[eq] != '=') {
            ++eq;
        }
        if (eq < b) {
            size_t ke = eq;
            while (ke > a && isSpace(text[ke - 1])) {
                --ke;
            }
            size_t vs = eq + 1;
            while (vs < b && isSpace(text[vs])) {
                ++vs;
            }
            const char* key = text + a;
            const size_t kn = ke - a;
            const char* val = text + vs;
            const size_t vn = b - vs;
            uint32_t v = 0;
            if (wordIs(key, kn, "high")) {
                if (decimalX100(val, vn, v) && v >= 100u && v <= 1000u) {
                    c.highX100 = static_cast<uint16_t>(v);
                }
            } else if (wordIs(key, kn, "low")) {
                if (decimalX100(val, vn, v) && v >= 5u && v <= 200u) {
                    c.lowX100 = static_cast<uint16_t>(v);
                }
            } else if (wordIs(key, kn, "floor")) {
                if (decimalX100(val, vn, v) && v <= 500u) {
                    c.floorX10 = static_cast<uint16_t>(v / 10u);
                }
            } else if (wordIs(key, kn, "light")) {
                if (wordIs(val, vn, "on")) {
                    c.light.setting = LightSetting::On;
                } else if (wordIs(val, vn, "off")) {
                    c.light.setting = LightSetting::Off;
                } else if (wordIs(val, vn, "auto")) {
                    c.light.setting = LightSetting::Auto;
                }
            } else if (wordIs(key, kn, "light_ms")) {
                if (uintOf(val, vn, v)) {
                    c.light.timeoutMs = static_cast<uint16_t>(v < kLightTimeoutMinMs ? kLightTimeoutMinMs
                                                              : (v > kLightTimeoutMaxMs ? kLightTimeoutMaxMs : v));
                }
            } else if (wordIs(key, kn, "morning")) {
                if (uintOf(val, vn, v) && v >= kMorningMinHour && v <= kMorningMaxHour) {
                    c.morningHour = static_cast<uint8_t>(v);
                }
            } else if (wordIs(key, kn, "quiet")) {
                // "22-6" or "22 6"
                size_t sep = 0;
                while (sep < vn && val[sep] != '-' && !isSpace(val[sep])) {
                    ++sep;
                }
                size_t second = sep;
                while (second < vn && (val[second] == '-' || isSpace(val[second]))) {
                    ++second;
                }
                uint32_t from = 0, to = 0;
                if (sep > 0 && second < vn && uintOf(val, sep, from) && uintOf(val + second, vn - second, to) &&
                    from <= 23u && to <= 23u) {
                    c.light.quietFrom = static_cast<uint8_t>(from);
                    c.light.quietTo   = static_cast<uint8_t>(to);
                }
            }
        }
        i = e + 1;
    }
    // "low" must stay under "high": a face whose low reaches high has no low days.
    if (c.lowX100 >= c.highX100) {
        c.lowX100  = FaceConfig().lowX100;
        c.highX100 = FaceConfig().highX100;
    }
    return c;
}

} // namespace HybridClock
