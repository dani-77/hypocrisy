#pragma once

#include <QString>

// Lower case and without accents, so "aplicacoes" finds "Aplicações".
inline QString fold(const QString &text)
{
    QString result;
    for (const QChar c : text.normalized(QString::NormalizationForm_D)) {
        if (c.category() != QChar::Mark_NonSpacing)
            result += c;
    }
    return result.toLower();
}
