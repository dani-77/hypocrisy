#include "settings.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

class SettingsTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_directory;
    QString path() const { return m_directory.filePath(u"shell/hypocrisy.conf"_s); }
    void write(const QByteArray &text) const
    {
        QFile file(path());
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(text);
    }
    QByteArray read() const
    {
        QFile file(path());
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }

private slots:
    void initTestCase()
    {
        for (const char *name : {"HYPOCRISY_NOTIFICATIONS", "HYPOCRISY_ICON_THEME", "HYPOCRISY_WEATHER_LOCATION",
                                 "HYPOCRISY_MUSIC_DIR", "HYPOCRISY_WALLPAPER_DIR", "TERMINAL"})
            qunsetenv(name);
    }
    void init() { QFile::remove(path()); }

    void onlySavesChanges()
    {
        {
            Settings settings(path(), nullptr);
            QCOMPARE(settings.value(u"bar/weather"_s), QVariant(true));
            QVERIFY(settings.modified().isEmpty());
            settings.set(u"bar/weather"_s, false);
            settings.set(u"notifications/seconds"_s, 8.0);
            settings.set(u"weather/location"_s, u" Póvoa de Varzim, PT "_s);
            settings.set(u"bar/cpu"_s, true);
            QCOMPARE(settings.modified(), QStringList({u"bar/weather"_s, u"notifications/seconds"_s, u"weather/location"_s}));
        }
        QVERIFY(!read().contains("cpu"));
        Settings settings(path(), nullptr);
        QCOMPARE(settings.value(u"bar/weather"_s), QVariant(false));
        QCOMPARE(settings.value(u"notifications/seconds"_s), QVariant(8));
        QCOMPARE(settings.value(u"weather/location"_s).toString(), u"Póvoa de Varzim, PT"_s);
        settings.reset(u"bar/weather"_s);
        QCOMPARE(settings.value(u"bar/weather"_s), QVariant(true));
        QTRY_VERIFY(!read().contains("[bar]"));
    }

    void ignoresWhatIsNotValid()
    {
        Settings settings(path(), nullptr);
        settings.set(u"bar/clock"_s, u"13"_s);
        settings.set(u"notifications/banners"_s, 99);
        settings.set(u"notifications/banners"_s, u"many"_s);
        settings.set(u"nothing"_s, 1);
        QVERIFY(settings.modified().isEmpty());
        QVERIFY(!settings.values().contains(u"nothing"_s));
    }

    void followsTheFile()
    {
        Settings settings(path(), nullptr);
        QSignalSpy changes(&settings, &Settings::changed);
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"battery/low is not valid"_s));
        write("[bar]\nclock=12\nmine=kept\n\n[battery]\nlow=lots\n\n[weather]\nlocation=Lisboa, PT\n");
        QTRY_COMPARE(settings.value(u"bar/clock"_s).toString(), u"12"_s);
        QCOMPARE(settings.value(u"battery/low"_s), QVariant(10));
        QCOMPARE(settings.value(u"weather/location"_s).toString(), u"Lisboa, PT"_s);
        QCOMPARE(settings.time(QDateTime(QDate(2026, 1, 1), QTime(15, 4))), u"3:04 PM"_s);
        settings.set(u"bar/clock"_s, u"24"_s);
        QTRY_VERIFY(read().contains("clock=24"));
        QVERIFY(read().contains("mine=kept"));
    }

    void environmentWins()
    {
        qputenv("HYPOCRISY_NOTIFICATIONS", "0");
        qputenv("HYPOCRISY_MUSIC_DIR", "/music");
        write("[folders]\nmusic=/other\n");
        Settings settings(path(), nullptr);
        QCOMPARE(settings.value(u"notifications/enabled"_s), QVariant(false));
        QCOMPARE(settings.folder(u"folders/music"_s), u"/music"_s);
        QCOMPARE(settings.locked().value(u"folders/music"_s).toString(), u"HYPOCRISY_MUSIC_DIR"_s);
        settings.set(u"folders/music"_s, u"/third"_s);
        QCOMPARE(settings.folder(u"folders/music"_s), u"/music"_s);
        qunsetenv("HYPOCRISY_NOTIFICATIONS");
        qunsetenv("HYPOCRISY_MUSIC_DIR");
    }
};

QTEST_GUILESS_MAIN(SettingsTest)
#include "settings_test.moc"
