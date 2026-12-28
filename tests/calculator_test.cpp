#include <QQmlComponent>
#include <QQmlEngine>
#include <QTest>

#include <memory>

using namespace Qt::StringLiterals;

class CalculatorTest : public QObject
{
    Q_OBJECT

    QQmlEngine m_engine;
    std::unique_ptr<QObject> m_calculator;

private slots:
    void initTestCase()
    {
        QQmlComponent component(&m_engine);
        component.setData("import QtQml\nimport 'Calculator.js' as Calculator\n"
                          "QtObject { function run(text: string): string {\n"
                          "const value = Calculator.evaluate(text);\n"
                          "return value === null ? '' : Calculator.format(value, '.'); } }",
                          QUrl::fromLocalFile(QStringLiteral(QML_DIR "/Test.qml")));
        m_calculator.reset(component.create());
        QVERIFY2(m_calculator, qPrintable(component.errorString()));
    }

    void evaluate_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<QString>("result");
        const std::pair<const char *, const char *> cases[] = {
            {"2*17+3", "37"},    {"15% * 80", "12"},   {"sqrt(2)", "1.41421356237"},
            {"0.1+0.2", "0.3"},  {"1,5 x 2", "3"},     {"2+3*4", "14"},
            {"(2+3)×4", "20"},   {"10-4-3", "3"},      {"8÷2/2", "2"},
            {"2^3^2", "512"},    {"-2^2", "-4"},       {"2^-1", "0.5"},
            {"2*-3", "-6"},      {"√9+1", "4"},        {"2*pi", "6.28318530718"},
            {"LOG(1000)", "3"},
            // Not calculations.
            {"", ""},            {"42", ""},           {"-5", ""},
            {"e", ""},           {"pi", ""},           {"x", ""},
            {"firefox", ""},     {"7zip", ""},         {"2+", ""},
            {"(2+3", ""},        {"2 3", ""},          {"1/0", ""},
            {"sqrt", ""},        {"sqrt(-1)", ""},     {"1.234,5+1", ""},
            {"constructor", ""}, {"gtk-demo", ""},
        };
        for (const auto &[text, result] : cases)
            QTest::newRow(*text ? text : "empty") << QString::fromUtf8(text) << QString::fromUtf8(result);
    }

    void evaluate()
    {
        QFETCH(QString, text);
        QString result;
        QVERIFY(QMetaObject::invokeMethod(m_calculator.get(), "run", qReturnArg(result), text));
        QTEST(result, "result");
    }
};

QTEST_GUILESS_MAIN(CalculatorTest)
#include "calculator_test.moc"
