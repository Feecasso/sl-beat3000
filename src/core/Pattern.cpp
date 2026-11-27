#include "Pattern.h"

#include <QObject>

namespace {
void setDefaultChannel(ChannelState &channel, const QString &name, int instrument,
                       int baseNote, int mixerTrack, float pan) {
    channel.name = name;
    channel.instrument = instrument;
    channel.baseNote = baseNote;
    channel.mixerTrack = mixerTrack;
    channel.pan = pan;
    channel.gain = 0.85f;
    channel.color = mixerTrack;
}
} // namespace

Song::Song() {
    setDefaultChannel(channels[0], QObject::tr("Kick"), int(InstrumentType::Kick), 36, 1, 0.0f);
    setDefaultChannel(channels[1], QObject::tr("Snare"), int(InstrumentType::Snare), 38, 2, 0.0f);
    setDefaultChannel(channels[2], QObject::tr("Closed hat"), int(InstrumentType::ClosedHat), 42, 3, 0.15f);
    setDefaultChannel(channels[3], QObject::tr("Poly synth"), int(InstrumentType::Subtractive), 60, 4, -0.15f);

    patterns[0].name = QObject::tr("Pattern 1");
    mixer[0].name = QObject::tr("Master");
    mixer[1].name = QObject::tr("Drums");
    mixer[2].name = QObject::tr("Percussion");
    mixer[3].name = QObject::tr("Hi-hats");
    mixer[4].name = QObject::tr("Synth");
}

QString defaultChannelName(int channel) {
    if (channel < 0 || channel >= kMaxChannels) return QObject::tr("Channel");
    return QObject::tr("Channel %1").arg(channel + 1);
}

QString defaultInstrumentName(int instrument) {
    switch (InstrumentType(instrument)) {
    case InstrumentType::Kick: return QObject::tr("Kick");
    case InstrumentType::Snare: return QObject::tr("Snare");
    case InstrumentType::ClosedHat: return QObject::tr("Closed hat");
    case InstrumentType::OpenHat: return QObject::tr("Open hat");
    case InstrumentType::Subtractive: return QObject::tr("Subtractive");
    case InstrumentType::FM: return QObject::tr("FM");
    case InstrumentType::Additive: return QObject::tr("Additive");
    case InstrumentType::Bass: return QObject::tr("Bass");
    }
    return QObject::tr("Custom");
}

bool Note::operator==(const Note &other) const {
    return channel == other.channel && start == other.start && length == other.length &&
           pitch == other.pitch && velocity == other.velocity &&
           probability == other.probability;
}

bool ChannelState::operator==(const ChannelState &other) const {
    return name == other.name && instrument == other.instrument &&
           baseNote == other.baseNote && gain == other.gain && pan == other.pan &&
           mute == other.mute && solo == other.solo &&
           mixerTrack == other.mixerTrack && color == other.color;
}

bool PatternState::operator==(const PatternState &other) const {
    if (name != other.name || stepsPerBar != other.stepsPerBar ||
        swing != other.swing || noteCount != other.noteCount ||
        reserved != other.reserved)
        return false;
    for (int i = 0; i < noteCount; ++i)
        if (notes[i] != other.notes[i]) return false;
    return true;
}

bool AutomationPoint::operator==(const AutomationPoint &other) const {
    return step == other.step && value == other.value;
}

bool PlaylistClip::operator==(const PlaylistClip &other) const {
    if (track != other.track || type != other.type || pattern != other.pattern ||
        startBar != other.startBar || lengthBars != other.lengthBars ||
        color != other.color || mute != other.mute || audioPath != other.audioPath ||
        automationTarget != other.automationTarget ||
        automationType != other.automationType ||
        automationIndex != other.automationIndex ||
        automationPointCount != other.automationPointCount)
        return false;
    for (int i = 0; i < automationPointCount; ++i)
        if (automationPoints[i] != other.automationPoints[i]) return false;
    return true;
}

bool MixerTrack::operator==(const MixerTrack &other) const {
    return name == other.name && volume == other.volume && pan == other.pan &&
           mute == other.mute && solo == other.solo && color == other.color &&
           fx == other.fx;
}

bool Song::operator==(const Song &other) const {
    if (tempo != other.tempo || loopBars != other.loopBars ||
        songMode != other.songMode || channelCount != other.channelCount ||
        patternCount != other.patternCount || activePattern != other.activePattern ||
        mixerTrackCount != other.mixerTrackCount || clipCount != other.clipCount ||
        reserved != other.reserved)
        return false;
    for (int i = 0; i < channelCount; ++i)
        if (channels[i] != other.channels[i]) return false;
    for (int i = 0; i < patternCount; ++i)
        if (patterns[i] != other.patterns[i]) return false;
    for (int i = 0; i < clipCount; ++i)
        if (clips[i] != other.clips[i]) return false;
    for (int i = 0; i < mixerTrackCount; ++i)
        if (mixer[i] != other.mixer[i]) return false;
    return true;
}

bool validSong(const Song &song, QString *error) {
    auto fail = [error](const QString &text) {
        if (error) *error = text;
        return false;
    };
    if (song.tempo < 40 || song.tempo > 240)
        return fail(QObject::tr("Tempo must be 40-240 BPM."));
    if (song.loopBars < 1 || song.loopBars > 16)
        return fail(QObject::tr("Loop length must be 1-16 bars."));
    if (song.channelCount < 1 || song.channelCount > kMaxChannels)
        return fail(QObject::tr("Channel count is out of range."));
    if (song.patternCount < 1 || song.patternCount > kMaxPatterns)
        return fail(QObject::tr("Pattern count is out of range."));
    if (song.activePattern < 0 || song.activePattern >= song.patternCount)
        return fail(QObject::tr("Selected pattern is out of range."));
    if (song.mixerTrackCount < 2 || song.mixerTrackCount > kMaxMixerTracks)
        return fail(QObject::tr("Mixer track count is out of range."));
    if (song.clipCount < 0 || song.clipCount > kMaxPlaylistClips)
        return fail(QObject::tr("Playlist clip count is out of range."));
    for (int p = 0; p < song.patternCount; ++p) {
        const auto &pattern = song.patterns[p];
        if (pattern.stepsPerBar < 4 || pattern.stepsPerBar > kMaxSteps ||
            pattern.stepsPerBar % 4 != 0)
            return fail(QObject::tr("Pattern steps must be a multiple of four."));
        if (pattern.swing < 0 || pattern.swing > 60)
            return fail(QObject::tr("Swing must be 0-60 percent."));
        if (pattern.noteCount < 0 || pattern.noteCount > kMaxNotesPerPattern)
            return fail(QObject::tr("Note count is out of range."));
        for (int i = 0; i < pattern.noteCount; ++i) {
            const auto &note = pattern.notes[i];
            if (note.channel < 0 || note.channel >= song.channelCount ||
                note.start < 0 || note.start >= pattern.stepsPerBar ||
                note.length < 1 || note.length > pattern.stepsPerBar ||
                note.start + note.length > pattern.stepsPerBar ||
                note.pitch < 0 || note.pitch > 127 || note.velocity < 1 ||
                note.velocity > 127 || note.probability < 1 || note.probability > 100)
                return fail(QObject::tr("Pattern contains an invalid note."));
        }
    }
    for (int c = 0; c < song.channelCount; ++c) {
        const auto &channel = song.channels[c];
        if (channel.gain < 0.0f || channel.gain > 1.0f || channel.pan < -1.0f ||
            channel.pan > 1.0f || channel.baseNote < 0 || channel.baseNote > 127 ||
            channel.mixerTrack < 1 || channel.mixerTrack >= song.mixerTrackCount ||
            channel.instrument < 0 || channel.instrument > int(InstrumentType::Bass))
            return fail(QObject::tr("Channel %1 has invalid settings.").arg(c + 1));
    }
    for (int i = 0; i < song.clipCount; ++i) {
        const auto &clip = song.clips[i];
        if (clip.track < 1 || clip.track >= song.mixerTrackCount ||
            clip.startBar < 0 || clip.startBar >= 256 || clip.lengthBars < 1 ||
            clip.lengthBars > 64 || clip.startBar + clip.lengthBars > 256)
            return fail(QObject::tr("Playlist clip is out of range."));
        if (clip.type == int(ClipType::Pattern) &&
            (clip.pattern < 0 || clip.pattern >= song.patternCount))
            return fail(QObject::tr("Playlist clip references a missing pattern."));
        if (clip.type == int(ClipType::Automation)) {
            if (clip.automationType < int(AutomationTarget::MixerVolume) ||
                clip.automationType > int(AutomationTarget::ChannelPan))
                return fail(QObject::tr("Automation clip has an unknown target."));
            const bool mixerTarget = clip.automationType <= int(AutomationTarget::MixerPan);
            const int limit = mixerTarget ? song.mixerTrackCount : song.channelCount;
            if (clip.automationIndex < 0 || clip.automationIndex >= limit)
                return fail(QObject::tr("Automation clip target is out of range."));
            if (clip.automationPointCount < 0 ||
                clip.automationPointCount > kMaxAutomationPoints)
                return fail(QObject::tr("Automation point count is out of range."));
            const int lengthSteps = clip.lengthBars * kTimelineStepsPerBar;
            int previousStep = -1;
            for (int point = 0; point < clip.automationPointCount; ++point) {
                const auto &value = clip.automationPoints[point];
                if (value.step < 0 || value.step >= lengthSteps || value.step <= previousStep ||
                    value.value > 100)
                    return fail(QObject::tr("Automation points must be ordered and in range."));
                previousStep = value.step;
            }
        }
    }
    for (int t = 0; t < song.mixerTrackCount; ++t) {
        const auto &track = song.mixer[t];
        if (track.volume < 0.0f || track.volume > 1.5f || track.pan < -1.0f ||
            track.pan > 1.0f)
            return fail(QObject::tr("Mixer track %1 has invalid settings.").arg(t + 1));
    }
    return true;
}
