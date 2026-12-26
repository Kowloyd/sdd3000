// Runs the plugin's DSP on a file: mono 48 kHz float32 in, interleaved stereo out.
//   OfflineRender in.f32 out.f32 [name=value ...]
// Values are front-panel numbers, e.g. ms=90 fb=5 high=1 bal=4 wave=2 int=6 freq=3 holdAt=1.1
// mode: 0 stereo, 1 mono, 2 DIRECT / +MIX, 3 +MIX / -MIX
#include "rackdelay/DelayEngine.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <string>
#include <vector>

int main (int argc, char** argv)
{
    if (argc < 3) { std::printf ("usage: OfflineRender in.f32 out.f32 [name=value ...]\n"); return 2; }

    std::map<std::string, double> v { { "att", 0 }, { "level", 5 }, { "drive", 0 }, { "ms", 250 }, { "fb", 0 }, { "inv", 0 }, { "low", 0 }, { "high", 0 }, { "wave", 0 },
                                      { "int", 0 }, { "freq", 3 }, { "bal", 5 }, { "outInv", 0 }, { "holdAt", -1 }, { "mode", 0 } };
    for (int i = 3; i < argc; ++i)
    {
        const std::string a = argv[i]; const auto e = a.find ('=');
        if (e == std::string::npos || v.count (a.substr (0, e)) == 0) { std::printf ("unknown setting: %s\n", argv[i]); return 2; }
        v[a.substr (0, e)] = std::atof (a.c_str() + e + 1);
    }

    std::ifstream in (argv[1], std::ios::binary | std::ios::ate);
    if (! in) { std::printf ("cannot read %s\n", argv[1]); return 1; }
    std::vector<float> x (static_cast<size_t> (in.tellg()) / sizeof (float));
    const size_t length = x.size();
    in.seekg (0); in.read (reinterpret_cast<char*> (x.data()), static_cast<std::streamsize> (length * sizeof (float)));

    using namespace rackdelay;
    EngineParameters p;
    p.input.attenuator = static_cast<int> (v["att"]); p.input.level = static_cast<float> (v["level"]);
    p.input.mode = v["drive"] > 0 ? PreampMode::warmDrive : PreampMode::original;
    p.delayMs = v["ms"]; p.feedback = static_cast<float> (v["fb"]); p.feedbackInvert = v["inv"] > 0;
    p.lowFilter = static_cast<int> (v["low"]); p.highFilter = static_cast<int> (v["high"]);
    p.modulation = { static_cast<Waveform> (static_cast<int> (v["wave"])), static_cast<float> (v["int"]), static_cast<float> (v["freq"]) };
    p.balance = static_cast<float> (v["bal"] * 0.1); p.outputInvert = v["outInv"] > 0;
    p.outputMode = static_cast<OutputMode> (static_cast<int> (v["mode"]));

    DelayEngine engine;
    engine.setParameters (p);
    engine.prepare (48000.0);
    const auto latency = static_cast<size_t> (engine.getLatencySamples()); // compensated, as a host does
    x.resize (length + latency, 0.0f);
    std::vector<float> right (x.size());

    const auto holdAt = v["holdAt"] < 0 ? x.size() : static_cast<size_t> (v["holdAt"] * 48000.0);
    for (size_t i = 0; i < x.size(); i += 64)
    {
        p.hold = i >= holdAt;
        engine.setParameters (p);
        float* pair[] { &x[i], &right[i] };
        engine.process (pair, 1, 2, static_cast<int> (std::min<size_t> (64, x.size() - i)));
    }

    std::vector<float> interleaved;
    interleaved.reserve (length * 2);
    for (size_t i = latency; i < x.size(); ++i) { interleaved.push_back (x[i]); interleaved.push_back (right[i]); }
    std::ofstream (argv[2], std::ios::binary).write (reinterpret_cast<const char*> (interleaved.data()), static_cast<std::streamsize> (interleaved.size() * sizeof (float)));
    return 0;
}
