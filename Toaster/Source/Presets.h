// Starting points. Edit the numbers and rebuild.
#pragma once
struct Preset { const char* name; bool tape, tube, fast; float drive, bias, wow, hiss, triode, pentode, iron; };
inline const Preset presets[] = {
    { "Gentle warmth",   true,  true,  true,   2, 5, 0, 0,   2, 0, 2 },
    { "Tape glue",       true,  false, false,  4, 5, 1, 0,   0, 0, 0 },
    { "Drum smash",      true,  true,  false,  6, 5, 0, 0,   0, 4, 3 },
    { "Bass weight",     true,  true,  true,   3, 6, 0, 0,   3, 0, 6 },
    { "Vocal glow",      true,  true,  true,   2, 5, 0, 0,   4, 0, 1 },
    { "Crunchy guitar",  true,  true,  false,  5, 4, 0, 0,   0, 6, 2 },
    { "Cassette dub",    true,  false, false,  7, 7, 6, 4,   0, 0, 0 },
    { "Tube only",       false, true,  true,   0, 5, 0, 0,   4, 3, 3 },
};
inline constexpr int numPresets = (int) (sizeof (presets) / sizeof (presets[0]));
