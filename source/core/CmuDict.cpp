#include "CmuDict.h"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>

// ── Static helpers ────────────────────────────────────────────────────────────

std::string CmuDict::normalize(const std::string& word)
{
    std::string s = word;
    std::transform(s.begin(), s.end(), s.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

bool CmuDict::isVowelPhoneme(const std::string& phoneme)
{
    // Vowel phonemes always end with a stress digit (0, 1, or 2)
    return !phoneme.empty()
        && std::isdigit(static_cast<unsigned char>(phoneme.back()));
}

int CmuDict::extractStress(const std::string& phoneme)
{
    if (!phoneme.empty() && std::isdigit(static_cast<unsigned char>(phoneme.back())))
        return phoneme.back() - '0';
    return -1;
}

std::string CmuDict::stripStress(const std::string& phoneme)
{
    if (!phoneme.empty() && std::isdigit(static_cast<unsigned char>(phoneme.back())))
        return phoneme.substr(0, phoneme.size() - 1);
    return phoneme;
}

bool CmuDict::isPlosive(const std::string& p)
{
    // Strip stress digit if present (shouldn't be on plosives, but be safe)
    const std::string& s = (isVowelPhoneme(p)) ? p.substr(0, p.size()-1) : p;
    return s=="B" || s=="D" || s=="G" || s=="K" || s=="P" || s=="T";
}

bool CmuDict::isFricative(const std::string& p)
{
    const std::string& s = (isVowelPhoneme(p)) ? p.substr(0, p.size()-1) : p;
    return s=="F"  || s=="V"  || s=="S"  || s=="Z"
        || s=="SH" || s=="ZH" || s=="TH" || s=="DH" || s=="HH";
}

bool CmuDict::isAffricate(const std::string& p)
{
    const std::string& s = (isVowelPhoneme(p)) ? p.substr(0, p.size()-1) : p;
    return s=="CH" || s=="JH";
}

// ── load ──────────────────────────────────────────────────────────────────────

bool CmuDict::load(const std::string& filePath)
{
    if (m_loaded) return true;

    std::ifstream file(filePath);
    if (!file.is_open()) return false;

    std::string line;
    m_entries.reserve(140'000);

    while (std::getline(file, line))
    {
        // Skip comments and blank lines
        if (line.empty() || line[0] == ';') continue;

        std::istringstream iss(line);
        std::string word;
        if (!(iss >> word)) continue;

        // Skip alternate pronunciations: "word(2)", "word(3)", etc.
        if (word.find('(') != std::string::npos) continue;

        // Parse phonemes, stopping at '#' (inline comment)
        std::vector<std::string> phonemes;
        std::string ph;
        while (iss >> ph)
        {
            if (ph == "#") break;
            phonemes.push_back(ph);
        }

        if (!phonemes.empty())
            m_entries.emplace(word, std::move(phonemes));
    }

    m_loaded = !m_entries.empty();
    return m_loaded;
}

// ── queries ───────────────────────────────────────────────────────────────────

std::vector<std::string> CmuDict::getPhonemes(const std::string& word) const
{
    auto it = m_entries.find(normalize(word));
    if (it == m_entries.end()) return {};
    return it->second;
}

std::vector<CmuDict::CmuSyllable> CmuDict::getSyllables(const std::string& word) const
{
    auto phonemes = getPhonemes(word);
    if (phonemes.empty()) return {};

    std::vector<CmuSyllable> syllables;
    for (const auto& ph : phonemes)
    {
        if (isVowelPhoneme(ph))
        {
            CmuSyllable syl;
            syl.vowelPhoneme = stripStress(ph);
            syl.stress       = extractStress(ph);
            syllables.push_back(syl);
        }
    }
    return syllables;
}
