#include "prettytext.h"
#include <algorithm>

const QString& PrettyText::oldDivider()
{
    static const QString line(40, u'⸺');
    return line;
}

QString PrettyText::upgradeDividers(const QString& text, QVector<int>* oldStarts)
{
    if (oldStarts) oldStarts->clear();
    QString converted;
    qsizetype copied = 0;
    for (auto at = text.indexOf(oldDivider()); at >= 0; at = text.indexOf(oldDivider(), at + oldDivider().size())) {
        const auto end = at + oldDivider().size();
        if ((at && text[at - 1] != u'\n') || (end < text.size() && text[end] != u'\n')) continue;
        if (oldStarts) oldStarts->append(int(at));
        converted += QStringView(text).mid(copied, at - copied);
        converted += rule();
        copied = end;
    }
    if (!copied) return text;
    converted += QStringView(text).mid(copied);
    return converted;
}

int PrettyText::upgradedPosition(const QVector<int>& oldStarts, int position)
{
    const auto next = std::lower_bound(oldStarts.cbegin(), oldStarts.cend(), position);
    if (next == oldStarts.cbegin()) return position;
    const int last = *(next - 1);
    const int removed = int(oldDivider().size() - rule().size());
    return position - int(next - oldStarts.cbegin() - 1) * removed
        - qBound(0, position - last - int(rule().size()), removed);
}

int PrettyText::Line::visibleOffset(int offset) const
{
    return int(std::lower_bound(source.begin(), source.end(), offset) - source.begin());
}

int PrettyText::Line::caretAfter(int visible) const
{
    return visible > 0 && !source.isEmpty() ? source[qMin(visible, int(source.size())) - 1] + 1
                                           : source.value(0, prefixSize(headingStyle));
}

int PrettyText::Line::styleAtCaret(int offset) const
{
    int result = Plain;
    for (const auto& span : spans)
        if (span.open < offset && offset <= span.close)
            result |= span.style;
    return result;
}

bool PrettyText::Line::insideFootnote(int offset) const
{
    for (const auto& note : footnotes)
        if (offset >= note.first && offset <= note.second)
            return true;
    return false;
}

QString PrettyText::Line::restyled(QStringView original, const QVector<quint8>& desired) const
{
    int first = 0, last = int(styles.size()) - 1;
    while (first <= last && desired[first] == styles[first])
        ++first;
    if (first > last)
        return original.toString();
    while (desired[last] == styles[last])
        --last;
    int start = source[first], end = source[last] + 1;
    // Rewrite the affected enclosing pairs, leaving independent pairs (even
    // the author's choice of nesting order) byte-for-byte unchanged.
    for (const auto& span : spans) {
        if (span.open < end && span.close >= start) {
            start = qMin(start, span.open);
            end = qMax(end, span.close + 1);
        }
    }
    first = visibleOffset(start);
    const int count = visibleOffset(end) - first;
    return original.left(start).toString() + marked(QStringView(words).mid(first, count), desired.mid(first, count))
        + original.mid(end).toString();
}

QString PrettyText::Line::replace(QStringView original, int start, int end, const QString& text, int style) const
{
    const int prefix = prefixSize(headingStyle);
    start = qMax(start, prefix);
    end = qMax(end, start);
    const int first = visibleOffset(start), last = visibleOffset(end);
    if (text.isEmpty() && first == 0 && last == words.size())
        return original.left(prefix).toString();
    int lo = start, hi = end;
    for (const auto& span : spans) {
        if (span.open < hi && span.close >= lo) {
            lo = qMin(lo, span.open);
            hi = qMax(hi, span.close + 1);
        }
    }
    const int from = visibleOffset(lo), to = visibleOffset(hi);
    QString passage = words.mid(from, first - from) + text + words.mid(last, to - last);
    auto attributes = styles.mid(from, first - from);
    attributes += QVector<quint8>(text.size(), quint8(style));
    attributes += styles.mid(last, to - last);
    return original.left(lo).toString() + marked(passage, attributes) + original.mid(hi).toString();
}

PrettyText::Line PrettyText::analyze(QStringView text, bool generic)
{
    Line out;
    out.horizontal = generic && isRule(text);
    if (out.horizontal)
        return out;
    out.headingStyle = generic ? heading(text) : 0;
    const int first = prefixSize(out.headingStyle);
    struct Open {
        int pos, style;
    };
    QList<Open> stack;
    QVector<bool> hidden(text.size(), false);
    QVector<int> bold(text.size() + 1), italic(text.size() + 1);
    for (int i = first; i < text.size(); ++i) {
        QChar ch = text[i];
        if (ch == u'‹' && text.mid(i, 2) == u"‹{") {
            const auto end = text.indexOf(u"}›", i + 2);
            if (end >= 0) {
                out.footnotes.append({i, int(end) + 1});
                i = int(end) + 1;
                continue;
            }
        }
        if (ch == u'«' || ch == u'‹') {
            stack.append({ i, ch == u'«' ? Bold : Italic });
            continue;
        }
        if (ch != u'»' && ch != u'›')
            continue;
        const int kind = ch == u'»' ? Bold : Italic;
        if (stack.isEmpty())
            continue;
        if (stack.last().style != kind) {
            if (std::any_of(stack.cbegin(), stack.cend(), [kind](Open op) { return op.style == kind; }))
                stack.clear();
            continue;
        }
        const auto open = stack.takeLast();
        if (i == open.pos + 1)
            continue;
        out.spans.append({ open.pos, i, kind });
        hidden[open.pos] = hidden[i] = true;
        auto& changes = kind == Bold ? bold : italic;
        ++changes[open.pos + 1];
        --changes[i];
    }
    int b = 0, it = 0;
    out.words.reserve(text.size() - first);
    for (int i = first; i < text.size(); ++i) {
        b += bold[i];
        it += italic[i];
        if (hidden[i])
            continue;
        out.words += text[i];
        out.source.append(i);
        out.styles.append((b ? Bold : 0) | (it ? Italic : 0));
    }
    return out;
}

QString PrettyText::marked(QStringView words, const QVector<quint8>& styles)
{
    QString result;
    QList<int> active;
    for (int i = 0; i <= words.size(); ++i) {
        const int desired = i < styles.size() ? styles[i] : 0;
        int keep = 0;
        while (keep < active.size() && (desired & active[keep]))
            ++keep;
        while (active.size() > keep)
            result += active.takeLast() == Bold ? u'»' : u'›';
        for (int bit : { int(Bold), int(Italic) }) {
            if ((desired & bit) && !active.contains(bit)) {
                result += bit == Bold ? u'«' : u'‹';
                active.append(bit);
            }
        }
        if (i < words.size())
            result += words[i];
    }
    return result;
}
