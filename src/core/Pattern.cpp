#include "Pattern.h"
#include <QObject>

ChannelState::ChannelState() {
    velocity.fill(96);
}

QString defaultChannelName(int channel) {
    static const char *names[kChannelCount] = {"Kick", "Snare", "Closed hat", "Open hat"};
    return QObject::tr(channel >= 0 && channel < kChannelCount ? names[channel] : "Channel");
}

bool Pattern::operator==(const Pattern &other) const {
    if (tempo != other.tempo || loopBars != other.loopBars || reserved != other.reserved)
        return false;
    for (int c = 0; c < kChannelCount; ++c) {
        const auto &a = channels[c];
        const auto &b = other.channels[c];
        if (a.name != b.name || a.on != b.on || a.velocity != b.velocity ||
            a.gain != b.gain || a.mute != b.mute || a.solo != b.solo)
            return false;
    }
    return true;
}
