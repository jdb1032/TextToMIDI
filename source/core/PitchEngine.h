#pragma once
#include "MusicTypes.h"
#include <array>
#include <vector>

class PitchEngine
{
public:
    struct Config
    {
        int rootMidi = 60;                                // middle C
        std::array<int, 7> scaleIntervals = { 0, 2, 4, 5, 7, 9, 11 }; // major scale
        int rangeLow  = 48; // C3 — lowest allowed MIDI note
        int rangeHigh = 72; // C5 — highest allowed MIDI note
    };

    explicit PitchEngine(const Config& config = {});

    std::vector<int> process(const std::vector<WordToken>& tokens);

private:
    Config m_config;

    int scaleDegreeToMidi(int degree) const;
    int wordToScaleDegree(const WordToken& token) const;
};
