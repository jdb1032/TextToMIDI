# CLAUDE.md

This file is the single source of truth for Claude Code when working in this repository.
Update it at the end of every phase before running `/compact`.

---

## Project Overview

**Text To MIDI** by **1032 Studios** — a Windows VST3 MIDI-generator plugin that converts written text into deterministic MIDI melodies. Linguistic structure (word length, syllables, punctuation, repetition) drives musical parameters (rhythm, pitch, velocity, phrase shape) — not trivial ASCII-to-note mappings. Built with CMake, JUCE, and Pamplejuce.

**Phase 1 (MVP) is complete. Phase 2 (Musical Coherence) is complete. Phase 3 (Expressiveness) is complete.**

---

## Build System

| Setting | Value |
|---|---|
| Build folder | `D:\Program Files\Plugin Dev\TextToMIDI\build\` |
| JUCE location | `D:\Program Files\Plugin Dev\JUCE\` (sibling folder) |
| Formats built | Standalone + VST3 |
| CMake configure | `cmake -B build -S . -G "Visual Studio 17 2022" -A x64` |
| Build command | `cmake --build build --config Debug` |
| VST3 install path | `C:\Program Files\Common Files\VST3\Text To MIDI.vst3` |
| Standalone path | `build\TextToMIDI_artefacts\Debug\Standalone\Text To MIDI.exe` |

> **Tests are disabled.** `include(Tests)` is commented out in CMakeLists.txt — Catch2 can't download due to a git SSL cert issue on this machine.
> Fix: `git config --global http.sslVerify false`, then uncomment the line and reconfigure.
> Test file: `tests/TokenizerTests.cpp`

---

## Project Identity (CMakeLists.txt)

| Key | Value |
|---|---|
| `PROJECT_NAME` | `TextToMIDI` |
| `PRODUCT_NAME` | `Text To MIDI` |
| `COMPANY_NAME` | `1032 Studios` |
| `BUNDLE_ID` | `com.1032studios.texttomidi` |
| `PLUGIN_MANUFACTURER_CODE` | `TosS` |
| `PLUGIN_CODE` | `TtMI` |
| `FORMATS` | `Standalone VST3` |
| `IS_SYNTH` | `TRUE` (instrument track — universally supported across DAWs) |
| `IS_MIDI_EFFECT` | `FALSE` |
| `NEEDS_MIDI_INPUT` | `FALSE` (we generate MIDI; don't need to receive it) |
| `NEEDS_MIDI_OUTPUT` | `TRUE` |
| `VST3_CATEGORIES` | `Instrument\|Synth` |
| `EDITOR_WANTS_KEYBOARD_FOCUS` | `TRUE` |

---

## Source Layout

```
source/
  core/              — JUCE-free static library (TextToMIDICore) — fully testable
    MusicTypes.h       — shared structs: WordToken, MusicNote (no JUCE includes)
    ScaleLibrary.h     — preset scale definitions + kNoteNames array
    Tokenizer.h/.cpp   — text → std::vector<WordToken>
    RhythmEngine.h/.cpp — tokens → beat positions + durations + staccato flag
    PhraseEngine.h/.cpp — tokens → phrase arc values (sentence build/peak/resolve)
    PitchEngine.h/.cpp  — tokens + arcs → MIDI pitches (variable scale, contour)
    DynamicsEngine.h/.cpp — tokens → velocity values
    CmuDict.h/.cpp     — CMU Pronouncing Dictionary loader; syllable + phoneme queries
    TextPipeline.h/.cpp — orchestrates engines + CMU syllable expansion → PipelineOutput
  plugin/            — JUCE-dependent code
    PluginProcessor.h/.cpp — AudioProcessor, regenerate(), exportToMidiFile(), processBlock
    PluginEditor.h/.cpp    — TextEditor + Generate + Preview + scale selector + tempo controls
    NotePreviewWindow.h/.cpp — floating popup table: word / pitch / beat / dur / vel / flags
```

All core files are picked up by `GLOB_RECURSE` in CMakeLists.txt. New files are included automatically.

---

## Architecture: Pipeline

```
User input (text string)
    ↓  PluginProcessor::regenerate()
    ↓  TextPipeline::process()
    ├─ Tokenizer       → std::vector<WordToken>
    ├─ PhraseEngine    → std::vector<float> phraseArcs  (per-token arc -1…+1)
    ├─ RhythmEngine    → beat positions + durations
    ├─ PitchEngine     → MIDI pitches (variable scale, contour, phrase arc, motif cache)
    └─ DynamicsEngine  → velocities
    ↓  PipelineOutput { notes, tokens, sourceTokenIndex }
    │  (note count ≥ token count after CMU syllable expansion)
    ↓  PluginProcessor::buildEvents()
    ↓  std::vector<TimedEvent> { beatTime, juce::MidiMessage }  (sorted)
    ↓  processBlock() — reads DAW ppqPosition, outputs events in current buffer window
DAW MIDI output
```

**Core engines never touch JUCE types.** `PluginProcessor` is the only JUCE boundary.

---

## Key Data Structures

```cpp
struct WordToken {
    std::string text;
    int length, syllables;
    bool startsWithVowel, repeated, capitalized;
    char punctuationAfter;  // '\0' if none
    int sentenceIndex, positionInSentence, sentenceLength;
};

struct MusicNote {
    double startBeat = 0.0, durationBeats = 0.0;
    int midiPitch = 60, velocity = 72;
    bool staccato = false;
    bool accent = false;           // fricative/affricate onset — velocity already boosted
    std::string motifLabel;        // "" = first occurrence; "var-1"/"var-2"/"var-3+" for repeats
    std::string vowelPhoneme;      // CMU vowel nucleus e.g. "OW", "AH"; "" if no CMU data
    int stressLevel = -1;          // -1=no data, 0=unstressed, 1=primary, 2=secondary
    int sylIndex = 0;              // 0-based syllable index within source word
};
```

---

## Engine Behaviours (Phase 1 + 2 + 3)

### Tokenizer
- Splits on whitespace, strips leading/trailing non-alphanumeric
- Detects trailing punctuation (`,` `.` `!` `?` `;` `:`)
- Estimates syllables: vowel groups + trailing-`y` rule + silent-`e` subtraction (with `-Cle` exemption) + silent-`-ed` subtraction (unless `-ted`/`-ded`)
- Tracks repeated words (case-insensitive set)
- Assigns sentence index (resets after `.` `!` `?`), positionInSentence, sentenceLength

### RhythmEngine (word length → beat duration)
| Word length | Duration |
|---|---|
| 1–2 chars | 0.25 (sixteenth) |
| 3–4 | 0.5 (eighth) |
| 5–6 | 1.0 (quarter) |
| 7–8 | 2.0 (half) |
| 9+ | 3.0 (dotted half) |

Rests after punctuation: `,`→0.25, `.`→1.0, `?`→0.5, `!`→0.0, `;`→0.5, `:`→0.25  
Comma also shortens note duration by ×0.75

### PhraseEngine (Phase 2)
- Computes arc per token in range [−1.0, +1.0] from sentence position
- Arc shape: piecewise linear — rises 0→1 from position 0→60%, resolves 1→−0.5 from 60→100%
- Single-word sentences return 0.0 (neutral)

### PitchEngine
- Config: `rootMidi` (60–71 = C4–B4), `scaleIntervals` (vector<int> relative to root), `rangeLow/High`
- Scale degree: `std::hash<std::string>{}(lowercase_word) % scaleIntervals.size()` (normalized to lowercase)
- `scaleDegreeToMidi`: `rootMidi + scaleIntervals[step] + octaveOffset * 12`
- Contour correction: nudge toward previous pitch register if leap > 5 semitones
- **Phrase arc (Phase 2):** arc > 0.7 → nudge +12 (upper register); arc < −0.3 → nudge −12 (lower register)
- **Question rise (Phase 2):** last word of question sentence gets +3 semitones (rising inflection)
- **MotifRegistry (Phase 3):** replaces simple pitch cache; provides hash-derived degree bias and register shift per word; repeats get pitch variations (inversion → transposition → reinforcement cycle)
- After `process()`, `getMotifLabels()` returns parallel vector of `""` / `"var-1"` / `"var-2"` / `"var-3+"` labels
- Range clamped to [rangeLow, rangeHigh]

### MotifRegistry (Phase 3)
- Maps each unique word (normalized lowercase) to a hash-derived `{degreeOffset ∈ [−2,+2], registerShift ∈ {0, −12}}`
- `getMotifAndCount(word)` returns `{Motif, repeatIndex}` where 0=first occurrence; increments count each call
- Instantiated fresh inside `PitchEngine::process()` — tracks repeats per generation only

### CmuDict (Phase 3.5)
- Loads `cmudict.dict` (135k entries) from disk once; query-only after that
- Word keys are lowercase; lookup normalizes input word
- Alternate pronunciations `word(2)` skipped — only first pronunciation stored
- `getSyllables(word)` → `vector<CmuSyllable>` where each has `{vowelPhoneme, stress}` (0/1/2)
- `getPhonemes(word)` → raw phoneme list for articulation analysis
- Static classifiers: `isPlosive()` (B D G K P T), `isFricative()` (F V S Z SH ZH TH DH HH), `isAffricate()` (CH JH)
- Dict file copied by CMake to: `Standalone/cmudict.dict` and `VST3.vst3/Contents/Resources/cmudict.dict`
- PluginProcessor::findCmuDictFile() searches: sibling of binary, then `../Resources/` (VST3 bundle)

### TextPipeline syllable expansion (Phase 3.5)
- `PipelineOutput { notes, tokens, sourceTokenIndex }` — returned by `process()`
- `sourceTokenIndex[i]` = which WordToken produced notes[i] (needed because notes.size() ≥ tokens.size())
- Per word: look up CMU syllables. If found with 2+ syllables → expand; else single note (fallback)
- **Duration weights:** primary stress=1.5×, secondary=1.2×, unstressed=0.7× (normalised to word's total duration)
- **Pitch per syllable:** primary stress = anchor (word's motif pitch); secondary = anchor−1 semitone; unstressed = anchor−2 semitones (neighbor tone, speech-like motion)
- **Velocity per syllable:** primary +15, secondary +5, unstressed −12; fricative/affricate onset → first syllable +10, `accent=true`
- **Staccato from plosive ending:** last phoneme plosive → last syllable of word gets `staccato=true`
- Minimum syllable duration: 0.125 beats (32nd note)

### DynamicsEngine (velocity)
- Base: 72
- Capitalized word: +15
- Short word (≤2 chars): −20
- Exclamation after: +25
- Sentence-final (`.` after): −10
- Clamped to 20–120 (CMU syllable expansion applies additional stress-based adjustments on top)

### PluginProcessor
- **Plugin type:** VSTi / Instrument (`IS_SYNTH TRUE`) — stereo audio output (silent), instrument tracks
- `m_cmuDict` (CmuDict) — loaded once in constructor from file; passed by const-ref to TextPipeline
- `m_pitchConfig` (PitchEngine::Config) — message thread only; set via `setPitchConfig()`
- `m_followDawTempo` (atomic<bool>, default true) — follow DAW BPM or use manual
- `m_manualBpm` (atomic<float>, default 120.0) — manual BPM when not following DAW
- Thread safety: `mutable juce::SpinLock` on `m_events`
- Staccato: `,` `;` `!` → note shortened to 50% in `buildEvents()` (plosive staccato applied at TextPipeline level)
- State persistence: XML via `copyXmlToBinary` / `getXmlFromBinary`
  - Fields: `text`, `followDaw`, `bpm`, `rootMidi`, `scale` (comma-separated intervals)
  - Legacy fallback: reads old plain-string state format
- `exportToMidiFile()`: uses manualBpm when in manual mode, 120 BPM when following DAW (DAW overrides on import)

### PluginEditor layout (520 × 420 px default, resizable)
- **Text editor** (fills remaining space)
- **Scale row:** Root ComboBox (C–B) | Scale Type ComboBox (8 presets + Custom) | Edit toggle button
- **Scale editor row** (hidden by default, shown when Edit is toggled): 12 chromatic note buttons
  - Root note: blue highlight; active notes: green; inactive: dark grey
  - Toggle a note on/off; minimum 2 notes enforced; root cannot be removed
  - Switching preset overwrites toggles; manually editing toggles sets scale to "Custom"
- **Tempo row:** Follow DAW toggle | BPM label | BPM slider (40–240, disabled when Follow DAW is on)
- **Bottom row:** `[Generate 110px]` `[Preview 70px]` `[Drag to DAW 110px]` `[status label]`

### Scale presets (ScaleLibrary.h)
| Name | Intervals |
|---|---|
| Major | 0,2,4,5,7,9,11 |
| Natural Minor | 0,2,3,5,7,8,10 |
| Dorian | 0,2,3,5,7,9,10 |
| Mixolydian | 0,2,4,5,7,9,10 |
| Pentatonic Maj | 0,2,4,7,9 |
| Pentatonic Min | 0,3,5,7,10 |
| Whole Tone | 0,2,4,6,8,10 |
| Chromatic | 0–11 |

### NotePreviewWindow
- Floating `juce::DocumentWindow`, resizable, stays open until closed
- Shows one row per note: Word | MIDI | Note name | Beat | Dur | Vel | Syl | Punct | Ph | Motif | Flags
- Word column: shows "word/N" (e.g. "ocean/1", "ocean/2") when CMU syllable data present
- Ph column: CMU vowel phoneme + stress digit (e.g. "OW1", "AH0"); or "Nsyl" heuristic if no CMU data
- Motif column: `-` for first occurrence; `var-1` / `var-2` / `var-3+` for repeated words
- Flags column: `repeat`, `CAPS`, `staccato`, `accent`, `filler`
- Auto-refreshes when Generate is clicked while window is open

---

## Phase Plan

| Phase | Description | Status |
|---|---|---|
| 1 | Tokenizer → RhythmEngine → PitchEngine → DynamicsEngine → MIDI output, Generate button | ✅ Done |
| 2 | PhraseEngine, scale selector UI, tempo parameter (follow DAW / manual), articulation, custom scale editor | ✅ Done |
| 3 | Hash-based MotifRegistry, improved syllable heuristic, Motif column in preview | ✅ Done |
| 3.5 | CMU Pronouncing Dictionary: per-syllable note expansion, stress-aware dynamics, phoneme articulation | ✅ Done |
| 4 | StyleEngine (Cinematic/Ambient/EDM/Jazz), presets save/load | ⬜ Planned |

## Future Feature Notes (Post Phase 4)

- **Fricative/affricate mapping extensions**: Currently fricative-starting words get `accent=true` + velocity boost. Future: map specific phoneme *categories* (e.g. sibilants S/Z/SH/ZH = "sibilance", stops B/D/G/K/P/T = "percussive attack") to distinct MIDI articulation or CC messages for expressive performance.
- **Rhythmic/beat output mode**: Map text to General MIDI drum notes rather than melodic pitches. Default GM drum mapping: C2=kick (36), D2=snare (38), F#2=closed hi-hat (42), A2=open hi-hat (46), etc. Syllable stress → kick/snare; unstressed → hi-hat. Enable via a mode toggle in the UI alongside the existing melodic mode.

---

## Windows Gotchas

### 1. PowerShell falsely reports cmake exit code 1
PowerShell sets `$?=false` when any native command writes to stderr. A successful cmake build may report failure. Use `cmd.exe /d /c` in `tasks.json` instead, or filter output.

### 2. JUCE FontOptions API (JUCE 8.x)
Old `Font(name, size, style)` constructor is deprecated. Use:
```cpp
juce::Font(juce::FontOptions(15.0f))
juce::Font(juce::FontOptions().withHeight(20.0f))
```

### 3. JUCE playhead API (JUCE 8.x)
`getCurrentPosition(info)` is deprecated. Use:
```cpp
auto pos = getPlayHead()->getPosition();
double ppq = pos->getPpqPosition().orFallback(0.0);
double bpm = pos->getBpm().orFallback(120.0);
bool isPlaying = pos->getIsPlaying();
```

### 4. `juce::AudioProcessor::playHead` member name conflict
Don't name local variables `playHead` in `processBlock` — shadows the JUCE base class member. Use `head` instead.

### 5. Drag-to-DAW file caching
Always use a unique temp filename (e.g. timestamp-based) for MIDI drag exports. DAWs cache file contents by path — reusing the same filename silently delivers stale MIDI.

### 6. `mutable` on SpinLock
`exportToMidiFile` is `const` but takes a SpinLock. Declare `m_eventsLock` as `mutable juce::SpinLock` to allow locking in const methods.

---

## Code Style

Allman braces, 4-space indent. Resolve all compile warnings before considering a task done. LSP/clangd false positives are normal — ignore unless the actual CMake build fails.
