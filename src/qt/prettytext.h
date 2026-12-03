#pragma once
#include <QList>
#include <QString>
#include <QStringView>
#include <QVector>

namespace PrettyText {
enum Emphasis { Plain = 0, Bold = 1, Italic = 2 };
inline QString prefix(int style)
{
    if (style == -1)
        return QStringLiteral("━ ");
    if (style == 1)
        return QStringLiteral("— ");
    QString result;
    if (style >= 2 && style <= 5)
        for (int i = 0; i < style; ++i)
            result += QStringLiteral("– ");
    return result;
}
inline int heading(QStringView line)
{
    if (line.size() < 2 || line[1] != u' ')
        return 0;
    if (line[0] == u'━' || line[0] == u'—')
        return line.size() > 2 && line[2].isSpace() ? 0 : line[0] == u'━' ? -1 : 1;
    if (line.front() != u'–')
        return 0;
    int n = 0;
    while (n * 2 + 1 < line.size() && line[n * 2] == u'–' && line[n * 2 + 1] == u' ')
        ++n;
    if (n < 2 || n > 5)
        return 0;
    if (n * 2 < line.size() && (line[n * 2].isSpace()
        || (line[n * 2] == u'–' && n * 2 + 1 == line.size())))
        return 0;
    return n;
}
inline int prefixSize(int style)
{
    return style == 0 ? 0 : 2 * qMax(1, style);
}
inline const QString& rule()
{
    static const QString line(25, u'⸺');
    return line;
}
inline bool isRule(QStringView line)
{
    return line.size() == rule().size() && line == rule();
}
const QString& oldDivider();
QString upgradeDividers(const QString& text, QVector<int>* oldStarts = nullptr);
int upgradedPosition(const QVector<int>& oldStarts, int position);
inline bool hasPresentation(QStringView text, bool generic)
{
    return (generic && (heading(text) || isRule(text)))
        || text.contains(u'«') || text.contains(u'‹');
}
struct Span {
    int open, close, style;
};
struct Line {
    QString words;
    QVector<int> source;
    QVector<quint8> styles;
    QList<Span> spans;
    QList<QPair<int, int>> footnotes; // Source offsets, including both guillemets.
    int headingStyle = 0;
    bool horizontal = false;
    int visibleOffset(int offset) const;
    int caretAfter(int visibleOffset) const;
    int styleAtCaret(int sourceOffset) const;
    bool insideFootnote(int sourceOffset) const;
    QString restyled(QStringView original, const QVector<quint8>& desired) const;
    QString replace(QStringView original, int start, int end, const QString& text, int style) const;
};
Line analyze(QStringView text, bool generic = true);
QString marked(QStringView words, const QVector<quint8>& styles);
}
