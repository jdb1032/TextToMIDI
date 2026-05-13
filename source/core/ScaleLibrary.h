#pragma once
#include <array>
#include <string>
#include <vector>

// Named preset scales — intervals are semitones relative to the root (root = 0).
// All are stored as variable-length vectors so PitchEngine::Config can hold them directly.
struct ScalePreset
{
    const char*      name;
    std::vector<int> intervals;
};

// Root note names for UI display (index 0 = C, 1 = C#, ..., 11 = B)
static const std::array<const char*, 12> kNoteNames =
{
    "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
};

// Preset library — index matches the ComboBox item ID - 1 in PluginEditor
static const std::array<ScalePreset, 8> kScalePresets =
{{
    { "Major",           { 0, 2, 4, 5, 7, 9, 11 } },
    { "Natural Minor",   { 0, 2, 3, 5, 7, 8, 10 } },
    { "Dorian",          { 0, 2, 3, 5, 7, 9, 10 } },
    { "Mixolydian",      { 0, 2, 4, 5, 7, 9, 10 } },
    { "Pentatonic Maj",  { 0, 2, 4, 7, 9 }        },
    { "Pentatonic Min",  { 0, 3, 5, 7, 10 }       },
    { "Whole Tone",      { 0, 2, 4, 6, 8, 10 }    },
    { "Chromatic",       { 0,1,2,3,4,5,6,7,8,9,10,11 } },
}};

// Returns -1 if intervals don't match any preset, otherwise the preset index.
inline int findPresetIndex(const std::vector<int>& intervals)
{
    for (int i = 0; i < static_cast<int>(kScalePresets.size()); ++i)
        if (kScalePresets[i].intervals == intervals)
            return i;
    return -1; // custom
}
