#pragma once
#include <string>
#include <unordered_map>
#include <utility>

// Tracks per-word motif seeds across a single generation pass.
// Same word always produces the same base motif (hash-derived); subsequent
// occurrences get a different variation index so repeated words sound related
// but not identical.
class MotifRegistry
{
public:
    struct Motif
    {
        int degreeOffset  = 0;  // -2 to +2 — biases the hash-computed scale degree
        int registerShift = 0;  // 0 or -12 — lowers the word's default register
    };

    // Returns {motif, repeatIndex} where repeatIndex==0 means first occurrence,
    // 1 = second, 2 = third, etc.  Increments the count each call.
    std::pair<Motif, int> getMotifAndCount(const std::string& word);

    void clear();

private:
    struct Entry
    {
        Motif motif;
        int   count = 0;
    };

    std::unordered_map<std::string, Entry> m_entries;

    static std::string normalize(const std::string& word);
    static Motif       buildMotif(std::size_t hash);
};
