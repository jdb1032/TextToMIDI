#include "DynamicsEngine.h"
#include <algorithm>

std::vector<int> DynamicsEngine::process(const std::vector<WordToken>& tokens)
{
    std::vector<int> velocities;
    velocities.reserve(tokens.size());

    for (const auto& token : tokens)
    {
        int v = 72; // base velocity

        if (token.capitalized)          v += 15; // emphasized word
        if (token.length <= 2)          v -= 20; // short filler word
        if (token.punctuationAfter == '!') v += 25; // exclamation accent
        if (token.punctuationAfter == '.') v -= 10; // sentence-final decay

        velocities.push_back(clamp(v, 20, 120));
    }

    return velocities;
}

int DynamicsEngine::clamp(int value, int low, int high)
{
    return std::clamp(value, low, high);
}
