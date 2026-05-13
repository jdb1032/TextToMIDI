#pragma once
#include "MusicTypes.h"
#include <vector>

// Computes a per-token "phrase arc" value based on each word's position within
// its sentence. The arc guides PitchEngine toward higher or lower registers to
// give melodic phrases a natural build → peak → resolve shape.
class PhraseEngine
{
public:
    // Returns one arc value per token, same length as `tokens`.
    // Range: -1.0 (resolve/descend) to +1.0 (peak/ascend).
    // Single-word sentences always return 0.0 (neutral).
    std::vector<float> process(const std::vector<WordToken>& tokens) const;
};
