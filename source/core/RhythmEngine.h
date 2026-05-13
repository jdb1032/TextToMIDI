#pragma once
#include "MusicTypes.h"
#include <vector>

class RhythmEngine
{
public:
    struct RhythmResult
    {
        double startBeat;
        double noteDuration; // actual sounding note length in beats
        double nextBeat;     // where the next note starts (includes any rest)
    };

    std::vector<RhythmResult> process(const std::vector<WordToken>& tokens);

private:
    static double durationFromLength(int wordLength);
    static double restFromPunctuation(char punct);
};
