#include "pactlparser.h"

#include <QRegularExpression>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace {
int loudest(const QString &volume)
{
    static const QRegularExpression percent(u"(\\d+)%"_s);
    int level = 0;
    for (const QRegularExpressionMatch &match : percent.globalMatch(volume))
        level = std::max(level, match.capturedView(1).toInt());
    return level;
}
}

Pactl::State Pactl::parse(const QString &output)
{
    static const QRegularExpression title(u"^(Sink|Source|Sink Input) #(\\d+)$"_s);
    State state;
    Entry *entry = nullptr;
    QString section;
    int ports = 0;

    for (const QString &line : output.split(u'\n')) {
        if (!line.startsWith(u'\t')) {
            if (const auto match = title.match(line); match.hasMatch()) {
                const QString type = match.captured(1);
                QList<Entry> &list = type == "Sink"_L1 ? state.sinks : type == "Source"_L1 ? state.sources : state.sinkInputs;
                entry = &list.emplaceBack();
                entry->index = match.captured(2);
                section.clear();
                ports = 0;
            } else if (!entry) {
                state.valid = state.valid || line.startsWith("Server Name: "_L1);
                if (line.startsWith("Default Sink: "_L1))
                    state.defaultSink = line.sliced(14);
                else if (line.startsWith("Default Source: "_L1))
                    state.defaultSource = line.sliced(16);
            }
            continue;
        }
        if (!entry)
            continue;

        if (line.startsWith("\t\t"_L1)) {
            if (section == "Properties"_L1) {
                const qsizetype equals = line.indexOf(" = \""_L1);
                if (equals > 0 && line.endsWith(u'"'))
                    entry->properties.insert(line.sliced(2, equals - 2), line.sliced(equals + 4).chopped(1));
            } else if (section == "Ports"_L1 && line.contains("(type: "_L1)) {
                const bool absent = line.contains(", not available)"_L1);
                entry->unplugged = absent && (ports == 0 || entry->unplugged);
                ++ports;
            }
            continue;
        }

        const QString text = line.sliced(1);
        // The balance goes on the line after the volume.
        const qsizetype colon = text.indexOf(u':');
        if (text.startsWith(u' ') || colon < 0)
            continue;
        section = text.first(colon);
        const QString value = text.sliced(colon + 1).trimmed();
        entry->fields.insert(section, value);
        if (section == "Volume"_L1)
            entry->level = loudest(value);
    }
    return state;
}
