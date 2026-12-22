#include "desktopentry.h"

#include <QTest>

using namespace Qt::StringLiterals;

class DesktopEntryTest : public QObject
{
    Q_OBJECT

    static std::optional<DesktopEntry> parse(const QString &body, const QStringList &languages = {},
                                             const QStringList &desktops = {})
    {
        return DesktopEntry::parse(u"[Desktop Entry]\nType=Application\nName=App\n"_s + body, u"/x/app.desktop"_s,
                                   languages, desktops);
    }

private slots:
    void languages()
    {
        QCOMPARE(DesktopEntry::languages(u"pt_PT.UTF-8"_s), QStringList({u"pt_PT"_s, u"pt"_s}));
        QCOMPARE(DesktopEntry::languages(u"sr_RS.UTF-8@latin"_s),
                 QStringList({u"sr_RS@latin"_s, u"sr_RS"_s, u"sr@latin"_s, u"sr"_s}));
        QCOMPARE(DesktopEntry::languages(u"C.UTF-8"_s), QStringList());
    }

    void localizedNames()
    {
        const QString body = u"Exec=a\nComment=c\nComment[pt]=pt\nComment[pt_BR]=br\n"_s;
        QCOMPARE(parse(body, {u"pt_PT"_s, u"pt"_s})->comment, u"pt"_s);
        QCOMPARE(parse(body, {u"pt_BR"_s, u"pt"_s})->comment, u"br"_s);
        QCOMPARE(parse(body, {u"de"_s})->comment, u"c"_s);
    }

    void command_data()
    {
        QTest::addColumn<QString>("exec");
        QTest::addColumn<QStringList>("command");
        QTest::newRow("plain") << u"app --flag"_s << QStringList({u"app"_s, u"--flag"_s});
        QTest::newRow("files") << u"app %U"_s << QStringList({u"app"_s});
        QTest::newRow("inside") << u"app --url=%u end"_s << QStringList({u"app"_s, u"--url="_s, u"end"_s});
        QTest::newRow("percent") << u"app 100%%"_s << QStringList({u"app"_s, u"100%"_s});
        QTest::newRow("name") << u"app -t %c"_s << QStringList({u"app"_s, u"-t"_s, u"App"_s});
        QTest::newRow("icon") << u"app %i"_s << QStringList({u"app"_s, u"--icon"_s, u"pic"_s});
        QTest::newRow("file") << u"app %k"_s << QStringList({u"app"_s, u"/x/app.desktop"_s});
        QTest::newRow("quotes") << uR"("/opt/My App/run" "" x)"_s
                                << QStringList({u"/opt/My App/run"_s, u""_s, u"x"_s});
        // Written \\$ in the file: one level for the string, one for Exec.
        QTest::newRow("escapes") << uR"(sh -c "echo \\$HOME \\"hi\\"")"_s
                                 << QStringList({u"sh"_s, u"-c"_s, u"echo $HOME \"hi\""_s});
        QTest::newRow("space") << uR"(/opt/My\\sApp)"_s << QStringList({u"/opt/MysApp"_s});
        QTest::newRow("unclosed") << u"app \"x"_s << QStringList();
    }

    void command()
    {
        QFETCH(QString, exec);
        QFETCH(QStringList, command);
        QCOMPARE(parse(u"Icon=pic\nExec="_s + exec + u'\n')->command, command);
    }

    void visibility()
    {
        QVERIFY(!parse(u"Exec=a\n"_s)->hidden);
        QVERIFY(parse(QString())->hidden);
        QVERIFY(parse(u"Exec=a\nNoDisplay=true\n"_s)->hidden);
        QVERIFY(parse(u"Exec=a\nHidden=true\n"_s)->hidden);
        QVERIFY(parse(u"Exec=a\nOnlyShowIn=GNOME;\n"_s)->hidden);
        QVERIFY(!parse(u"Exec=a\nOnlyShowIn=GNOME;wmd77;\n"_s, {}, {u"wmd77"_s})->hidden);
        QVERIFY(parse(u"Exec=a\nNotShowIn=wmd77;\n"_s, {}, {u"wmd77"_s})->hidden);
        QVERIFY(parse(u"Exec=a\nTryExec=/no/such/program\n"_s)->hidden);
        QVERIFY(!parse(u"Exec=a\nTryExec=sh\n"_s)->hidden);
    }

    void onlyTheMainGroup()
    {
        const auto entry = parse(u"Exec=a\nKeywords=one;two\\;half;\n[Desktop Action new]\nExec=b\nName=New\n"_s);
        QCOMPARE(entry->command, QStringList({u"a"_s}));
        QCOMPARE(entry->name, u"App"_s);
        QCOMPARE(entry->keywords, QStringList({u"one"_s, u"two;half"_s}));
        QVERIFY(!DesktopEntry::parse(u"[Desktop Entry]\nType=Link\nName=x\n"_s, {}, {}, {}));
    }
};

QTEST_GUILESS_MAIN(DesktopEntryTest)
#include "desktopentry_test.moc"
