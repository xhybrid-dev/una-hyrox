#include <gtest/gtest.h>

#include <cstring>
#include <string>

#include "CurrentBurst.hpp"
#include "LightLog.hpp"
#include "LightPolicy.hpp"

using namespace ClockProbe;

namespace
{
LightConfig parse(const char* s)
{
    return parseLightText(s, std::strlen(s));
}

/// A raise that would be lit: light on today, a real clock, daytime, the face in front, nothing lately.
LightInput lit()
{
    LightInput in;
    in.lightToday     = true;
    in.clockValid     = true;
    in.charging       = false;
    in.hour           = 12;
    in.guiReportAgeMs = 2000;
    in.sinceLastMs    = kNever;
    return in;
}
} // namespace

// ---- light.txt ----------------------------------------------------------------------------------

TEST(LightText, NoFileOrJunkIsAutoWithTheDefaults)
{
    // None of these is one of the three words on its own, so all are junk (or empty).
    for (const char* s : {"", "   ", "\n", "maybe", "onward", "on3000", "ON/OFF", "-1", "3000 on"}) {
        const LightConfig c = parse(s);
        EXPECT_EQ(c.setting, LightSetting::Auto) << s;
        EXPECT_EQ(c.timeoutMs, kLightTimeoutDefaultMs) << s;
        EXPECT_EQ(c.quietFrom, kQuietFromDefault) << s;
        EXPECT_EQ(c.quietTo, kQuietToDefault) << s;
    }
    const LightConfig n = parseLightText(nullptr, 5);
    EXPECT_EQ(n.setting, LightSetting::Auto);
}

TEST(LightText, TheThreeWords)
{
    EXPECT_EQ(parse("on").setting, LightSetting::On);
    EXPECT_EQ(parse("off").setting, LightSetting::Off);
    EXPECT_EQ(parse("auto").setting, LightSetting::Auto);
    EXPECT_EQ(parse("  On\r\n").setting, LightSetting::On);
    EXPECT_EQ(parse("OFF").setting, LightSetting::Off);
    EXPECT_STREQ(lightSettingName(LightSetting::On), "on");
    EXPECT_STREQ(lightSettingName(LightSetting::Off), "off");
    EXPECT_STREQ(lightSettingName(LightSetting::Auto), "auto");
}

TEST(LightText, TheTimeoutAndTheQuietHoursFollowTheWord)
{
    LightConfig c = parse("on 5000");
    EXPECT_EQ(c.setting, LightSetting::On);
    EXPECT_EQ(c.timeoutMs, 5000u);
    EXPECT_EQ(c.quietFrom, kQuietFromDefault);
    EXPECT_EQ(c.quietTo, kQuietToDefault);

    c = parse("on 3000 23 5\n");
    EXPECT_EQ(c.timeoutMs, 3000u);
    EXPECT_EQ(c.quietFrom, 23);
    EXPECT_EQ(c.quietTo, 5);

    c = parse("auto\t4000\t0\t0");
    EXPECT_EQ(c.timeoutMs, 4000u);
    EXPECT_EQ(c.quietFrom, 0);
    EXPECT_EQ(c.quietTo, 0);
    EXPECT_FALSE(inQuietHours(3, c.quietFrom, c.quietTo));   // from == to: never quiet
}

TEST(LightText, TheTimeoutIsClamped)
{
    EXPECT_EQ(parse("on 10").timeoutMs, kLightTimeoutMinMs);
    EXPECT_EQ(parse("on 0").timeoutMs, kLightTimeoutMinMs);
    EXPECT_EQ(parse("on 60000").timeoutMs, kLightTimeoutMaxMs);
    EXPECT_EQ(parse("on 99999").timeoutMs, kLightTimeoutMaxMs);
    EXPECT_EQ(parse("on 1000").timeoutMs, 1000u);
    EXPECT_EQ(parse("on 10000").timeoutMs, 10000u);
}

TEST(LightText, ABadNumberOrHourEndsTheLineAndTheRestKeepTheirDefaults)
{
    LightConfig c = parse("on 3000 25 5");   // 25 is not an hour: neither hour is taken
    EXPECT_EQ(c.timeoutMs, 3000u);
    EXPECT_EQ(c.quietFrom, kQuietFromDefault);
    EXPECT_EQ(c.quietTo, kQuietToDefault);

    c = parse("on 3000 21 24");   // the first hour is good, the second is not
    EXPECT_EQ(c.quietFrom, 21);
    EXPECT_EQ(c.quietTo, kQuietToDefault);

    c = parse("off abc 21 7");   // a word where the timeout belongs: the default, and the hours are not read
    EXPECT_EQ(c.setting, LightSetting::Off);
    EXPECT_EQ(c.timeoutMs, kLightTimeoutDefaultMs);
    EXPECT_EQ(c.quietFrom, kQuietFromDefault);

    c = parse("on 123456789012");   // too many digits: not a number
    EXPECT_EQ(c.timeoutMs, kLightTimeoutDefaultMs);
}

TEST(LightText, TheTextIsReadOnlyToItsLength)
{
    // "on 9999" followed by more text that the length excludes
    const char* s = "on 9999 1 2";
    const LightConfig c = parseLightText(s, 7);
    EXPECT_EQ(c.timeoutMs, 9999u);
    EXPECT_EQ(c.quietFrom, kQuietFromDefault);
}

// ---- which days ---------------------------------------------------------------------------------

TEST(LightDay, AutoIsOnForAnOddLocalDayOnly)
{
    EXPECT_TRUE(lightOn(LightSetting::Auto, 20787));    // 30 Nov 2026
    EXPECT_FALSE(lightOn(LightSetting::Auto, 20786));   // 29 Nov 2026
    EXPECT_FALSE(lightOn(LightSetting::Auto, 0));
    EXPECT_TRUE(lightOn(LightSetting::Auto, -1));       // before 1970: odd is still odd
    EXPECT_TRUE(lightOn(LightSetting::On, 20786));
    EXPECT_FALSE(lightOn(LightSetting::Off, 20787));
}

TEST(LightDay, SoAutoAlwaysHasTheWristListening)
{
    // The wrist's own Auto is on for an even day (WristMode.hpp); the light's is on for an odd one.
    for (int32_t day = 20780; day < 20800; ++day) {
        EXPECT_TRUE((day % 2 == 0) || lightOn(LightSetting::Auto, day)) << day;
    }
}

TEST(QuietHours, ThroughMidnightAndWithin)
{
    EXPECT_TRUE(inQuietHours(22, 22, 6));
    EXPECT_TRUE(inQuietHours(23, 22, 6));
    EXPECT_TRUE(inQuietHours(0, 22, 6));
    EXPECT_TRUE(inQuietHours(5, 22, 6));
    EXPECT_FALSE(inQuietHours(6, 22, 6));    // the end is the first loud hour
    EXPECT_FALSE(inQuietHours(12, 22, 6));
    EXPECT_FALSE(inQuietHours(21, 22, 6));
    EXPECT_TRUE(inQuietHours(13, 13, 15));   // not wrapping
    EXPECT_TRUE(inQuietHours(14, 13, 15));
    EXPECT_FALSE(inQuietHours(15, 13, 15));
    EXPECT_FALSE(inQuietHours(12, 13, 15));
    EXPECT_FALSE(inQuietHours(4, 7, 7));     // equal is none, at any hour
    EXPECT_FALSE(inQuietHours(7, 7, 7));
}

// ---- the decision -------------------------------------------------------------------------------

TEST(LightDecide, AGoodRaiseIsSent)
{
    EXPECT_EQ(decideLight(LightConfig{}, lit()), LightDecision::Send);
}

TEST(LightDecide, EachReasonOnItsOwn)
{
    const LightConfig cfg;
    LightInput in = lit();
    in.lightToday = false;
    EXPECT_EQ(decideLight(cfg, in), LightDecision::SkipOff);
    in = lit();
    in.clockValid = false;
    EXPECT_EQ(decideLight(cfg, in), LightDecision::SkipNoClock);
    in = lit();
    in.charging = true;
    EXPECT_EQ(decideLight(cfg, in), LightDecision::SkipCharging);
    in = lit();
    in.hour = 2;
    EXPECT_EQ(decideLight(cfg, in), LightDecision::SkipQuiet);
    in = lit();
    in.guiReportAgeMs = kNever;
    EXPECT_EQ(decideLight(cfg, in), LightDecision::SkipHidden);
    in = lit();
    in.guiReportAgeMs = 30000;
    EXPECT_EQ(decideLight(cfg, in), LightDecision::SkipHidden);
    in = lit();
    in.sinceLastMs = 3000;
    EXPECT_EQ(decideLight(cfg, in), LightDecision::SkipDebounce);
}

TEST(LightDecide, TheEdgesOfTheTwoTimeLimits)
{
    const LightConfig cfg;
    LightInput in = lit();
    in.guiReportAgeMs = kLightHiddenAfterMs;       // exactly at the limit: still in front
    EXPECT_EQ(decideLight(cfg, in), LightDecision::Send);
    in.guiReportAgeMs = kLightHiddenAfterMs + 1;
    EXPECT_EQ(decideLight(cfg, in), LightDecision::SkipHidden);
    in = lit();
    in.sinceLastMs = kLightDebounceMs - 1;
    EXPECT_EQ(decideLight(cfg, in), LightDecision::SkipDebounce);
    in.sinceLastMs = kLightDebounceMs;             // ten seconds exactly: allowed
    EXPECT_EQ(decideLight(cfg, in), LightDecision::Send);
}

TEST(LightDecide, TheFirstRuleThatAppliesWins)
{
    const LightConfig cfg;
    LightInput in;   // everything wrong at once
    in.lightToday = false;
    in.clockValid = false;
    in.charging   = true;
    in.hour       = 3;
    in.sinceLastMs = 1;
    EXPECT_EQ(decideLight(cfg, in), LightDecision::SkipOff);
    in.lightToday = true;
    EXPECT_EQ(decideLight(cfg, in), LightDecision::SkipNoClock);
    in.clockValid = true;
    EXPECT_EQ(decideLight(cfg, in), LightDecision::SkipCharging);
    in.charging = false;
    EXPECT_EQ(decideLight(cfg, in), LightDecision::SkipQuiet);
    in.hour = 12;
    EXPECT_EQ(decideLight(cfg, in), LightDecision::SkipHidden);   // guiReportAgeMs is still kNever
    in.guiReportAgeMs = 1000;
    EXPECT_EQ(decideLight(cfg, in), LightDecision::SkipDebounce);
    in.sinceLastMs = kNever;
    EXPECT_EQ(decideLight(cfg, in), LightDecision::Send);
}

TEST(LightDecide, QuietHoursComeFromTheConfig)
{
    LightConfig cfg;
    cfg.quietFrom = 0;
    cfg.quietTo   = 0;   // none
    LightInput in = lit();
    in.hour = 3;
    EXPECT_EQ(decideLight(cfg, in), LightDecision::Send);
    cfg.quietFrom = 1;
    cfg.quietTo   = 5;
    EXPECT_EQ(decideLight(cfg, in), LightDecision::SkipQuiet);
}

TEST(LightDecide, TheNamesAreShortAndDistinct)
{
    const char* seen[kLightDecisionCount];
    for (uint8_t k = 0; k < kLightDecisionCount; ++k) {
        seen[k] = lightDecisionName(static_cast<LightDecision>(k));
        EXPECT_GT(std::strlen(seen[k]), 0u);
        EXPECT_LE(std::strlen(seen[k]), 8u);
        for (uint8_t j = 0; j < k; ++j) {
            EXPECT_STRNE(seen[k], seen[j]);
        }
    }
    EXPECT_STREQ(lightDecisionName(LightDecision::Send), "sent");
}

TEST(LightDecide, AControlRaiseIsOneThatAnOnDayWouldHaveLit)
{
    const LightConfig cfg;
    LightInput in = lit();
    in.lightToday = false;                       // a light-off day
    EXPECT_TRUE(isControlRaise(cfg, in));
    in.lightToday = true;                        // a light-on day sends, it does not sample a control
    EXPECT_FALSE(isControlRaise(cfg, in));

    in = lit();
    in.lightToday = false;
    in.hour = 2;                                 // asleep: not a control either (it would use the day's few)
    EXPECT_FALSE(isControlRaise(cfg, in));
    in = lit();
    in.lightToday = false;
    in.guiReportAgeMs = kNever;                  // another app in front
    EXPECT_FALSE(isControlRaise(cfg, in));
    in = lit();
    in.lightToday = false;
    in.sinceLastMs = 500;                        // a sample a moment ago
    EXPECT_FALSE(isControlRaise(cfg, in));
    in = lit();
    in.lightToday = false;
    in.charging = true;
    EXPECT_FALSE(isControlRaise(cfg, in));
}

// ---- the day's counts ---------------------------------------------------------------------------

TEST(LightLogTest, CountsEachOutcome)
{
    LightLog l;
    EXPECT_EQ(l.decided(), 0u);
    l.count(LightDecision::Send);
    l.count(LightDecision::Send);
    l.count(LightDecision::SkipQuiet);
    l.count(LightDecision::SkipDebounce);
    l.count(LightDecision::SkipDebounce);
    l.count(LightDecision::SkipDebounce);
    EXPECT_EQ(l.sent(), 2u);
    EXPECT_EQ(l.of(LightDecision::SkipDebounce), 3u);
    EXPECT_EQ(l.of(LightDecision::SkipQuiet), 1u);
    EXPECT_EQ(l.of(LightDecision::SkipHidden), 0u);
    EXPECT_EQ(l.decided(), 6u);
    EXPECT_EQ(l.skipped(), 4u);
}

TEST(LightLogTest, TheLastLightsAgeAndTheWrap)
{
    LightLog l;
    EXPECT_EQ(l.sinceLastMs(5000), kNever);
    l.markLight(0xFFFFFF00u);
    EXPECT_EQ(l.sinceLastMs(0x100u), 0x200u);   // across the tick's wrap at about 49 days
    EXPECT_EQ(l.sinceLastMs(0xFFFFFF00u), 0u);
}

TEST(LightLogTest, ANewDayResetsTheCountsButNotTheDebounce)
{
    LightLog l;
    l.count(LightDecision::Send);
    l.countControl();
    l.markLight(1000);
    EXPECT_EQ(l.controls(), 1u);
    l.newDay();
    EXPECT_EQ(l.sent(), 0u);
    EXPECT_EQ(l.decided(), 0u);
    EXPECT_EQ(l.controls(), 0u);
    EXPECT_EQ(l.sinceLastMs(1500), 500u);
}

// ---- the ten-second current window --------------------------------------------------------------

TEST(Burst, StartsIdleAndBeginsOnce)
{
    CurrentBurst b;
    EXPECT_FALSE(b.active());
    EXPECT_TRUE(b.canBegin(BurstKind::Sent));
    EXPECT_TRUE(b.begin(1000, BurstKind::Sent));
    EXPECT_TRUE(b.active());
    EXPECT_FALSE(b.canBegin(BurstKind::Sent));       // one at a time
    EXPECT_FALSE(b.begin(2000, BurstKind::Control));
    EXPECT_EQ(b.sentToday(), 1);
    EXPECT_EQ(b.controlToday(), 0);
}

TEST(Burst, TheWindowIsTenSeconds)
{
    CurrentBurst b;
    b.begin(1000, BurstKind::Sent);
    EXPECT_EQ(b.remainingMs(1000), 10000u);
    EXPECT_EQ(b.remainingMs(4000), 7000u);
    EXPECT_FALSE(b.finished(10999));
    EXPECT_TRUE(b.finished(11000));
    EXPECT_EQ(b.remainingMs(11000), 0u);
    EXPECT_EQ(b.remainingMs(60000), 0u);
    b.end();
    EXPECT_FALSE(b.active());
    EXPECT_FALSE(b.finished(11000));
    EXPECT_EQ(b.remainingMs(1000), 0u);
}

TEST(Burst, ItKeepsTenSamplesAndCountsTheRest)
{
    CurrentBurst b;
    b.begin(0, BurstKind::Sent);
    for (int i = 0; i < 14; ++i) {
        b.add(static_cast<uint32_t>(i * 700), -100 * (i + 1));
    }
    EXPECT_EQ(b.samples(), CurrentBurst::kMaxSamples);
    EXPECT_EQ(b.dropped(), 4);
    EXPECT_EQ(b.peakDischarge(), -1000);   // the first ten: -100 .. -1000
}

TEST(Burst, ASampleLongAfterTheEndIsIgnored)
{
    CurrentBurst b;
    b.begin(0, BurstKind::Sent);
    b.add(1000, -55);
    b.add(12000, -9999);   // up to two seconds past the end is still taken (a late delivery) ...
    b.add(20000, -7777);   // ... but not more
    EXPECT_EQ(b.samples(), 2);
    b.end();
    b.add(500, -1);        // nothing running
    EXPECT_EQ(b.samples(), 2);
}

TEST(Burst, ThePeakIsTheBiggestDischarge)
{
    CurrentBurst b;
    b.begin(0, BurstKind::Sent);
    EXPECT_EQ(b.peakDischarge(), 0);   // no samples
    b.add(0, -55);
    b.add(1000, -4120);
    b.add(2000, -3980);
    b.add(3000, 30);       // a positive reading is charging, never a peak
    EXPECT_EQ(b.peakDischarge(), -4120);
}

TEST(Burst, TheDailyCapsAreSeparateAndStartAgain)
{
    CurrentBurst b;
    for (int i = 0; i < CurrentBurst::kControlCap; ++i) {
        ASSERT_TRUE(b.begin(static_cast<uint32_t>(i) * 20000u, BurstKind::Control)) << i;
        b.end();
    }
    EXPECT_FALSE(b.canBegin(BurstKind::Control));
    EXPECT_TRUE(b.canBegin(BurstKind::Sent));   // its own count
    for (int i = 0; i < CurrentBurst::kSentCap; ++i) {
        ASSERT_TRUE(b.begin(static_cast<uint32_t>(i) * 20000u, BurstKind::Sent)) << i;
        b.end();
    }
    EXPECT_FALSE(b.canBegin(BurstKind::Sent));
    b.newDay();
    EXPECT_TRUE(b.canBegin(BurstKind::Sent));
    EXPECT_TRUE(b.canBegin(BurstKind::Control));
}

TEST(Burst, TheWindowSurvivesTheTickWrap)
{
    CurrentBurst b;
    b.begin(0xFFFFFC00u, BurstKind::Sent);   // 1,024 ms before the wrap
    b.add(0x00000100u, -50);                 // 1,280 ms after the start
    EXPECT_EQ(b.samples(), 1);
    EXPECT_EQ(b.remainingMs(0x00000100u), 10000u - 0x500u);
    EXPECT_FALSE(b.finished(0x00000100u));
    EXPECT_TRUE(b.finished(0x00002800u));    // 10,240 ms after
}

TEST(Burst, TheEventDetailIsIntegersAndFitsAnEventLine)
{
    CurrentBurst b;
    b.begin(1000, BurstKind::Sent);
    b.add(1000, -55);
    b.add(2000, -4120);
    b.add(3000, -4005);
    char buf[256];
    const size_t n = b.format(buf, sizeof(buf));
    EXPECT_EQ(std::string(buf, n), "kind=sent n=3 dropped=0 peak=-4120 s=0/-55;1000/-4120;2000/-4005");
    EXPECT_EQ(buf[n], '\0');

    CurrentBurst c;
    c.begin(0, BurstKind::Control);
    const size_t m = c.format(buf, sizeof(buf));
    EXPECT_EQ(std::string(buf, m), "kind=control n=0 dropped=0 peak=0 s=");
}

TEST(Burst, TheWorstCaseDetailFitsWithRoomForTheEventLineAround)
{
    CurrentBurst b;
    b.begin(0, BurstKind::Control);
    for (int i = 0; i < CurrentBurst::kMaxSamples; ++i) {
        b.add(static_cast<uint32_t>(10000 + i), -1234567);   // five-digit times, seven-digit currents
    }
    char buf[512];
    const size_t n = b.format(buf, sizeof(buf));
    EXPECT_LT(n, 230u) << buf;   // the service's event line has 320 bytes; "utc,uptime,burst," takes about 30
}

TEST(Burst, NoFormatEverPassesItsBuffer)
{
    CurrentBurst b;
    b.begin(0, BurstKind::Sent);
    for (int i = 0; i < 10; ++i) {
        b.add(static_cast<uint32_t>(i * 1000), -4000);
    }
    char buf[24];
    for (size_t cap : {size_t{1}, size_t{2}, size_t{9}, size_t{24}}) {
        std::memset(buf, 'x', sizeof(buf));
        const size_t n = b.format(buf, cap);
        EXPECT_LT(n, cap);
        EXPECT_EQ(buf[n], '\0');
        if (cap < sizeof(buf)) {
            EXPECT_EQ(buf[cap], 'x') << "cap " << cap;   // nothing written past the buffer's end
        }
    }
    EXPECT_EQ(b.format(nullptr, 10), 0u);
    EXPECT_EQ(b.format(buf, 0), 0u);
}
