#include "RhythmEngine.h"

std::vector<RhythmEngine::RhythmResult> RhythmEngine::process(const std::vector<WordToken>& tokens)
{
    std::vector<RhythmResult> results;
    results.reserve(tokens.size());

    double currentBeat = 0.0;

    for (const auto& token : tokens)
    {
        RhythmResult result{};
        result.startBeat    = currentBeat;
        result.noteDuration = durationFromLength(token.length);

        // Staccato punctuation: shorten the sounding note slightly
        if (token.punctuationAfter == ',')
            result.noteDuration *= 0.75;

        double rest         = restFromPunctuation(token.punctuationAfter);
        result.nextBeat     = currentBeat + durationFromLength(token.length) + rest;

        results.push_back(result);
        currentBeat = result.nextBeat;
    }

    return results;
}

double RhythmEngine::durationFromLength(int wordLength)
{
    if (wordLength <= 2) return 0.25; // sixteenth
    if (wordLength <= 4) return 0.5;  // eighth
    if (wordLength <= 6) return 1.0;  // quarter
    if (wordLength <= 8) return 2.0;  // half
    return 3.0;                        // dotted half
}

double RhythmEngine::restFromPunctuation(char punct)
{
    switch (punct)
    {
        case ',': return 0.25;
        case '.': return 1.0;
        case '?': return 0.5;
        case '!': return 0.0;
        case ';': return 0.5;
        case ':': return 0.25;
        default:  return 0.0;
    }
}
