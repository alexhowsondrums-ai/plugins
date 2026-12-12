// Starting points from common mixing practice. Edit the numbers and rebuild to make them yours.
// 0 Hz on a filter means it is switched out.
#pragma once

struct Preset {
    const char* name;
    float hp, lp;
    float lfGain, lfFreq;  bool lfBell;
    float lmGain, lmFreq, lmQ;
    float hmGain, hmFreq, hmQ;
    float hfGain, hfFreq;  bool hfBell;
};

inline const Preset presets[] = {
//   name             HP     LP     | low            | low mid           | high mid          | high
    { "Flat",          0,     0,      0, 100, false,    0,  600, 1.2f,     0, 3000, 1.2f,     0,  8000, false },
    { "Kick",         30,     0,      4,  60, true,    -6,  350, 1.4f,     4, 3500, 1.4f,     0,  8000, false },
    { "Snare top",    90,     0,      3, 200, true,    -3,  500, 1.6f,     3, 4500, 1.0f,     2,  9000, false },
    { "Snare bottom",150,     0,      0, 100, false,   -3,  500, 1.4f,     2, 4000, 1.0f,     4,  8000, false },
    { "Rack tom",     70,     0,      3, 120, true,    -5,  450, 1.4f,     3, 4500, 1.2f,     0,  8000, false },
    { "Floor tom",    45,     0,      3,  85, true,    -5,  400, 1.4f,     3, 4000, 1.2f,     0,  8000, false },
    { "Hi-hat",      350,     0,      0, 100, false,   -3,  600, 1.0f,    -2, 3000, 1.0f,     2, 10000, false },
    { "Ride",        250,     0,      0, 100, false,   -3,  500, 1.0f,     2, 5000, 1.0f,     1, 10000, false },
    { "Crash",       300,     0,      0, 100, false,   -2,  600, 1.0f,    -2, 3500, 1.4f,     2, 12000, false },
    { "Overheads",   120,     0,      0, 100, false,   -3,  400, 1.0f,    -1, 3000, 1.0f,     2, 12000, false },
    { "Room",         50, 12000,      2, 100, false,   -3,  400, 0.8f,    -2, 3000, 0.8f,     0,  8000, false },
    { "Rhythm guitar",90, 11000,      0, 100, false,   -3,  350, 1.0f,     2, 2500, 1.0f,     0,  8000, false },
    { "Lead guitar", 120, 12000,      0, 100, false,   -2,  400, 1.0f,     3, 3000, 0.9f,     1,  8000, false },
    { "Bass",         35,  8000,      3,  80, false,   -4,  300, 1.2f,     3, 1200, 1.0f,     0,  8000, false },
    { "Lead vocal",   90,     0,      0, 150, false,   -3,  350, 1.2f,     3, 4000, 0.9f,     2, 12000, false },
    { "Backing vocal",150,    0,     -2, 200, false,   -3,  500, 1.0f,     1, 3500, 0.9f,     2, 10000, false },
};
inline constexpr int numPresets = (int) (sizeof (presets) / sizeof (presets[0]));
