// energy_replay <probe Logs dir> [--md out.md] [--csv minutes.csv]
//
// Runs X Energy's core over the Energy Probe's logs, as the app will, and prints the week:
// nights, naps, rest, Energy and readiness (x-energy/docs/NOTES.md, "SL1"). --csv writes a
// line a minute for docs/experiments/review_charts.py.

#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>

#include "Replay.hpp"

int main(int argc, char** argv)
{
    if (argc < 2) {
        std::fprintf(stderr, "usage: energy_replay <probe Logs dir> [--md out.md] [--csv minutes.csv]\n");
        return 2;
    }
    std::string md, csv;
    for (int i = 2; i + 1 < argc; i += 2) {
        if (std::strcmp(argv[i], "--md") == 0) {
            md = argv[i + 1];
        } else if (std::strcmp(argv[i], "--csv") == 0) {
            csv = argv[i + 1];
        }
    }
    const XEnergyReplay::Loaded in = XEnergyReplay::loadProbeLogs(argv[1]);
    if (in.minutes.empty()) {
        std::fprintf(stderr, "no min_*.csv rows in %s\n", argv[1]);
        return 1;
    }
    const XEnergyReplay::Result r = XEnergyReplay::run(in);
    const std::string text = XEnergyReplay::markdown(r);
    std::fputs(text.c_str(), stdout);
    if (!md.empty()) {
        std::ofstream(md) << text;
    }
    if (!csv.empty()) {
        std::ofstream(csv) << XEnergyReplay::minutesCsv(r);
    }
    return 0;
}
