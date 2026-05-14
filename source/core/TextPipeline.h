#pragma once
#include "CmuDict.h"
#include "MusicTypes.h"
#include "PitchEngine.h"
#include <cstddef>
#include <string>
#include <vector>

// Returned by TextPipeline::process(). Contains the generated note sequence plus
// the back-mapping from each note to the WordToken that produced it (needed
// because CMU syllable expansion makes notes.size() >= tokens.size()).
struct PipelineOutput
{
    std::vector<MusicNote>   notes;
    std::vector<WordToken>   tokens;
    std::vector<std::size_t> sourceTokenIndex; // notes[i] was produced by tokens[sourceTokenIndex[i]]
};

// Orchestrates Tokenizer → PhraseEngine → RhythmEngine → PitchEngine →
// DynamicsEngine, then expands multi-syllable words using CMU dict data.
// No JUCE dependencies.
class TextPipeline
{
public:
    TextPipeline(const PitchEngine::Config& pitchConfig, const CmuDict& cmuDict);

    PipelineOutput process(const std::string& text);

private:
    PitchEngine::Config m_pitchConfig;
    const CmuDict&      m_cmuDict;

    // Duration weight for a syllable given its CMU stress level
    static double stressWeight(int stress);

    // Clamp a MIDI pitch to a semitone offset, keeping it in range
    int clampedNeighbor(int anchor, int semitoneDelta) const;
};
