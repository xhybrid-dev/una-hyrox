// energy_replay <probe Logs dir> [--md out.md] [--csv minutes.csv]
// energy_replay --data <app folder> [--md out.md] [--csv minutes.csv]
//
// Runs X Energy's core over the Energy Probe's logs, or over an app's Data/ folder (its
// minute ring and the zones in its state.bin), as the app does, and prints the period: nights,
// naps, rest, Energy and readiness (x-energy/docs/NOTES.md, "SL1" and "SL2"). For an app's
// folder it also says how many settled minutes the app labelled as the replay does (the app's
// baselines and Energy carry on from before its ten days, so the first days may differ). --csv
// writes a line a minute for docs/experiments/review_charts.py.

#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>

#include "Replay.hpp"

int main(int argc, char** argv)
{
    if (argc < 2) {
        std::fprintf(stderr,
                     "usage: energy_replay <probe Logs dir> [--md out.md] [--csv minutes.csv]\n"
                     "       energy_replay --data <app folder> [--md out.md] [--csv minutes.csv]\n");
        return 2;
    }
    int first = 1;
    bool app = false;
    if (std::strcmp(argv[1], "--data") == 0) {
        if (argc < 3) {
            std::fprintf(stderr, "--data needs the app's folder (the one holding Data/)\n");
            return 2;
        }
        app = true;
        first = 2;
    }
    std::string md, csv;
    for (int i = first + 1; i + 1 < argc; i += 2) {
        if (std::strcmp(argv[i], "--md") == 0) {
            md = argv[i + 1];
        } else if (std::strcmp(argv[i], "--csv") == 0) {
            csv = argv[i + 1];
        }
    }
    const XEnergyReplay::Loaded in =
        app ? XEnergyReplay::loadAppData(argv[first]) : XEnergyReplay::loadProbeLogs(argv[first]);
    if (in.minutes.empty()) {
        std::fprintf(stderr, app ? "no minutes in %s/Data/minutes.bin\n" : "no min_*.csv rows in %s\n", argv[first]);
        return 1;
    }
    const XEnergyReplay::Result r = XEnergyReplay::run(in);
    std::string text = XEnergyReplay::markdown(r, app ? argv[first] : nullptr);
    if (app) {
        size_t settled = 0, same = 0;
        for (size_t i = 0; i < in.stored.size() && i < r.labels.size(); ++i) {
            if (in.stored[i] != XEnergy::Label::Unknown) {
                ++settled;
                same += in.stored[i] == r.labels[i] ? 1u : 0u;
            }
        }
        text += "\nThe app's settled minutes labelled as this replay labels them: " + std::to_string(same) + " of " +
                std::to_string(settled) + ".\n";
    }
    std::fputs(text.c_str(), stdout);
    if (!md.empty()) {
        std::ofstream(md) << text;
    }
    if (!csv.empty()) {
        std::ofstream(csv) << XEnergyReplay::minutesCsv(r);
    }
    return 0;
}
