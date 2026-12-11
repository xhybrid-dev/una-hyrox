// glance_preview: the controls X Energy's glance draws in each state, printed one per line for
// docs/experiments/glance_preview.py to draw (the PC simulator cannot run glances). The real
// GlanceView and GlanceLayout code on files as X Energy writes them (EnergyNow's encoder and
// decoder included), so what it draws is what the watch is told to draw.
//
//   glance_preview [width height controls]      the lines:
//   state <name> <w> <h>
//   text x y w h font colour align <text>
//   rect x y w h colour

#include "EnergyNow.hpp"
#include "GlanceLayout.hpp"
#include "GlanceView.hpp"

#include <cstdio>
#include <cstdlib>

using namespace EnergyGlance;
using namespace HybridXLink;

namespace
{

constexpr int32_t kDay = 20797;   // Wednesday 9 December 2026

Clock at(int32_t day, unsigned hour, unsigned minute)
{
    Clock c;
    c.day = day;
    c.minute = static_cast<uint16_t>(hour * 60 + minute);
    c.utc = static_cast<uint32_t>(day) * 86400u + c.minute * 60u;
    return c;
}

EnergyNow fileAt(const Clock& c, uint16_t energyX10, EnergyState s)
{
    EnergyNow e;
    e.utc = c.utc;
    e.day = c.day;
    e.minute = c.minute;
    e.energyX10 = energyX10;
    e.state = static_cast<uint8_t>(s);
    e.learnNights = 3;
    e.hasNight = true;
    e.nightDay = c.day - 1;
    e.bedMinute = 22 * 60 + 49;
    e.wakeMinute = 7 * 60 + 21;
    e.asleepMin = 359;
    e.wakeEnergyX10 = 810;
    e.nightSettled = true;
    e.hasReadiness = true;
    e.readinessDay = c.day;
    e.readiness = 63;
    e.driver = static_cast<uint8_t>(EnergyDriver::SleepDebt);
    return e;
}

/// Through the file's text, as the glance reads it.
void draw(const char* name, const EnergyNow* f, const Clock& now, int16_t w, int16_t h, uint32_t n)
{
    static View v;
    static Layout l;
    if (f != nullptr) {
        char text[kEnergyNowMaxBytes];
        const size_t len = encodeEnergyNow(*f, text, sizeof(text));
        makeView(text, len, now, v);
    } else {
        makeView(nullptr, 0, now, v);
    }
    layout(v, w, h, n, l);
    std::printf("state %s %d %d\n", name, w, h);
    for (uint8_t i = 0; i < l.count; ++i) {
        const Spec& s = l.items[i];
        if (s.type == Spec::Type::Text) {
            std::printf("text %d %d %d %d %u %u %u %s\n", s.x, s.y, s.w, s.h, s.font, s.colour, s.align, s.text);
        } else {
            std::printf("rect %d %d %d %d %u\n", s.x, s.y, s.w, s.h, s.colour);
        }
    }
}

} // namespace

int main(int argc, char** argv)
{
    const int16_t  w = static_cast<int16_t>(argc > 1 ? std::atoi(argv[1]) : 240);
    const int16_t  h = static_cast<int16_t>(argc > 2 ? std::atoi(argv[2]) : 60);
    const uint32_t n = static_cast<uint32_t>(argc > 3 ? std::atoi(argv[3]) : 32);

    Clock c = at(kDay, 7, 40);
    EnergyNow f = fileAt(c, 810, EnergyState::Awake);
    draw("Morning", &f, c, w, h, n);

    // Energy's five words (Jon, 11 December 2026), through a day.
    c = at(kDay, 13, 10);
    f = fileAt(c, 862, EnergyState::Awake);
    draw("Midday, fully charged", &f, c, w, h, n);

    c = at(kDay, 15, 5);
    f = fileAt(c, 683, EnergyState::Rest);
    draw("Afternoon, energised", &f, c, w, h, n);

    c = at(kDay, 18, 20);
    f = fileAt(c, 420, EnergyState::Awake);
    draw("Evening, balanced", &f, c, w, h, n);

    c = at(kDay, 20, 45);
    f = fileAt(c, 287, EnergyState::Awake);
    draw("Evening, low", &f, c, w, h, n);

    c = at(kDay, 22, 30);
    f = fileAt(c, 118, EnergyState::Awake);
    draw("Late, drained", &f, c, w, h, n);

    c = at(kDay + 1, 2, 0);
    f = fileAt(c, 520, EnergyState::Asleep);
    f.nightDay = kDay;
    f.nightSettled = false;
    f.hasReadiness = false;
    draw("Asleep", &f, c, w, h, n);

    c = at(kDay, 15, 5);
    f = fileAt(c, 500, EnergyState::Awake);
    f.learnNights = 1;
    f.hasReadiness = false;
    draw("Learning", &f, c, w, h, n);

    f = fileAt(c, 450, EnergyState::OffWrist);
    f.charging = true;
    draw("Charging", &f, c, w, h, n);

    f = fileAt(at(kDay, 14, 5), 683, EnergyState::Rest);
    draw("Stale", &f, at(kDay, 15, 30), w, h, n);

    draw("Not running", &f, at(kDay + 1, 9, 0), w, h, n);
    draw("No file", nullptr, at(kDay, 9, 0), w, h, n);
    draw("Clock unset", &f, Clock{}, w, h, n);
    return 0;
}
