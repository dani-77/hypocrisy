#pragma once

#include <QRegularExpression>
#include <QString>

// The text of a notification without markup. The shell does not announce
// body-markup, but many programs send it anyway. Other tags stay: "a <b" can be
// just text.
inline QString notificationText(QString text)
{
    using namespace Qt::StringLiterals;
    static const QRegularExpression breaks(u"<br\\s*/?>"_s, QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression tags(u"</?(?:b|i|u|a|img|p|span)(?:\\s[^<>]*)?/?>"_s,
                                         QRegularExpression::CaseInsensitiveOption);
    text.replace(breaks, u"\n"_s);
    text.remove(tags);
    // &amp; goes last, so that "&amp;lt;" is "&lt;".
    const std::pair<QLatin1StringView, QLatin1StringView> entities[] = {
        {"&lt;"_L1, "<"_L1},   {"&gt;"_L1, ">"_L1},  {"&quot;"_L1, "\""_L1},
        {"&apos;"_L1, "'"_L1}, {"&#39;"_L1, "'"_L1}, {"&#x27;"_L1, "'"_L1},
        {"&nbsp;"_L1, " "_L1}, {"&amp;"_L1, "&"_L1},
    };
    for (const auto &[entity, character] : entities)
        text.replace(entity, character);
    return text.trimmed();
}
