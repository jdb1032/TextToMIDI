#pragma once
#include <string>
#include <unordered_map>
#include <vector>

// Thin interface over the CMU Pronouncing Dictionary.
// Load once (expensive); query many times (O(1) hash lookup).
class CmuDict
{
public:
    struct CmuSyllable
    {
        std::string vowelPhoneme; // vowel at syllable nucleus, stress digit stripped (e.g. "OW", "AH")
        int         stress;       // 0=unstressed, 1=primary, 2=secondary
    };

    // Load cmudict.dict from the given file path. Returns true on success.
    // Subsequent calls are ignored if already loaded.
    bool load(const std::string& filePath);
    bool isLoaded() const { return m_loaded; }

    // Syllable nuclei for a word, in pronunciation order.
    // Returns empty if the word is not in the dictionary.
    std::vector<CmuSyllable> getSyllables(const std::string& word) const;

    // Full phoneme list (e.g. {"OW1","SH","AH0","N"}) for articulation analysis.
    // Returns empty if the word is not in the dictionary.
    std::vector<std::string> getPhonemes(const std::string& word) const;

    // ── Phoneme classification ───────────────────────────────────────────────
    // Plosives: B D G K P T  — sharp, abrupt release
    static bool isPlosive(const std::string& phoneme);
    // Fricatives: F V S Z SH ZH TH DH HH  — continuous airflow friction
    static bool isFricative(const std::string& phoneme);
    // Affricates: CH JH  — stop + fricative combination
    static bool isAffricate(const std::string& phoneme);

private:
    // word (lowercase) → phoneme list (raw, with stress digits on vowels)
    std::unordered_map<std::string, std::vector<std::string>> m_entries;
    bool m_loaded = false;

    static std::string normalize(const std::string& word);
    static bool        isVowelPhoneme(const std::string& phoneme);
    static int         extractStress(const std::string& phoneme);   // "OW1" → 1
    static std::string stripStress(const std::string& phoneme);     // "OW1" → "OW"
};
