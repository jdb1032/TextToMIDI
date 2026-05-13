#pragma once
#include "MusicTypes.h"
#include <vector>

class PitchEngine
{
public:
    struct Config
    {
        int              rootMidi       = 60;                      // root note MIDI (e.g. 60=C4, 69=A4)
        std::vector<int> scaleIntervals = { 0, 2, 4, 5, 7, 9, 11 }; // semitones above root
        int              rangeLow       = 48; // absolute MIDI floor (C3)
        int              rangeHigh      = 72; // absolute MIDI ceiling (C5)
    };

    explicit PitchEngine(const Config& config = {});

    // phraseArcs must be the same length as tokens (or empty to skip arc logic)
    std::vector<int> process(const std::vector<WordToken>& tokens,
                             const std::vector<float>&    phraseArcs = {});

private:
    Config m_config;

    int scaleDegreeToMidi(int degree) const;
    int wordToScaleDegree(const WordToken& token) const;
};
