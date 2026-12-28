#include "pactlparser.h"

#include <QTest>

using namespace Qt::StringLiterals;

class PactlParserTest : public QObject
{
    Q_OBJECT

private slots:
    void everything()
    {
        const Pactl::State state = Pactl::parse(uR"(Server String: /run/user/1000/pulse/native
Server Name: pulseaudio
Default Sink: speakers
Default Source: mic
Cookie: 5d05:38a9

Sink #0
	State: SUSPENDED
	Name: speakers
	Description: Áudio interno: Estéreo
	Mute: no
	Volume: front-left: 45875 /  70% / -9.29 dB,   front-right: 52429 /  80% / -5.81 dB
	        balance 0.12
	Base Volume: 65536 / 100% / 0.00 dB
	Properties:
		device.class = "sound"
		device.string = "a = "b""
	Ports:
		out-speaker: Speakers (type: Speaker, priority: 10000, availability unknown)
		out-headphones: Headphones (type: Headphones, priority: 9900, not available)
	Active Port: out-speaker
	Formats:
		pcm

Sink #1
	Name: hdmi
	Mute: yes
	Volume: mono: 98304 / 150% / 10.57 dB
	Ports:
		hdmi-0: HDMI (type: HDMI, priority: 5900, availability group: Legacy 1, not available)
		hdmi-1: HDMI 2 (type: HDMI, priority: 5800, not available)

Source #4
	Name: mic
	Properties:
		device.class = "monitor"

Sink Input #12
	Mute: no
	Volume: mono: 32768 /  50% / -18.06 dB
	Properties:
		media.name = "Um vídeo"
		application.name = "Firefox"
)"_s);
        QVERIFY(state.valid);
        QCOMPARE(state.defaultSink, u"speakers"_s);
        QCOMPARE(state.defaultSource, u"mic"_s);
        QCOMPARE(state.sinks.size(), 2);
        const Pactl::Entry &speakers = state.sinks[0];
        QCOMPARE(speakers.fields[u"Name"_s], u"speakers"_s);
        QCOMPARE(speakers.fields[u"Description"_s], u"Áudio interno: Estéreo"_s);
        QCOMPARE(speakers.fields[u"Mute"_s], u"no"_s);
        QCOMPARE(speakers.level, 80);
        QCOMPARE(speakers.properties[u"device.string"_s], u"a = \"b\""_s);
        QVERIFY(!speakers.unplugged);
        QCOMPARE(state.sinks[1].level, 150);
        QVERIFY(state.sinks[1].unplugged);
        QCOMPARE(state.sources.size(), 1);
        QCOMPARE(state.sources[0].properties[u"device.class"_s], u"monitor"_s);
        QVERIFY(!state.sources[0].unplugged);
        QCOMPARE(state.sinkInputs.size(), 1);
        QCOMPARE(state.sinkInputs[0].index, u"12"_s);
        QCOMPARE(state.sinkInputs[0].level, 50);
        QCOMPARE(state.sinkInputs[0].properties[u"media.name"_s], u"Um vídeo"_s);
    }

    void nothing()
    {
        QVERIFY(!Pactl::parse({}).valid);
        QVERIFY(!Pactl::parse(u"Connection failure: Connection refused\n"_s).valid);
    }
};

QTEST_GUILESS_MAIN(PactlParserTest)
#include "pactlparser_test.moc"
