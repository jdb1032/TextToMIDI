#include "MotifRegistry.h"
#include <algorithm>
#include <cctype>
#include <functional>

std::string MotifRegistry::normalize(const std::string& word)
{
    std::string s = word;
    std::transform(s.begin(), s.end(), s.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

MotifRegistry::Motif MotifRegistry::buildMotif(std::size_t hash)
{
    Motif m;
    m.degreeOffset  = static_cast<int>(hash % 5) - 2;        // -2 to +2
    m.registerShift = ((hash >> 8) % 3 == 0) ? -12 : 0;     // 1-in-3 chance lower register
    return m;
}

std::pair<MotifRegistry::Motif, int> MotifRegistry::getMotifAndCount(const std::string& word)
{
    auto  key   = normalize(word);
    auto& entry = m_entries[key];   // default-constructs count=0 on first access

    if (entry.count == 0)
        entry.motif = buildMotif(std::hash<std::string>{}(key));

    int repeatIndex = entry.count;
    entry.count++;
    return { entry.motif, repeatIndex };
}

void MotifRegistry::clear()
{
    m_entries.clear();
}
