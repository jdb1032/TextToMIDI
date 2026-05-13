#pragma once
#include "MusicTypes.h"
#include "PitchEngine.h"
#include <string>
#include <vector>

// Orchestrates Tokenizer → RhythmEngine → PitchEngine → DynamicsEngine
// and assembles the final MusicNote sequence. No JUCE dependencies.
class TextPipeline
{
public:
    explicit TextPipeline(const PitchEngine::Config& pitchConfig = {});

    std::vector<MusicNote> process(const std::string& text);

private:
    PitchEngine::Config m_pitchConfig;
};
