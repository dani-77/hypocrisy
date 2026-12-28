#pragma once

#include <QHash>
#include <QList>
#include <QString>

// The output of `pactl info` and `pactl list sinks` (or sources, or sink-inputs)
// in the C locale. Not its JSON, which in version 17 turns any text with accents
// into "(null)".
namespace Pactl {
struct Entry {
    QString index;
    // Such as Name, Description and Mute.
    QHash<QString, QString> fields;
    // Such as application.name.
    QHash<QString, QString> properties;
    // The loudest channel, in percent.
    int level = 0;
    // It has ports, and nothing is plugged in any of them.
    bool unplugged = false;
};

struct State {
    // It was the output of `pactl info`, at least.
    bool valid = false;
    QString defaultSink;
    QString defaultSource;
    QList<Entry> sinks;
    QList<Entry> sources;
    QList<Entry> sinkInputs;
};

State parse(const QString &output);
}
