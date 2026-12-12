// Vocal, bass, kick, room, acoustic guitar, drum bus, mix bus and opto vocal follow suggestions in the
// Distressor manual and in Dave Derr's interviews; the rest are our starting points.
#pragma once
// ratio: 0=1:1 1=2:1 2=3:1 3=4:1 4=6:1 5=10 opto 6=20:1 7=smash
struct Preset { const char* name; int ratio; float input, attack, release, output; bool detHp, band, audioHp, warm2, warm3; };
inline const Preset presets[] = {
    { "Start here",      4,  5,   5,   5,   5, false, false, false, false, false },
    { "Vocal",           4,  5,   5,   4,   5, false, false, false, false, false },
    { "Bass",            3,  5,   5,   4,   5, false, false, false, false, false },
    { "Kick",            5,  5,  10,   0,   5, true,  false, false, false, false },
    { "Room smash",      7, 10,   6, 2.5,   6, false, false, false, false, false },
    { "Snare",           4,  6,   6,   3,   5, true,  false, false, true,  false },
    { "Toms",            3,  5,   6,   4,   5, true,  false, false, false, false },
    { "Overheads",       1,  5,   6,   5,   5, true,  false, false, false, false },
    { "Electric guitar", 3,  5,   5,   4,   5, true,  false, false, false, true  },
    { "Drum bus",        4,  5,   8,   3,   5, false, false, false, false, false },
    { "Mix bus glue",    1,  4,   9,   5,   5, false, false, false, false, false },
    { "Tape feel",       1,  4,   8,   5,   5, false, false, false, false, true  },
    { "Opto vocal",      5,  5,  10,   0,   5, false, false, false, false, false },
    { "Acoustic guitar", 4,  7,   2,   5,   7, false, false, false, false, false },
};
inline constexpr int numPresets = (int) (sizeof (presets) / sizeof (presets[0]));
