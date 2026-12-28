#include "mixer.h"

#include "pactlparser.h"
#include "pulse.h"

#include <QStandardPaths>

#include <algorithm>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace {
const char *const Nouns[] = {"sink", "source", "sink-input"};

QVariantList readDevices(const QList<Pactl::Entry> &devices, const QString &defaultName)
{
    QVariantList list;
    for (const Pactl::Entry &device : devices) {
        const QString id = device.fields.value(u"Name"_s);
        const bool isDefault = id == defaultName;
        // A monitor records what an output plays. An HDMI output can be there
        // without a screen.
        if (id.isEmpty() || device.properties.value(u"device.class"_s) == "monitor"_L1 || id.endsWith(".monitor"_L1)
            || (device.unplugged && !isDefault))
            continue;
        const QString name = device.fields.value(u"Description"_s);
        list << QVariantMap{{u"id"_s, id}, {u"name"_s, name.isEmpty() ? id : name}, {u"level"_s, device.level},
                            {u"muted"_s, device.fields.value(u"Mute"_s) == "yes"_L1}, {u"isDefault"_s, isDefault}};
    }
    return list;
}

QVariantList readStreams(const QList<Pactl::Entry> &streams)
{
    QVariantList list;
    for (const Pactl::Entry &stream : streams) {
        const QString media = stream.properties.value(u"media.name"_s).simplified();
        QString name = stream.properties.value(u"application.name"_s).simplified();
        if (name.isEmpty())
            name = media.isEmpty() ? u"Unknown program"_s : media;
        list << QVariantMap{{u"id"_s, stream.index}, {u"name"_s, name},
                            {u"detail"_s, media == name ? QString() : media}, {u"level"_s, stream.level},
                            {u"muted"_s, stream.fields.value(u"Mute"_s) == "yes"_L1}};
    }
    return list;
}
}

bool Mixer::supported()
{
#ifdef __FreeBSD__
    return false;
#else
    return true;
#endif
}

Mixer::Mixer(QObject *parent) : QObject(parent)
{
    Pulse::prepareEvents(m_events);
    Pulse::prepare(m_reader);
    Pulse::prepare(m_writer);

    m_refresh.setSingleShot(true);
    m_refresh.setInterval(80ms);
    connect(&m_refresh, &QTimer::timeout, this, &Mixer::read);
    m_retry.setSingleShot(true);
    m_retry.setInterval(2s);
    connect(&m_retry, &QTimer::timeout, this, &Mixer::subscribe);

    connect(&m_events, &QProcess::started, &m_refresh, qOverload<>(&QTimer::start));
    connect(&m_events, &QProcess::readyReadStandardOutput, this, [this] {
        while (m_events.canReadLine()) {
            const QByteArray line = m_events.readLine();
            // Reading makes events too, about clients.
            if (line.contains(" on sink") || line.contains(" on source #") || line.contains(" on server ")
                || line.contains(" on card "))
                m_refresh.start();
        }
    });
    connect(&m_events, &QProcess::finished, this, [this] {
        if (!m_active)
            return;
        clear();
        m_retry.start();
    });

    connect(&m_reader, &QProcess::finished, this, [this](int code) {
        const QByteArray output = m_reader.readAllStandardOutput();
        if (!m_active)
            return;
        // Older than the change being made: the writer reads again.
        if (m_writer.state() != QProcess::NotRunning || !m_pending.isEmpty())
            return;
        if (code == 0)
            parse(output);
        else
            clear();
    });

    m_writer.setStandardOutputFile(QProcess::nullDevice());
    connect(&m_writer, &QProcess::finished, this, [this] {
        if (m_active)
            m_refresh.start();
        QMetaObject::invokeMethod(this, &Mixer::write, Qt::QueuedConnection);
    });
}

Mixer::~Mixer()
{
    for (QProcess *process : {&m_events, &m_reader, &m_writer}) {
        process->disconnect(this);
        process->terminate();
        process->waitForFinished(500);
    }
}

void Mixer::setActive(bool active)
{
    if (active == m_active || (active && !supported()))
        return;
    m_active = active;
    if (active) {
        subscribe();
    } else {
        m_retry.stop();
        m_refresh.stop();
        m_events.terminate();
    }
    emit activeChanged();
}

void Mixer::subscribe()
{
    if (!m_active)
        return;
    // Opened again before the last one ended.
    if (m_events.state() != QProcess::NotRunning || !Pulse::serverListening()
        || QStandardPaths::findExecutable(u"pactl"_s).isEmpty()) {
        m_retry.start(m_events.state() != QProcess::NotRunning ? 50ms : 2s);
        return;
    }
    m_events.start(u"pactl"_s, {u"subscribe"_s});
}

void Mixer::read()
{
    if (m_reader.state() != QProcess::NotRunning) {
        m_refresh.start();
        return;
    }
    m_reader.start(u"sh"_s, {u"-c"_s, u"pactl info && pactl list sinks && pactl list sources && pactl list sink-inputs"_s});
}

void Mixer::parse(const QByteArray &output)
{
    const Pactl::State state = Pactl::parse(QString::fromUtf8(output));
    if (!state.valid) {
        clear();
        return;
    }
    m_available = true;
    m_lists[Output] = readDevices(state.sinks, state.defaultSink);
    m_lists[Input] = readDevices(state.sources, state.defaultSource);
    m_lists[Stream] = readStreams(state.sinkInputs);
    emit changed();
}

void Mixer::clear()
{
    m_available = false;
    for (QVariantList &list : m_lists)
        list.clear();
    emit changed();
}

QVariantMap Mixer::change(Kind kind, const QString &id, const QVariantMap &values)
{
    for (QVariant &item : m_lists[kind]) {
        const QVariantMap old = item.toMap();
        if (old.value(u"id"_s) != id)
            continue;
        QVariantMap entry = old;
        entry.insert(values);
        item = entry;
        emit changed();
        return old;
    }
    return {};
}

void Mixer::setLevel(Kind kind, const QString &id, int level)
{
    level = std::clamp(level, 0, 100);
    const QVariantMap old = change(kind, id, {{u"level"_s, level}, {u"muted"_s, false}});
    if (old.isEmpty())
        return;
    const QLatin1StringView noun(Nouns[kind]);
    if (old.value(u"muted"_s).toBool())
        send({"set-"_L1 + noun + "-mute"_L1, id, u"0"_s});
    if (old.value(u"level"_s).toInt() != level)
        send({"set-"_L1 + noun + "-volume"_L1, id, QString::number(level) + u'%'});
}

void Mixer::setMuted(Kind kind, const QString &id, bool muted)
{
    if (!change(kind, id, {{u"muted"_s, muted}}).isEmpty())
        send({"set-"_L1 + QLatin1StringView(Nouns[kind]) + "-mute"_L1, id, muted ? u"1"_s : u"0"_s});
}

void Mixer::setDefault(Kind kind, const QString &id)
{
    if (kind != Stream)
        send({"set-default-"_L1 + QLatin1StringView(Nouns[kind]), id});
}

void Mixer::send(const QStringList &command)
{
    m_pending.removeIf([&](const QStringList &other) { return other[0] == command[0] && other[1] == command[1]; });
    m_pending << command;
    write();
}

// One at a time: two pactl running together could finish in any order.
void Mixer::write()
{
    if (m_writer.state() == QProcess::NotRunning && !m_pending.isEmpty())
        m_writer.start(u"pactl"_s, m_pending.takeFirst());
}
