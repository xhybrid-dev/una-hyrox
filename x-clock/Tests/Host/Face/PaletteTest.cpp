#include <gtest/gtest.h>

#include "gui/Palette.hpp"

using namespace HybridClock;

namespace
{
// The panel keeps two bits a channel: 0, 85, 170 or 255, which the code writes as 0x00, 0x40, 0x80 or 0xC0.
bool onGrid(uint32_t rgb)
{
    for (int shift : {16, 8, 0}) {
        const uint32_t ch = (rgb >> shift) & 0xFFu;
        if (ch != 0x00 && ch != 0x40 && ch != 0x80 && ch != 0xC0) {
            return false;
        }
    }
    return true;
}
} // namespace

TEST(Palette, EveryColourIsOnTheWatchsGrid)
{
    const uint32_t all[] = {Palette::kBlack, Palette::kWhite, Palette::kSilver, Palette::kSlate, Palette::kYellow,
                            Palette::kOlive, Palette::kOliveD, Palette::kOrange, Palette::kRed,   Palette::kGreen,
                            Palette::kTeal,  Palette::kTealD};
    for (uint32_t c : all) {
        EXPECT_TRUE(onGrid(c)) << std::hex << c;
        EXPECT_TRUE(onGrid(Palette::dim(c))) << std::hex << c;   // and one level down
    }
}

TEST(Palette, TheBrandYellowIsExact)
{
    // #FADB5C lands on (255, 255, 85): the value the family's icons already use
    EXPECT_EQ(Palette::kYellow, 0xC0C040u);
}

TEST(Palette, EveryToneIsOnTheGridByDayAndByNight)
{
    for (uint8_t t = 0; t <= static_cast<uint8_t>(Tone::Grey); ++t) {
        EXPECT_TRUE(onGrid(Palette::tone(t, false))) << int(t);
        EXPECT_TRUE(onGrid(Palette::tone(t, true))) << int(t);
        EXPECT_NE(Palette::tone(t, true), Palette::tone(t, false)) << int(t);   // the night is a level down
    }
    EXPECT_TRUE(onGrid(Palette::tone(200, false)));   // an unknown tone falls back to white
}

TEST(Palette, TheNightDropsOneLevelAndNeverBelowBlack)
{
    EXPECT_EQ(Palette::dim(0xC0C0C0), 0x808080u);
    EXPECT_EQ(Palette::dim(0x404040), 0x000000u);
    EXPECT_EQ(Palette::dim(0x000000), 0x000000u);
    EXPECT_EQ(Palette::dim(Palette::kYellow), 0x808000u);
}
