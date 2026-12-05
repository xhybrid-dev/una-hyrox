// The screens' words and numbers (Text.hpp).
#include <gtest/gtest.h>

#include <cstring>
#include <string>

#include "Text.hpp"

using namespace XEnergy;

// The probe's CivilDate.hpp comes first on the tests' include path, so the dates as numbers.
constexpr int32_t kDec3 = 20790;   // 2026-12-03
constexpr int32_t kDec4 = 20791;

TEST(Text, Numbers)
{
    char b[24];
    Text::clock(7 * 60 + 5, b, sizeof(b));
    EXPECT_STREQ(b, "07:05");
    Text::duration(452, b, sizeof(b));
    EXPECT_STREQ(b, "7h 32m");
    Text::duration(420, b, sizeof(b));
    EXPECT_STREQ(b, "7h");
    Text::duration(45, b, sizeof(b));
    EXPECT_STREQ(b, "45m");
    Text::duration(0, b, sizeof(b));
    EXPECT_STREQ(b, "0m");
    Text::tenths(473, b, sizeof(b));
    EXPECT_STREQ(b, "47.3");
    Text::tenths(-4, b, sizeof(b));
    EXPECT_STREQ(b, "-0.4");
    Text::signedWhole(3, b, sizeof(b));
    EXPECT_STREQ(b, "+3");
    Text::signedWhole(-2, b, sizeof(b));
    EXPECT_STREQ(b, "-2");
    Text::signedWhole(0, b, sizeof(b));
    EXPECT_STREQ(b, "0");
    EXPECT_EQ(Text::duration(452, b, 4), 0u);   // too small: nothing claimed
    Text::learning(0, 3, b, sizeof(b));
    EXPECT_STREQ(b, "Learning: night 1 of 3");
    Text::learning(5, 3, b, sizeof(b));
    EXPECT_STREQ(b, "Learning: night 3 of 3");
}

TEST(Text, Days)
{
    EXPECT_STREQ(Text::weekdayShort(Text::weekdayOf(kDec4)), "Fri");
    EXPECT_STREQ(Text::weekdayShort(Text::weekdayOf(0)), "Thu");
    EXPECT_STREQ(Text::weekdayShort(Text::weekdayOf(-1)), "Wed");
}

TEST(Text, WordsNeverClaimWhatTheWatchCannotKnow)
{
    // A wellness app: none of the words the screens use says stress (the check-in's own words
    // are what the wearer says), Body Battery, or anything diagnosed.
    const char* banned[] = {"tress", "Body Battery", "anxiety", "apnoea", "apnea", "illness", "rhythm"};
    auto check = [&](const char* w) {
        for (const char* b : banned) {
            EXPECT_EQ(std::strstr(w, b), nullptr) << w;
        }
    };
    for (uint8_t l = 0; l <= static_cast<uint8_t>(Label::Awake); ++l) {
        check(Text::stateWord(static_cast<Label>(l), false));
    }
    check(Text::stateWord(Label::Awake, true));
    for (uint8_t d = 0; d <= static_cast<uint8_t>(Driver::SleepDebt); ++d) {
        check(Text::driverWord(static_cast<Driver>(d)));
    }
    for (uint8_t k = 0; k <= static_cast<uint8_t>(SpellKind::RaisedRest); ++k) {
        check(Text::spellWord(static_cast<SpellKind>(k)));
    }
    for (uint8_t e = 0; e <= 100; ++e) {
        check(Text::energyWord(e));
    }
    EXPECT_STREQ(Text::stateWord(Label::RaisedRest, false), "Still, heart rate up");
    EXPECT_STREQ(Text::energyWord(75), "High");
    EXPECT_STREQ(Text::energyWord(24), "Very low");
}
