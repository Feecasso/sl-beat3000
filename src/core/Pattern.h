#pragma once

#include <QByteArray>
#include <QString>
#include <array>

// Native composition model. A Song owns the rack channels globally (as FL-style
// pattern workflows do), while each pattern owns its step/note data. Fixed
// capacities keep the audio renderer allocation-free; they are documented caps,
// not "unlimited" claims.
inline constexpr int kMaxChannels = 32;
inline constexpr int kMaxPatterns = 32;
inline constexpr int kMaxSteps = 64;
inline constexpr int kMaxNotesPerPattern = 512;
inline constexpr int kMaxTotalNotes = kMaxPatterns * kMaxNotesPerPattern;
inline constexpr int kMaxNotesPerStep = 8;
inline constexpr int kMaxPlaylistClips = 512;
inline constexpr int kTimelineSteps = 4096; // 256 bars of 16 steps.
inline constexpr int kMaxActivePatternsPerStep = 4;
inline constexpr int kMaxMixerTracks = 32;
inline constexpr int kMaxFxSlots = 8;
inline constexpr int kMasterTrack = 0;

enum class InstrumentType : int {
    Kick = 0,
    Snare = 1,
    ClosedHat = 2,
    OpenHat = 3,
    Subtractive = 4,
    FM = 5,
    Additive = 6,
    Bass = 7
};

struct Note {
    int channel = -1;
    int start = -1;   // Step inside the pattern.
    int length = 1;   // Steps.
    int pitch = 60;   // MIDI note number.
    quint8 velocity = 96;
    quint8 probability = 100;

    bool operator==(const Note &other) const;
    bool operator!=(const Note &other) const { return !(*this == other); }
};

struct ChannelState {
    QString name;
    int instrument = int(InstrumentType::Subtractive);
    int baseNote = 60;
    float gain = 0.85f;
    float pan = 0.0f;       // -1 left, +1 right.
    bool mute = false;
    bool solo = false;
    int mixerTrack = 1;
    int color = 0;

    bool operator==(const ChannelState &other) const;
    bool operator!=(const ChannelState &other) const { return !(*this == other); }
};

struct PatternState {
    QString name;
    int stepsPerBar = 16;
    int swing = 0;          // 0-60 percent of a 16th note.
    std::array<Note, kMaxNotesPerPattern> notes{};
    int noteCount = 0;
    QByteArray reserved;    // Unknown pattern-level JSON fields.

    bool operator==(const PatternState &other) const;
    bool operator!=(const PatternState &other) const { return !(*this == other); }
};

enum class ClipType : int { Pattern = 0, Audio = 1, Automation = 2 };

struct PlaylistClip {
    int track = 0;
    int type = int(ClipType::Pattern);
    int pattern = 0;
    int startBar = 0;
    int lengthBars = 1;
    int color = 0;
    bool mute = false;
    QString audioPath;
    int automationTarget = -1;

    bool operator==(const PlaylistClip &other) const;
    bool operator!=(const PlaylistClip &other) const { return !(*this == other); }
};

struct MixerTrack {
    QString name;
    float volume = 0.8f;
    float pan = 0.0f;
    bool mute = false;
    bool solo = false;
    int color = 0;
    std::array<int, kMaxFxSlots> fx{}; // Reserved plugin slots; no DSP here yet.

    bool operator==(const MixerTrack &other) const;
    bool operator!=(const MixerTrack &other) const { return !(*this == other); }
};

struct Song {
    int tempo = 120;
    int loopBars = 1;
    bool songMode = false;
    int channelCount = 4;
    int patternCount = 1;
    int activePattern = 0;
    int mixerTrackCount = 5; // Master + four default inserts.
    std::array<ChannelState, kMaxChannels> channels{};
    std::array<PatternState, kMaxPatterns> patterns{};
    std::array<PlaylistClip, kMaxPlaylistClips> clips{};
    int clipCount = 0;
    std::array<MixerTrack, kMaxMixerTracks> mixer{};
    QByteArray reserved; // Unknown top-level JSON fields.

    Song();

    bool operator==(const Song &other) const;
    bool operator!=(const Song &other) const { return !(*this == other); }
};

// Backward-compatible name used by older call sites and tests.
using Pattern = Song;

QString defaultChannelName(int channel);
QString defaultInstrumentName(int instrument);
bool validSong(const Song &song, QString *error = nullptr);
