# CLAUDE.md

This file is the single source of truth for Claude Code when working in this repository.
Update it at the end of every phase before running `/compact`.

---

## Project Overview

**Text To MIDI** by **1032 Studios** — a Windows VST3 MIDI-generator plugin that converts written text into deterministic MIDI melodies. Linguistic structure (word length, syllables, punctuation, repetition) drives musical parameters (rhythm, pitch, velocity, phrase shape) — not trivial ASCII-to-note mappings. Built with CMake, JUCE, and Pamplejuce.

**Phase 1 (MVP) is complete and building.**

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
    Tokenizer.h/.cpp   — text → std::vector<WordToken>
    RhythmEngine.h/.cpp — tokens → beat positions + durations
    PitchEngine.h/.cpp  — tokens → MIDI pitches (scale-degree mapping, contour)
    DynamicsEngine.h/.cpp — tokens → velocity values
    TextPipeline.h/.cpp — orchestrates all engines → std::vector<MusicNote>
  plugin/            — JUCE-dependent code
    PluginProcessor.h/.cpp — AudioProcessor, regenerate(), exportToMidiFile(), processBlock
    PluginEditor.h/.cpp    — TextEditor + Generate + Preview buttons + MidiDragZone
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
    ├─ RhythmEngine    → beat positions + durations
    ├─ PitchEngine     → MIDI pitches (scale-degree, contour, motif cache)
    └─ DynamicsEngine  → velocities
    ↓  std::vector<MusicNote>  (intermediate — no JUCE types)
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
    double startBeat, durationBeats;
    int midiPitch, velocity;
    bool staccato;
};
```

---

## Engine Behaviours (Phase 1)

### Tokenizer
- Splits on whitespace, strips leading/trailing non-alphanumeric
- Detects trailing punctuation (`,` `.` `!` `?` `;` `:`)
- Estimates syllables: count vowel groups, −1 for silent trailing `e`
- Tracks repeated words (case-insensitive set)
- Assigns sentence index (resets after `.` `!` `?`)

### RhythmEngine (word length → beat duration)
| Word length | Duration |
|---|---|
| 1–2 chars | 0.25 (sixteenth) |
| 3–4 | 0.5 (eighth) |
| 5–6 | 1.0 (quarter) |
| 7–8 | 2.0 (half) |
| 9+ | 3.0 (dotted half) |

Rests after punctuation: `,`→0.25, `.`→1.0, `?`→0.5, `!`→0.0, `;`→0.5, `:`→0.25

### PitchEngine
- Scale: C major `[0,2,4,5,7,9,11]`, root = C4 (MIDI 60)
- Scale degree: `std::hash<std::string>{} % 7` on lowercase word
- Contour correction: nudge pitch toward previous register if leap > 5 semitones
- Range clamp: MIDI 48–72 (C3–C5)
- Repeated words: return same pitch as first occurrence (motif seed)

### DynamicsEngine (velocity)
- Base: 72
- Capitalized word: +15
- Short word (≤2 chars): −20
- Exclamation after: +25
- Sentence-final (`.` after): −10
- Clamped to 20–120

### PluginProcessor (MIDI output)
- **Plugin type:** VSTi / Instrument (`IS_SYNTH TRUE`) — stereo audio output (silent), appears on instrument tracks
- Audio output bus: stereo, always silent (`buffer.clear()` in processBlock)
- Incoming MIDI is discarded in processBlock (`midiMessages.clear()`)
- Thread safety: `juce::SpinLock` guards `m_events` vector
  - Message thread (Generate): `ScopedLockType` — blocks briefly
  - Audio thread (processBlock): `ScopedTryLockType` — non-blocking skip
- Transport: uses modern JUCE API `getPlayHead()->getPosition()` (not deprecated `getCurrentPosition`)
- All-notes-off sent on transport stop or playhead jump backward
- State persistence: saves/restores current text via `getStateInformation` / `setStateInformation`
- `exportToMidiFile(file)` — writes standard .mid at 120 BPM, 480 TPQN; called from drag zone
- `getDebugInfo()` — returns `std::vector<NoteDebugInfo>` (token+note pairs) for the preview window

### PluginEditor layout (520 × 300 px default)
- Text editor (main area)
- Bottom row: `[Generate 110px]` `[Preview 70px]` `[Drag to DAW 110px]` `[status label]`
- **Drag to DAW zone:** drag to Reaper/Ableton timeline → writes temp `.mid` → host receives file drop
- **Preview button:** opens `NotePreviewWindow` floating popup; auto-refreshes on Generate

### NotePreviewWindow
- Floating `juce::DocumentWindow`, resizable, stays open until closed
- Shows one row per note: Word | MIDI | Note name | Beat | Dur | Vel | Syl | Punct | Flags
- Flags column: `repeat`, `CAPS`, `staccato`, `filler`
- Auto-refreshes when Generate is clicked while window is open

---

## Phase Plan

| Phase | Description | Status |
|---|---|---|
| 1 | Tokenizer → RhythmEngine → PitchEngine → DynamicsEngine → MIDI output, Generate button | ✅ Done |
| 2 | PhraseEngine, scale selector UI, tempo parameter, articulation, octave range | 🔜 Next |
| 3 | Hash-based MotifRegistry, CMU dictionary integration, debug log output | ⬜ Planned |
| 4 | StyleEngine (Cinematic/Ambient/EDM/Jazz), MIDI drag-and-drop, presets | ⬜ Planned |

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

---

## Code Style

Allman braces, 4-space indent. Resolve all compile warnings before considering a task done. LSP/clangd false positives are normal — ignore unless the actual CMake build fails.
