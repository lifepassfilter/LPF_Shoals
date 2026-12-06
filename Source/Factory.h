// Shoals (Life Pass Filter) — factory sounds. Original settings, grouped by family.
#pragma once

#include "Library.h"
#include <functional>

namespace shoals
{
struct FactoryBank { juce::String name; std::vector<Cell> cells; };

inline juce::String sid (int k, const char* field) { return "s" + juce::String (k + 1) + "_" + field; }

inline std::vector<FactoryBank> buildFactory (const Sound& base)
{
    std::vector<FactoryBank> banks;
    using KV = std::initializer_list<std::pair<const char*, float>>;
    auto make = [&base] (KV kv) { Sound s = base; for (auto& [k, v] : kv) s[k] = v; return s; };
    auto per  = [] (Sound& s, const char* field, const std::function<float (int)>& f)
    {
        for (int k = 0; k < kStreams; ++k) s[sid (k, field)] = f (k);
    };
    auto add = [&banks] (const juce::String& bank, const juce::String& name, const Sound& s)
    {
        if (banks.empty() || banks.back().name != bank) banks.push_back ({ bank, {} });
        banks.back().cells.push_back ({ name, s });
    };
    auto r01 = [] (int k, int salt) { return hash01 (k, 1234, salt); };

    //==========================================================================
    // Drift: slow breathing drones
    {
        auto s = make ({ { "speed", 24.0f }, { "streams", 7 }, { "mType", MBreathe }, { "mAmount", 1.0f }, { "mRate", 3.0f },
                         { "mRest", 18.0f }, { "couple", 1.0f }, { "coupleAs", 1 }, { "mSize", SizeShort },
                         { "spread", 0.3f }, { "gWidth", 1.0f }, { "distance", 0.35f }, { "scan", 0.25f } });
        per (s, "rate", [&] (int k) { return 6.0f + 10.0f * r01 (k, 1); });
        per (s, "dens", [&] (int k) { return 3.0f + 4.0f * r01 (k, 2); });
        per (s, "width", [&] (int k) { return 0.4f + 1.2f * r01 (k, 3); });
        per (s, "scan", [&] (int k) { return 0.5f + r01 (k, 4); });
        per (s, "vol", [] (int) { return 0.8f; });
        add ("Drift", "Drift Slow Breath", s);

        auto s2 = s; s2["speed"] = 0.0f; s2["freeze"] = 1.0f; s2["mType"] = MSwell; s2["floor"] = 40.0f; s2["mRate"] = 0.6f;
        s2["mSize"] = SizeLong; s2["tone"] = -0.35f;
        add ("Drift", "Drift Held Tide", s2);

        auto s3 = s; s3["streams"] = 9; s3["distance"] = 2.0f; s3["locAmount"] = 60.0f; s3["distribution"] = DistRandom; s3["mRate"] = 1.0f;
        per (s3, "semi", [] (int k) { static const float iv[] = { 0, 0, 7, -5, 12, 0, -12, 7, 0 }; return iv[k]; });
        add ("Drift", "Drift Wide Fifths", s3);

        auto s4 = s; s4["age"] = 55.0f; s4["tone"] = -0.2f; s4["speed"] = 18.0f; s4["wTone"] = 40.0f; s4["wVol"] = 30.0f;
        add ("Drift", "Drift Old Reel", s4);

        auto s5 = s; s5["mType"] = MSwell; s5["streams"] = 5; s5["mRate"] = 0.4f; s5["mSize"] = SizeLong; s5["couple"] = 0.6f; s5["cplVoices"] = 0.3f;
        per (s5, "dens", [] (int) { return 8.0f; });
        per (s5, "rate", [&] (int k) { return 2.0f + 3.0f * r01 (k, 5); });
        add ("Drift", "Drift Long Swells", s5);

        auto s6 = s; s6["lfoSmooth"] = 3.0f; s6["l1_on"] = 1.0f; s6["l1_rate"] = 0.07f; s6["l1_depth"] = 0.25f; s6["pitchCont"] = 1.0f;
        add ("Drift", "Drift Wavering", s6);
    }

    //==========================================================================
    // Pulse: short regular rises
    {
        auto s = make ({ { "speed", 30.0f }, { "streams", 7 }, { "mType", MPulse }, { "mAmount", 0.85f }, { "mDrift", 0.4f },
                         { "mRate", 1.0f }, { "couple", 0.3f }, { "coupleAs", 1 }, { "mvScan", -1.0f }, { "spread", 0.6f },
                         { "distance", 0.25f } });
        per (s, "rate", [&] (int k) { return 15.0f + 35.0f * r01 (k, 6); });
        per (s, "dens", [&] (int k) { return 0.15f + 0.6f * r01 (k, 7); });
        per (s, "width", [&] (int k) { return 0.15f + 0.4f * r01 (k, 8); });
        per (s, "shape", [] (int) { return 0.75f; });
        add ("Pulse", "Pulse Scan Push", s);

        auto s2 = s; s2["mRate"] = 3.0f; s2["wSpeed"] = 40.0f; s2["jitter"] = 1.2f;
        add ("Pulse", "Pulse Loose Swarm", s2);

        auto s3 = s; s3["mRate"] = 0.5f; s3["mDrift"] = 0.0f; s3["mvTone"] = -0.8f;
        per (s3, "dens", [] (int) { return 1.5f; });
        per (s3, "shape", [] (int) { return 0.0f; });
        add ("Pulse", "Pulse Soft Heartbeat", s3);

        auto s4 = s; s4["grainHz"] = 80.0f; s4["mRate"] = 6.0f; s4["mvDens"] = 0.8f; s4["tone"] = 0.3f;
        add ("Pulse", "Pulse Glitter", s4);

        auto s5 = s; s5["streams"] = 4; s5["mRate"] = 1.5f; s5["freeze"] = 1.0f;
        per (s5, "oct", [] (int k) { return k == 3 ? -1.0f : 0.0f; });
        add ("Pulse", "Pulse Four Taps", s5);
    }

    //==========================================================================
    // Turns: the streams take turns (wave)
    {
        auto s = make ({ { "speed", 10.0f }, { "streams", 4 }, { "mType", MWave }, { "waveW", 2.0f }, { "waveDir", 0.4f },
                         { "mRate", 1.0f }, { "spread", 0.8f }, { "distance", 1.5f } });
        per (s, "rate", [&] (int k) { return 0.15f + 0.4f * r01 (k, 9); });
        per (s, "dens", [&] (int k) { return 5.0f + 5.0f * r01 (k, 10); });
        per (s, "width", [] (int) { return 2.0f; });
        add ("Turns", "Turns Four Voices", s);

        auto s2 = s; s2["streams"] = 9; s2["waveW"] = 5.0f; s2["waveDir"] = -0.3f;
        per (s2, "rate", [&] (int k) { return 8.0f + 6.0f * r01 (k, 11); });
        per (s2, "dens", [] (int) { return 4.0f; });
        add ("Turns", "Turns Floating Ring", s2);

        auto s3 = s; s3["streams"] = 6; s3["waveDir"] = 0.9f; s3["mRate"] = 2.67f;
        per (s3, "rate", [] (int k) { return 16.0f / (1.0f + 0.4f * (float) k); });
        per (s3, "dens", [] (int) { return 0.5f; });
        per (s3, "shape", [] (int) { return 1.0f; });
        add ("Turns", "Turns Falling Ball", s3);

        auto s4 = s2; s4["mType"] = MWave; s4["waveW"] = 3.0f; s4["couple"] = -0.6f; s4["cplVoices"] = 0.2f;
        add ("Turns", "Turns Thin Chain", s4);
    }

    //==========================================================================
    // Choir: dense, smooth grains from one spot, in intervals
    {
        auto s = make ({ { "location", 0.2f }, { "speed", 0.0f }, { "streams", 4 }, { "mType", MSwell }, { "couple", 1.0f },
                         { "mRate", 0.5f }, { "distance", 0.02f }, { "spread", 0.5f }, { "gWidth", 0.4f } });
        per (s, "rate", [&] (int k) { return 8.0f + 4.0f * r01 (k, 12); });
        per (s, "dens", [] (int) { return 10.0f; });
        per (s, "width", [] (int) { return 0.08f; });
        per (s, "scan", [] (int) { return 0.1f; });
        add ("Choir", "Choir One Spot", s);

        auto s2 = s; s2["streams"] = 5;
        per (s2, "semi", [] (int k) { static const float iv[] = { 0, 7, 3, -5, 10, 0, 0, 0, 0 }; return iv[k]; });
        add ("Choir", "Choir Minor Seventh", s2);

        auto s3 = s2;
        per (s3, "semi", [] (int k) { static const float iv[] = { 0, 4, 7, 11, 14, 0, 0, 0, 0 }; return iv[k]; });
        s3["l1_on"] = 1.0f; s3["l1_rate"] = 0.2f; s3["l1_depth"] = 0.3f; s3["pitchCont"] = 1.0f;
        add ("Choir", "Choir Major Ninth", s3);

        auto s4 = s; s4["streams"] = 9;
        per (s4, "cents", [&] (int k) { return (r01 (k, 13) * 2.0f - 1.0f) * 25.0f; });
        per (s4, "oct", [] (int k) { return k < 3 ? -1.0f : k > 6 ? 1.0f : 0.0f; });
        add ("Choir", "Choir Detuned Stack", s4);
    }

    //==========================================================================
    // Rhythm: rhythm from the grain clocks
    {
        auto s = make ({ { "speed", 50.0f }, { "streams", 6 }, { "mType", MBreathe }, { "mAmount", 0.4f }, { "spread", 0.7f },
                         { "distance", 0.3f } });
        per (s, "rate", [] (int k) { static const float r[] = { 3, 4, 6, 8, 2, 12, 1, 1, 1 }; return r[k]; });
        per (s, "dens", [] (int) { return 0.4f; });
        per (s, "shape", [] (int) { return 1.0f; });
        per (s, "jit",  [] (int) { return 0.0f; });
        add ("Rhythm", "Rhythm Three Four", s);

        auto s2 = s; per (s2, "rate", [] (int k) { static const float r[] = { 2, 3, 5, 7, 11, 13, 1, 1, 1 }; return r[k] * 0.5f; });
        add ("Rhythm", "Rhythm Primes", s2);

        auto s3 = s; per (s3, "rate", [] (int k) { return 8.0f / std::pow (2.0f, (float) k * 0.5f); });
        s3["streams"] = 7; s3["freeze"] = 1.0f;
        add ("Rhythm", "Rhythm Halving", s3);

        auto s4 = s; s4["jitter"] = 0.25f; s4["mType"] = MPulse; s4["mAmount"] = 0.6f;
        per (s4, "rate", [] (int k) { static const float r[] = { 4, 4.1f, 4.2f, 4.3f, 4.4f, 4.5f, 1, 1, 1 }; return r[k]; });
        add ("Rhythm", "Rhythm Phasing Clocks", s4);
    }

    //==========================================================================
    // Still: the playhead stands still, everything around it moves
    {
        auto s = make ({ { "freeze", 1.0f }, { "streams", 9 }, { "mType", MBreathe }, { "distance", 0.08f }, { "spread", 0.9f },
                         { "jump", 0.05f } });
        per (s, "rate", [&] (int k) { return 20.0f + 40.0f * r01 (k, 14); });
        per (s, "dens", [] (int) { return 1.2f; });
        per (s, "width", [] (int) { return 0.05f; });
        per (s, "scan", [&] (int k) { return 0.02f + 0.1f * r01 (k, 15); });
        add ("Still", "Still Grainy Photo", s);

        auto s2 = s; per (s2, "scan", [] (int) { return 0.0f; }); s2["jitter"] = 1.0f; s2["jump"] = 0.0f;
        per (s2, "rate", [] (int k) { return 5.0f + (float) k; });
        add ("Still", "Still Stutter", s2);

        auto s3 = s; per (s3, "scan", [] (int) { return 0.05f; }); per (s3, "dens", [] (int) { return 6.0f; });
        per (s3, "width", [] (int) { return 0.6f; }); s3["tone"] = -0.3f;
        add ("Still", "Still Slow Motion", s3);
    }

    //==========================================================================
    // Travel: the playhead travels, the streams sway around it
    {
        auto s = make ({ { "speed", 34.0f }, { "streams", 4 }, { "mType", MBreathe }, { "distance", 0.2f }, { "spread", 0.5f },
                         { "l2_on", 1.0f }, { "phMode", 1.0f }, { "l2_rate", 0.5f }, { "l2_posDepth", 0.3f }, { "edges", EdgeFold } });
        per (s, "rate", [&] (int k) { return 38.0f + 70.0f * r01 (k, 16); });
        per (s, "dens", [] (int) { return 10.0f; });
        per (s, "width", [] (int) { return 0.3f; });
        add ("Travel", "Travel Swaying", s);

        auto s2 = s; s2["speed"] = 62.0f; s2["l2_on"] = 0.0f; s2["streams"] = 9; s2["distance"] = 0.6f;
        per (s2, "dens", [] (int) { return 3.0f; });
        add ("Travel", "Travel Fast Read", s2);

        auto s3 = s; s3["speed"] = -40.0f; s3["mType"] = MWave; s3["waveW"] = 3.0f;
        add ("Travel", "Travel Backwards Wave", s3);

        auto s4 = s; s4["phMode"] = 0.0f; s4["l2_depth"] = 2.0f; s4["l2_rate"] = 0.1f; s4["speed"] = 40.0f;
        add ("Travel", "Travel Speed Waves", s4);
    }

    return banks;
}
} // namespace shoals
