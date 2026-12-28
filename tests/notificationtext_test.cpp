#include "notificationtext.h"

#include <QTest>

using namespace Qt::StringLiterals;

class NotificationTextTest : public QObject
{
    Q_OBJECT

private slots:
    void text()
    {
        QCOMPARE(notificationText(u"<b>Olá</b>, <i>mundo</i>"_s), u"Olá, mundo"_s);
        QCOMPARE(notificationText(u"<a href=\"https://x.y/?a=1&amp;b=2\">x.y</a><br/>two\n"_s), u"x.y\ntwo"_s);
        QCOMPARE(notificationText(u"<img src=\"/a.png\" alt=\"a\"/>picture"_s), u"picture"_s);
        QCOMPARE(notificationText(u"R&amp;D &lt;b&gt; &amp;lt;"_s), u"R&D <b> &lt;"_s);
        QCOMPARE(notificationText(u"if a < b && c > d"_s), u"if a < b && c > d"_s);
        QCOMPARE(notificationText(u"<body> <bold> std::vector<int>"_s), u"<body> <bold> std::vector<int>"_s);
    }
};

QTEST_GUILESS_MAIN(NotificationTextTest)
#include "notificationtext_test.moc"
