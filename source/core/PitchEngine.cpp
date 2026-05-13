#include "PitchEngine.h"
#include <algorithm>
#include <functional>
#include <map>
#include <string>

PitchEngine::PitchEngine(const Config& config)
    : m_config(config)
{
}

std::vector<int> PitchEngine::process(const std::vector<WordToken>& tokens)
{
    std::map<std::string, int> wordPitchCache; // memoize first-occurrence pitch
    std::vector<int>           pitches;
    pitches.reserve(tokens.size());

    int prevPitch = m_config.rootMidi;

    for (const auto& token : tokens)
    {
        std::string lower = token.text;
        std::transform(lower.begin(), lower.end(), lower.begin(),
            [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

        int pitch;

        if (token.repeated)
        {
            auto it = wordPitchCache.find(lower);
            pitch   = (it != wordPitchCache.end()) ? it->second : prevPitch;
        }
        else
        {
            int degree = wordToScaleDegree(token);
            pitch      = scaleDegreeToMidi(degree);

            // Soft contour: nudge toward the previous pitch's register
            int diff = pitch - prevPitch;
            if (diff > 5 && prevPitch > m_config.rootMidi)
                pitch -= 12;
            else if (diff < -5 && prevPitch < m_config.rootMidi)
                pitch += 12;

            pitch = std::clamp(pitch, m_config.rangeLow, m_config.rangeHigh);
            wordPitchCache[lower] = pitch;
        }

        pitches.push_back(pitch);
        prevPitch = pitch;
    }

    return pitches;
}

int PitchEngine::scaleDegreeToMidi(int degree) const
{
    // rootMidi is assumed to be the tonic (e.g. 60 = C4).
    // Compute offset from the nearest lower C so we can add scale intervals cleanly.
    int octaveBase = (m_config.rootMidi / 12) * 12; // e.g. 60 → 60 (C4 octave)
    return octaveBase + m_config.scaleIntervals[degree % 7];
}

int PitchEngine::wordToScaleDegree(const WordToken& token) const
{
    // Use a multiplicative hash of the character values for good distribution
    std::size_t hash = std::hash<std::string>{}(token.text);
    return static_cast<int>(hash % 7);
}
