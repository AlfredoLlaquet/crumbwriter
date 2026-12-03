#include "documentformats.h"
#include "prettytable.h"
#include "prettytext.h"
#include "crumb.h"
#include <QMap>
#include <QRegularExpression>
#include <glib.h>

namespace DocumentFormats {
int displayColumns(QStringView text, int startColumn)
{
    int column = startColumn;
    for (qsizetype i = 0; i < text.size(); ++i) {
        char32_t ch = text[i].unicode();
        if (text[i].isHighSurrogate() && i + 1 < text.size() && text[i + 1].isLowSurrogate()) {
            ch = QChar::surrogateToUcs4(text[i], text[i + 1]);
            ++i;
        }
        if (ch == '\t')
            column += 8 - column % 8;
        else if (!g_unichar_iszerowidth(ch))
            column += g_unichar_iswide(ch) ? 2 : 1;
    }
    return column - startColumn;
}

namespace {
bool divider(QStringView line)
{
    const auto trimmed = line.trimmed();
    return trimmed.size() >= 3 && std::all_of(trimmed.begin(), trimmed.end(), [](QChar c) {
        return QStringView(u"=━-—_–~*•⸺").contains(c) || c == u' ' || c == u'\t';
    });
}

int underlinedStyle(QStringView title, QStringView marks)
{
    if (marks.size() < 3 || !std::all_of(marks.begin(), marks.end(), [&](QChar c) { return c == marks.front(); }))
        return 0;
    int style;
    switch (marks.front().unicode()) {
    case u'=': case u'━': style = -1; break;
    case u'-': case u'—': style = 1; break;
    case u'_': case u'–': style = 2; break;
    case u'~': style = 3; break;
    default: return 0;
    }
    const int width = displayColumns(title.trimmed());
    return qAbs(displayColumns(marks) - width) <= qMax(2, width / 4) ? style : 0;
}

bool record(QStringView line)
{
    if (!line.contains(u':'))
        return false;
    CwCrumb crumb {};
    cw_crumb_parse(line.toUtf8().constData(), true, &crumb);
    const bool yes = crumb.valid || crumb.record_start > 0;
    cw_crumb_clear(&crumb);
    return yes;
}

bool structural(QStringView line)
{
    static const QRegularExpression list(QStringLiteral(R"(^[ \t]*(?:[-*•]|\(\*\)|\(?[0-9]+(?:\.[0-9]+)*[.)])(?:[ \t]|$))"));
    return PrettyText::heading(line) || PrettyText::isRule(line) || record(line)
        || list.match(line.toString()).hasMatch();
}

struct LineKind {
    bool prose;
    int titleStyle = 0;
    bool preserveWithDivider = false;
};

// Decide all paragraph boundaries before either measuring lines or joining them.
// An ambiguous printed divider keeps both original lines, even in fixed mode.
QVector<LineKind> classify(const QStringList& lines)
{
    QVector<LineKind> kinds;
    kinds.reserve(lines.size());
    for (int i = 0; i < lines.size(); ++i) {
        const auto &line = lines[i];
        if (PrettyTable::isOpening(line)) {
            if (const auto grid = PrettyTable::parse(lines, i)) {
                kinds.append(QVector<LineKind>(grid->layout.lines.size(), LineKind{false}));
                i += int(grid->layout.lines.size()) - 1;
                continue;
            }
        }
        kinds.append(LineKind{!line.trimmed().isEmpty() && !structural(line) && !divider(line)});
    }
    for (int i = 0; i + 1 < lines.size(); ++i) {
        if (kinds[i].prose && !PrettyText::isRule(lines[i + 1]) && divider(lines[i + 1])) {
            kinds[i].titleStyle = underlinedStyle(lines[i], lines[i + 1]);
            kinds[i].prose = !kinds[i].titleStyle;
            kinds[i].preserveWithDivider = !kinds[i].titleStyle;
        }
    }
    return kinds;
}
}

QString importText(QString text, bool fixed)
{
    text.replace("\r\n", "\n").replace(u'\r', u'\n');
    const auto lines = PrettyText::upgradeDividers(text).split(u'\n');
    const auto kinds = classify(lines);
    QStringList output;
    bool previousProse = false;
    for (int i = 0; i < lines.size(); ++i) {
        const auto& line = lines[i];
        if (kinds[i].titleStyle) {
            output << PrettyText::prefix(kinds[i].titleStyle) + line.trimmed();
            ++i;
            previousProse = false;
        } else {
            const bool joinable = kinds[i].prose && !kinds[i].preserveWithDivider;
            if (fixed && previousProse && joinable) {
                auto& paragraph = output.last();
                while (paragraph.endsWith(u' ') || paragraph.endsWith(u'\t'))
                    paragraph.chop(1);
                int start = 0;
                while (start < line.size() && (line[start] == u' ' || line[start] == u'\t'))
                    ++start;
                paragraph += u' ';
                paragraph += QStringView(line).mid(start);
            } else {
                output << line;
            }
            previousProse = joinable;
        }
    }
    return output.join(u'\n');
}

int wrapWidth(const QString& text)
{
    const auto lines = PrettyText::upgradeDividers(text).split(u'\n');
    const auto kinds = classify(lines);
    struct Vote { int supported = 0; int continuations = 0; };
    QMap<int, Vote> changes;
    int eligible = 0;
    for (int i = 0; i < lines.size(); ++i) {
        if (!kinds[i].prose)
            continue;
        ++eligible;
        const QStringView line(lines[i]);
        const int width = displayColumns(line);
        if (!width)
            continue;
        int last = width;
        bool continuation = false;
        if (i + 1 < lines.size() && kinds[i + 1].prose) {
            const auto next = QStringView(lines[i + 1]).trimmed();
            int word = 0;
            while (word < next.size() && !next[word].isSpace())
                ++word;
            last += displayColumns(next.left(word));
            const auto here = line.trimmed();
            const bool sentenceEnd = QStringView(u".!?…").contains(here.back()) && next.front().isUpper();
            // Short labels under a heading can share a width without being wrapped prose.
            continuation = line.back().isSpace() || (width >= 16 && here.contains(u' ')
                && (width >= 40 || (!sentenceEnd && next.contains(u' '))));
        }
        ++changes[width].supported;
        --changes[last + 1].supported;
        if (continuation) {
            ++changes[width].continuations;
            --changes[last + 1].continuations;
        }
    }
    int best = 0, highest = 0;
    Vote votes;
    for (auto it = changes.cbegin(); it != changes.cend(); ++it) {
        votes.supported += it->supported;
        votes.continuations += it->continuations;
        if (votes.continuations >= 2 && votes.supported > eligible / 2 && votes.supported > highest) {
            highest = votes.supported;
            best = it.key();
        }
    }
    return best;
}
}
