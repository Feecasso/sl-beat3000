#pragma once

#include <QByteArray>
#include <QString>
#include <array>

inline constexpr int kChannelCount = 4;
inline constexpr int kStepsPerBar = 16;
inline constexpr int kMaxSteps = kChannelCount * kStepsPerBar;

// Plain, copyable composition state. The audio engine keeps an atomic mirror
// of this data; the UI and persistence code only touch this representation.
struct ChannelState {
    QString name;
    std::array<bool, kStepsPerBar> on{};
    std::array<quint8, kStepsPerBar> velocity{};
    float gain = 0.85f;
    bool mute = false;
    bool solo = false;

    ChannelState();
};

struct Pattern {
    int tempo = 120;
    int loopBars = 1;
    std::array<ChannelState, kChannelCount> channels;
    QByteArray reserved; // Serialized unknown JSON fields, preserved on save.

    bool operator==(const Pattern &other) const;
    bool operator!=(const Pattern &other) const { return !(*this == other); }
};

QString defaultChannelName(int channel);
