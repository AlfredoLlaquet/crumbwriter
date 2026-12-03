#include "genericlist.h"
#include "manuscripttext.h"
#include "prettytext.h"

#include <QHash>
#include <QTextDocument>

#include <QRegularExpression>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextFormat>
#include <algorithm>

namespace {
// This property belongs to the first character only. Native undo/redo moves
// it with the prefix, and plain-text save, copy and paste omit it.
constexpr int generatedPrefix = QTextFormat::UserProperty + 2;

struct Item {
    QString indent;
    QString opening;
    QString counter;
    QString closing;
    bool bullet = false;

    QString prefix(const QString &next) const { return indent + opening + next + closing + u' '; }
};

Item readItem(const QString &text)
{
    Item item;
    qsizetype first = 0;
    while (first < text.size() && text[first] == u' ') ++first;
    const auto space = text.indexOf(u' ', first);
    if (space < 0 || QStringView(text).mid(space + 1).trimmed().isEmpty()) return item;
    item.indent = text.left(first);
    QString token = text.mid(first, space - first);
    if (token == "-" || token == "*" || token == "(*)") {
        item.bullet = true;
    } else {
        if (token.startsWith(u'(')) {
            if (!token.endsWith(u')')) return {};
            item.opening = QStringLiteral("(");
            token.remove(0, 1);
        }
        if (token.endsWith(u'.') || token.endsWith(u')')) {
            item.closing = token.right(1);
            token.chop(1);
        }
    }
    item.counter = token;
    return item;
}

Item itemAt(const QTextBlock &block)
{
    return block.isValid() ? readItem(block.text()) : Item{};
}

QString nextDecimal(QString counter)
{
    // Increment only the final component. Text arithmetic preserves leading
    // zeros in outlines and does not impose an integer limit on manuscripts.
    bool needsDigit = true;
    qsizetype component = 0;
    for (qsizetype i = 0; i < counter.size(); ++i) {
        if (counter[i] >= u'0' && counter[i] <= u'9') {
            needsDigit = false;
        } else if (counter[i] == u'.' && !needsDigit) {
            component = i + 1;
            needsDigit = true;
        } else {
            return {};
        }
    }
    if (needsDigit) return {};
    for (qsizetype i = counter.size(); i-- > component;) {
        if (counter[i] != u'9') {
            counter[i] = QChar(counter[i].unicode() + 1);
            return counter;
        }
        counter[i] = u'0';
    }
    return counter.insert(component, u'1');
}

bool letters(const QString &code, bool lower)
{
    return !code.isEmpty() && std::all_of(code.cbegin(), code.cend(), [lower](QChar ch) {
        return lower ? ch >= u'a' && ch <= u'z' : ch >= u'A' && ch <= u'Z';
    });
}

QString nextLetters(QString code, bool lower)
{
    const QChar first = lower ? u'a' : u'A';
    const QChar last = lower ? u'z' : u'Z';
    for (qsizetype i = code.size(); i-- > 0;) {
        if (code[i] != last) {
            code[i] = QChar(code[i].unicode() + 1);
            return code;
        }
        code[i] = first;
    }
    return code.prepend(first);
}

struct RomanPart { int value; const char *digits; };
constexpr RomanPart romanParts[] = {
    {1000, "M"}, {900, "CM"}, {500, "D"}, {400, "CD"}, {100, "C"}, {90, "XC"},
    {50, "L"}, {40, "XL"}, {10, "X"}, {9, "IX"}, {5, "V"}, {4, "IV"}, {1, "I"}
};

QString romanNumber(int value, bool lower)
{
    if (value < 1 || value > 3999) return {};
    QString result;
    for (const auto &part : romanParts) {
        while (value >= part.value) {
            value -= part.value;
            result += QLatin1String(part.digits);
        }
    }
    return lower ? result.toLower() : result;
}

int romanValue(const QString &code)
{
    if (code.isEmpty() || code.size() > 15) return 0;
    const QString upper = code.toUpper();
    QStringView rest(upper);
    int value = 0;
    for (const auto &part : romanParts) {
        const QLatin1String digits(part.digits);
        while (rest.startsWith(digits)) {
            value += part.value;
            rest = rest.mid(digits.size());
        }
    }
    return rest.isEmpty() && romanNumber(value, false) == upper ? value : 0;
}
}

void GenericList::insertPrefix(QTextCursor &cursor, const QString &prefix)
{
    if (prefix.isEmpty()) return;
    const int start = cursor.position();
    ManuscriptText::insert(cursor, prefix);
    auto first = cursor;
    first.setPosition(start);
    first.setPosition(start + 1, QTextCursor::KeepAnchor);
    QTextCharFormat provenance;
    provenance.setProperty(generatedPrefix, prefix);
    first.mergeCharFormat(provenance);
}

bool GenericList::selectEmptyGeneratedPrefix(QTextCursor &cursor)
{
    if (cursor.hasSelection() || !cursor.atBlockEnd() || cursor.atBlockStart()) return false;
    QTextCursor first(cursor.block());
    first.setPosition(cursor.block().position() + PrettyText::prefixSize(PrettyText::heading(cursor.block().text())));
    first.movePosition(QTextCursor::NextCharacter);
    const QString prefix = first.charFormat().stringProperty(generatedPrefix);
    const int label = first.positionInBlock() - 1;
    if (prefix.isEmpty() || cursor.block().text().mid(label) != prefix) return false;
    cursor.setPosition(cursor.block().position() + label, QTextCursor::KeepAnchor);
    return true;
}

namespace {
QString generatedAtStart(const QTextBlock &block)
{
    QTextCursor first(block);
    first.setPosition(block.position() + PrettyText::prefixSize(PrettyText::heading(block.text())));
    first.movePosition(QTextCursor::NextCharacter);
    return first.charFormat().stringProperty(generatedPrefix);
}

}

// Bare letters are ambiguous in prose. Only accept one when confirming the
// proposed token. A punctuated pasted number is allowed to override numbering.
bool GenericList::suppliedPrefix(const QString &text, const QString &proposal)
{
    static const QRegularExpression marked(QStringLiteral(
        R"(^ *(?:[-*]|\(\*\)|\([A-Za-z0-9.]+\)|[0-9]+(?:\.[0-9]+)*[.)]|[0-9]+(?:\.[0-9]+)+|[A-Za-z]+[.)]) )"));
    return (!proposal.isEmpty() && text.startsWith(proposal)) || marked.match(text).hasMatch();
}

void GenericList::resolveTypedPrefix(QTextCursor &cursor)
{
    if (!cursor.atBlockEnd()) return;
    const auto block = cursor.block();
    const QString proposed = generatedAtStart(block);
    const auto text = block.text();
    const int label = PrettyText::prefixSize(PrettyText::heading(text));
    if (proposed.isEmpty() || !QStringView(text).mid(label).startsWith(proposed)) return;
    const QString typed = text.mid(label + proposed.size());
    if (typed.isEmpty()) return;
    const auto token = proposed.trimmed();
    if (typed == token && !token.back().isLetterOrNumber()) {
        cursor.setPosition(block.position() + label + proposed.size(), QTextCursor::KeepAnchor);
        cursor.removeSelectedText();
    } else if (suppliedPrefix(typed, proposed)) {
        QTextCursor erase(block);
        erase.setPosition(block.position() + label);
        erase.setPosition(block.position() + label + proposed.size(), QTextCursor::KeepAnchor);
        erase.removeSelectedText();
    }
}

QString GenericList::decimalLabel(QStringView text)
{
    static const QRegularExpression label(QStringLiteral(R"(^([0-9]+(?:\.[0-9]+)*)\.(?: |$))"));
    return label.match(text.toString()).captured(1);
}

QString GenericList::headingNumber(const QTextBlock& block, int style)
{
    const int rank = qMax(1, style);
    for (auto b = block.previous(); b.isValid(); b = b.previous()) {
        const QString text = b.text();
        const int level = PrettyText::heading(text);
        if (!level || qMax(1, level) > rank)
            continue;
        const QString number = decimalLabel(QStringView(text).mid(PrettyText::prefixSize(level)));
        if (number.isEmpty())
            return {};
        if (qMax(1, level) < rank)
            return number + ".1. ";
        return nextDecimal(number) + ". ";
    }
    return {};
}

namespace {
enum class Counter { None, Bullet, Decimal, Letter, Roman };
struct Listed {
    Item marker;
    Counter kind = Counter::None;
    int at = 0, parent = -1, previous = -1, start = -1, rank = 0;
    bool inherited = false;
    bool blank = false;
    QString value() const { return marker.counter; }
    QString successor() const
    {
        const auto &v = marker.counter;
        switch (kind) {
        case Counter::Decimal: return nextDecimal(v);
        case Counter::Letter: return nextLetters(v, v.front().isLower());
        case Counter::Roman: return romanNumber(romanValue(v) + 1, v.front().isLower());
        default: return {};
        }
    }
};

bool sameEnclosure(const Item &a, const Item &b)
{
    return a.indent == b.indent && a.opening == b.opening && a.closing == b.closing;
}

bool couldBeItem(const Item &item)
{
    if (item.bullet) return true;
    const auto &v = item.counter;
    if (v.isEmpty()) return false;
    if (v.front().isDigit())
        return (!item.closing.isEmpty() || v.contains(u'.')) && !nextDecimal(v).isEmpty();
    return letters(v, v.front().isLower()) && (v.size() <= 2 || romanValue(v));
}

bool bareSuccessor(const Item &item, const Item &other)
{
    if (item.counter.isEmpty() || other.counter.isEmpty() || !sameEnclosure(item, other)) return false;
    const bool lower = item.counter.front().isLower();
    if (!letters(item.counter, lower) || !letters(other.counter, lower)) return false;
    return nextLetters(item.counter, lower) == other.counter ||
           (romanValue(item.counter) && romanValue(other.counter) == romanValue(item.counter) + 1);
}

bool identifiedByNeighbors(const Item &item, const Item &previous, const Item &following)
{
    // Long alphabetic counters such as AAA are possible. Ordinary words
    // ending in a period need evidence of a sequence before becoming labels.
    return bareSuccessor(previous, item) || bareSuccessor(item, following);
}

QTextBlock nonblank(QTextBlock block, bool forward = false)
{
    while (block.isValid() && block.text().trimmed().isEmpty())
        block = forward ? block.next() : block.previous();
    return block;
}

bool inBodyRun(const QTextBlock &block)
{
    const auto item = itemAt(block);
    if (item.counter.isEmpty()) return false;
    if (couldBeItem(item) && (item.bullet || item.counter.front().isDigit() || !item.closing.isEmpty())) return true;
    return identifiedByNeighbors(item, itemAt(nonblank(block.previous())), itemAt(nonblank(block.next(), true)));
}

QTextBlock bodyRunBoundary(QTextBlock block, bool forward = false)
{
    while (true) {
        const auto next = nonblank(forward ? block.next() : block.previous(), forward);
        if (!next.isValid() || !inBodyRun(next)) return block;
        block = next;
    }
}

QVector<Listed> classify(const QStringList &lines, int editing = -1)
{
    QVector<Listed> result(lines.size());
    QVector<int> titles(6, -1), levels;
    int lastNonblank = -1;
    for (int i = 0; i < lines.size(); ++i) {
        auto &v = result[i];
        if (lines[i].trimmed().isEmpty()) { v.blank = true; continue; }
        const int precedingLine = lastNonblank;
        lastNonblank = i;
        auto followingItem = [&] {
            int k = i + 1;
            while (k < lines.size() && lines[k].trimmed().isEmpty()) ++k;
            return k < lines.size() ? readItem(lines[k]) : Item{};
        };
        const QString &line = lines[i];
        const int heading = PrettyText::heading(line);
        if (heading) {
            levels.clear();
            v.rank = qMax(1, heading);
            v.at = PrettyText::prefixSize(heading);
            v.marker.counter = GenericList::decimalLabel(QStringView(line).mid(v.at));
            if (!v.value().isEmpty()) v.kind = Counter::Decimal;
            for (int j = v.rank - 1; j > 0; --j) {
                if (titles[j] >= 0) { v.parent = titles[j]; break; }
            }
            v.previous = titles[v.rank];
            titles[v.rank] = i;
            for (int j = v.rank + 1; j < titles.size(); ++j) titles[j] = -1;
        } else {
            v.marker = readItem(line);
            // After typing an explicit replacement such as "1. ", its wording
            // follows in the next key event. Preserve membership through that
            // intermediate state on this one actively edited line.
            if (i == editing && v.marker.counter.isEmpty() && line.endsWith(u' '))
                v.marker = readItem(line + u'x');
            if (!couldBeItem(v.marker)) {
                if (v.marker.counter.isEmpty() || !identifiedByNeighbors(v.marker,
                        precedingLine >= 0 ? result[precedingLine].marker : Item{}, followingItem())) {
                    levels.clear(); continue;
                }
            }
            v.at = int(v.marker.indent.size() + v.marker.opening.size());
            const QString &label = v.marker.counter;
            const bool decimal = label.front().isDigit();
            const int depth = decimal ? int(label.count(u'.')) + 1 : 1;
            while (levels.size() <= depth) levels.append(-1);
            levels.resize(depth + 1);
            v.parent = depth > 1 ? levels[depth - 1] : -1;
            v.previous = levels[depth];
            const Listed *prev = v.previous >= 0 ? &result[v.previous] : nullptr;
            if (prev && !sameEnclosure(prev->marker, v.marker)) prev = nullptr;
            const bool lower = label.front().isLower();
            if (decimal) v.kind = Counter::Decimal;
            else if (v.marker.bullet) v.kind = Counter::Bullet;
            else if (prev && prev->successor() == label) v.kind = prev->kind;
            else if (romanValue(label)) v.kind = Counter::Roman;
            else if (letters(label, lower)) v.kind = Counter::Letter;
            if (v.marker.closing.isEmpty() && !decimal && !v.marker.bullet
                && !(prev && prev->successor() == label)) {
                // A bare I at the start of prose cannot create a list. A bare
                // predecessor can nevertheless disambiguate its successor.
                const bool preceding = precedingLine >= 0 && !result[precedingLine].rank && bareSuccessor(result[precedingLine].marker, v.marker);
                const auto following = followingItem();
                if (!preceding && !bareSuccessor(v.marker, following)) {
                    levels.clear(); v.kind = Counter::None; continue;
                }
                if (!preceding && nextLetters(label, lower) == following.counter) v.kind = Counter::Letter;
            }
            if (!prev || prev->kind != v.kind
                || ((v.kind == Counter::Letter || v.kind == Counter::Roman) && prev->value().front().isLower() != lower)
                || (v.kind == Counter::Bullet && prev->value() != label))
                v.previous = -1;
            levels[depth] = i;
        }
        v.start = i;
        if (v.parent >= 0 && result[v.parent].kind == Counter::Decimal)
            v.inherited = v.value().startsWith(result[v.parent].value() + u'.');
        if (v.previous >= 0 && (v.kind == Counter::Bullet || result[v.previous].successor() == v.value())
            && v.kind != Counter::None)
            v.start = result[v.previous].start;
    }
    return result;
}

QStringList textBetween(const QTextDocument *doc, const QTextBlock &before, const QTextBlock &after)
{
    QStringList lines;
    for (auto block = before.isValid() ? before.next() : doc->begin();
         block.isValid() && block != after; block = block.next())
        lines.append(block.text());
    return lines;
}

bool mayStartHeading(QStringView line)
{
    return !line.isEmpty() && (line.front() == u'━' || line.front() == u'—' || line.front() == u'–');
}

// The edit can affect a list when it crosses paragraphs, changes a typed
// marker, or completes a previously incomplete marker. Never inspect a
// neighboring block on an ordinary keystroke inside the item wording.
bool mayAffectLabels(const QTextCursor &c, const QString &replacement)
{
    const auto first = c.document()->findBlock(c.selectionStart());
    const auto last = c.document()->findBlock(c.selectionEnd());
    if (first != last || replacement.contains(u'\n') || replacement.contains(u'\r'))
        return true;
    const auto line = first.text();
    const int rank = PrettyText::heading(line), head = PrettyText::prefixSize(rank);
    const int left = c.selectionStart() - first.position(), right = c.selectionEnd() - first.position();
    int tokenStart = head;
    while (tokenStart < line.size() && line[tokenStart] == u' ') ++tokenStart;
    const bool incompleteHeading = !rank && mayStartHeading(line) && PrettyText::heading(line + u'x')
                                  && left <= line.size();
    const int firstToken = line.indexOf(u' ', tokenStart);
    const int potentialEnd = firstToken < 0 ? int(line.size()) : firstToken;
    if (!incompleteHeading && left > potentialEnd && (firstToken >= 0 || !rank)) {
        // Supplying a different label by hand replaces the generated prefix
        // once its space is typed. Its followers still belong to the old run.
        if (!c.atBlockEnd() || !replacement.contains(u' ')) return false;
        const QString generated = generatedAtStart(first);
        if (generated.isEmpty() || !QStringView(line).mid(head).startsWith(generated)) return false;
        const auto typed = line.mid(head + generated.size()) + replacement;
        return GenericList::suppliedPrefix(typed, generated);
    }
    const QString next = line.left(left) + replacement + line.mid(right);
    if (rank != PrettyText::heading(next)) return true;
    if (rank)
        return GenericList::decimalLabel(QStringView(line).mid(head)) != GenericList::decimalLabel(QStringView(next).mid(head));
    const auto a = readItem(line), b = readItem(next);
    if (a.counter == b.counter && sameEnclosure(a, b)) return false;
    return couldBeItem(a) || couldBeItem(b) || inBodyRun(first) ||
           identifiedByNeighbors(b, itemAt(nonblank(first.previous())), itemAt(nonblank(first.next(), true)));
}

int affectedHeadingRank(const QTextCursor &cursor, const QString &replacement, int style)
{
    int rank = style ? qMax(1, style) : 0;
    auto include = [&rank](int heading) {
        if (heading) rank = rank ? qMin(rank, qMax(1, heading)) : qMax(1, heading);
    };
    const auto first = cursor.document()->findBlock(cursor.selectionStart());
    const auto last = cursor.document()->findBlock(cursor.selectionEnd());
    for (auto block = first; block.isValid(); block = block.next()) {
        const auto line = block.text();
        include(PrettyText::heading(line));
        if (block == first && mayStartHeading(line)) include(PrettyText::heading(line + u'x'));
        if (block == last) break;
    }
    if (replacement.contains(u'—') || replacement.contains(u'━') || replacement.contains(u'–')) {
        const auto lines = replacement.split(u'\n');
        for (const auto &line : lines) include(PrettyText::heading(line));
    }
    return rank;
}

int headingRank(const QString &line)
{
    const int style = PrettyText::heading(line);
    return style ? qMax(1, style) : 0;
}

void boundHeadingScope(QTextBlock &first, QTextBlock &last, int rank)
{
    // One preceding sibling or enclosing heading supplies the starting
    // context. A following independent start or the next section closes it.
    for (auto block = first.previous(); block.isValid(); block = block.previous()) {
        first = block;
        const int level = headingRank(block.text());
        if (level && level <= rank) break;
    }
    auto lastNumber = [](const QString &line) {
        return GenericList::decimalLabel(QStringView(line).mid(PrettyText::prefixSize(PrettyText::heading(line))));
    };
    QString previous;
    for (auto block = first; block.isValid(); block = block.next()) {
        const auto line = block.text();
        if (headingRank(line) == rank) previous = lastNumber(line);
        if (block == last) break;
    }
    for (auto block = last.next(); block.isValid(); block = block.next()) {
        const auto line = block.text();
        const int level = headingRank(line);
        if (level && level < rank) break;
        if (level == rank) {
            const auto number = lastNumber(line);
            if (previous.isEmpty() || number.isEmpty() || nextDecimal(previous) != number) break;
            previous = number;
        }
        last = block;
    }
}

QString baseline(const Listed &item)
{
    const auto &label = item.marker.counter;
    if (item.kind == Counter::Bullet) return label;
    if (item.kind == Counter::Roman) return label.front().isLower() ? QStringLiteral("i") : QStringLiteral("I");
    if (item.kind == Counter::Letter) return label.front().isLower() ? QStringLiteral("a") : QStringLiteral("A");
    if (item.kind != Counter::Decimal) return {};
    const int tail = label.lastIndexOf(u'.') + 1;
    return label.left(tail) + QString(qMax(0, int(label.size()) - tail - 1), u'0') + u'1';
}
}

QString GenericList::nextPrefix(const QTextBlock &itemBlock, bool explicitRequest)
{
    const auto block = nonblank(itemBlock);
    if (!block.isValid()) return {};
    QStringList adjacent;
    const auto previous = nonblank(block.previous());
    if (previous.isValid()) adjacent << previous.text();
    const int pos = int(adjacent.size());
    adjacent << block.text();
    const auto nextBlock = nonblank(block.next(), true);
    if (nextBlock.isValid()) adjacent << nextBlock.text();
    auto item = classify(adjacent)[pos];
    if (item.rank) return {};
    if (item.kind == Counter::Bullet) return item.marker.prefix(item.value());
    if (item.kind == Counter::None && explicitRequest && !item.value().isEmpty()) {
        const auto v = item.value();
        if (romanValue(v)) item.kind = Counter::Roman;
        else if (v.size() == 1 && letters(v, v.front().isLower())) item.kind = Counter::Letter;
    }
    const auto next = item.successor();
    return next.isEmpty() ? QString() : item.marker.prefix(next);
}

GenericList::Membership GenericList::wholeDocument(QTextDocument *document)
{
    return {textBetween(document, {}, {}), {}, {}, {}, 0};
}

GenericList::Membership GenericList::beforeEdit(const QTextCursor &cursor, const QString &replacement,
                                                bool enabled, int headingStyle)
{
    if (!enabled || (!headingStyle && !mayAffectLabels(cursor, replacement))) return {};
    auto *doc = cursor.document();
    auto first = doc->findBlock(cursor.selectionStart()), last = doc->findBlock(cursor.selectionEnd());
    const int rank = affectedHeadingRank(cursor, replacement, headingStyle);
    if (rank) {
        boundHeadingScope(first, last, rank);
    } else {
        // A selected separator can connect the runs on either side. Read those
        // adjacent body items and stop immediately at the first non-list block.
        first = bodyRunBoundary(first);
        last = bodyRunBoundary(last, true);
    }
    Membership old;
    old.before = first.previous();
    old.after = last.next();
    old.edited = doc->findBlock(cursor.selectionStart());
    old.firstEdited = old.edited.blockNumber() - first.blockNumber();
    old.lines = textBetween(doc, old.before, old.after);
    return old;
}

int GenericList::prefixLength(const QTextBlock &block)
{
    const auto marker = itemAt(block);
    return inBodyRun(block) ? int(marker.prefix(marker.counter).size()) : 0;
}

QString GenericList::prefixBefore(const QTextBlock &block)
{
    const auto first = bodyRunBoundary(block);
    const auto lines = textBetween(block.document(), first.previous(), block.next());
    const auto items = classify(lines);
    const auto &item = items.last();
    if (item.kind == Counter::None) return {};
    return item.marker.prefix(item.start == items.size() - 1 ? baseline(item) : item.value());
}

int GenericList::joinedPrefixSize(const QTextBlock &left, const QTextBlock &right)
{
    if (!left.isValid() || !right.isValid() || PrettyText::heading(left.text()) || PrettyText::heading(right.text()))
        return 0;
    QStringList lines;
    if (left.previous().isValid()) lines << left.previous().text();
    const int pos = int(lines.size());
    lines << left.text() << right.text();
    if (right.next().isValid()) lines << right.next().text();
    const auto items = classify(lines);
    const auto &a = items[pos], &b = items[pos + 1];
    if (a.kind == Counter::None || a.kind != b.kind || !sameEnclosure(a.marker, b.marker)
        || (a.kind == Counter::Bullet && a.value() != b.value())
        || a.value().count(u'.') != b.value().count(u'.')
        || a.value().front().isLower() != b.value().front().isLower())
        return 0;
    return prefixLength(right);
}

namespace {
QVector<int> survivingLines(const QStringList &before, const QStringList &after,
                            const QVector<Listed> &old, const QVector<Listed> &now, int edit)
{
    QVector<int> origin(after.size(), -1);
    int left = 0, oldRight = int(before.size()) - 1, newRight = int(after.size()) - 1;
    while (left < edit && left <= oldRight && left <= newRight && before[left] == after[left]) {
        origin[left] = left;
        ++left;
    }
    // Match the untouched tail first. This distinguishes insertion immediately
    // above two identical adjacent items from an edit to the second of them.
    while (left <= oldRight && left <= newRight && before[oldRight] == after[newRight])
        origin[newRight--] = oldRight--;
    while (left <= oldRight && left <= newRight && before[left] == after[left]) {
        origin[left] = left;
        ++left;
    }
    auto wording = [](const QString &line, const Listed &v) {
        return v.kind == Counter::None ? line : line.mid(v.at + v.value().size());
    };
    QHash<QString, QList<int>> candidates;
    for (int i = left; i <= oldRight; ++i)
        candidates[wording(before[i], old[i])].append(i);
    QVector<bool> used(oldRight + 1);
    for (int i = left; i <= newRight; ++i) {
        auto &matches = candidates[wording(after[i], now[i])];
        if (!matches.isEmpty()) {
            origin[i] = matches.takeFirst();
            used[origin[i]] = true;
        }
    }
    for (int i = left; i <= qMin(oldRight, newRight); ++i) {
        if (origin[i] < 0 && !used[i] && old[i].kind != Counter::None && old[i].value() == now[i].value())
            origin[i] = i;
    }
    return origin;
}

QPair<int, int> branchLimits(const QVector<Listed> &items, int caret)
{
    if (caret < 0 || caret >= items.size()) return {0, int(items.size())};
    if (!items[caret].rank && items[caret].kind != Counter::None) {
        int begin = caret, end = caret + 1;
        while (begin > 0 && !items[begin - 1].rank && (items[begin - 1].blank || items[begin - 1].kind != Counter::None)) --begin;
        while (end < items.size() && !items[end].rank && (items[end].blank || items[end].kind != Counter::None)) ++end;
        return {begin, end};
    }
    int begin = caret;
    while (begin > 0 && !items[begin].rank) --begin;
    if (!items[begin].rank) return {caret, caret};
    int end = begin + 1;
    while (end < items.size() && (!items[end].rank || items[end].rank > items[begin].rank)) ++end;
    return {begin, end};
}
}

void GenericList::recalculate(QTextDocument *doc, const Membership &snapshot, bool headings, const QTextBlock &branch)
{
    if (snapshot.lines.isEmpty()) return;
    const auto now = textBetween(doc, snapshot.before, snapshot.after);
    if (now == snapshot.lines) return;
    const int first = snapshot.before.isValid() ? snapshot.before.blockNumber() + 1 : 0;
    const auto old = classify(snapshot.lines, snapshot.edited.isValid() ? snapshot.firstEdited : -1);
    auto items = classify(now, snapshot.edited.isValid() ? snapshot.edited.blockNumber() - first : -1);
    const auto origin = survivingLines(snapshot.lines, now, old, items, snapshot.firstEdited);
    const auto bounds = branchLimits(items, branch.isValid() ? branch.blockNumber() - first : -1);
    // Keep an old sequence's identity even when its first item is removed.
    // A replacement or paste can continue the preceding sequence at a new value.
    QVector<int> sequence(items.size(), -1);
    QVector<bool> earlierMember(old.size());
    for (int i = 0; i < items.size(); ++i) {
        auto &item = items[i];
        if (item.kind == Counter::None || item.kind == Counter::Bullet || (item.rank && !headings)) continue;
        const int from = origin[i], prev = item.previous, parent = item.parent;
        const bool sameScope = from >= 0 && old[from].kind == item.kind && old[from].rank == item.rank;
        sequence[i] = sameScope ? old[from].start : (prev >= 0 ? sequence[prev] : -1);
        const bool earlierSurvived = sameScope && old[from].start >= 0 && earlierMember[old[from].start];
        if (sameScope && old[from].start >= 0) earlierMember[old[from].start] = true;
        if (i < bounds.first || i >= bounds.second || from < 0 || old[from].kind != item.kind ||
            old[from].value() != item.value() || old[from].rank != item.rank)
            continue;
        const auto &prior = old[from];
        const bool sameSequence = prev >= 0 && sequence[prev] == prior.start;
        QString label = item.value();
        if (prior.start != from && prior.start >= 0) {
            if (sameSequence) label = items[prev].successor();
            else if (!earlierSurvived) label = old[prior.start].value();
            // An intervening ordinary paragraph creates a boundary. If the
            // earlier list still exists, preserve this side's displayed start.
        }

        if (prior.inherited && parent >= 0 && items[parent].kind == Counter::Decimal) {
            const QString parentValue = items[parent].value();
            const QString oldParent = old[prior.parent].value();
            const bool reattached = origin[parent] != prior.parent;
            if (reattached && from == prior.start && prior.value() == baseline(prior) &&
                prev >= 0 && items[prev].value().startsWith(parentValue + u'.')) {
                label = items[prev].successor();
            } else if (label.startsWith(oldParent + u'.')) {
                label = parentValue + label.mid(oldParent.size());
            }
        }
        if (label.isEmpty() || label == item.value()) continue;
        const auto block = doc->findBlockByNumber(first + i);
        QTextCursor write(block);
        write.setPosition(block.position() + item.at);
        write.setPosition(write.position() + item.value().size(), QTextCursor::KeepAnchor);
        write.insertText(label);
        item.marker.counter = label;
    }
}

bool GenericList::cutContinuesList(const QTextCursor &selection, bool headings)
{
    const auto block = selection.document()->findBlock(selection.selectionStart());
    const int style = PrettyText::heading(block.text());
    if (!selection.hasSelection() || (!headings && style) ||
        selection.selectionStart() > block.position() + PrettyText::prefixSize(style) ||
        selection.selectionEnd() < block.position() + block.length() - 1)
        return false;
    QTextBlock first = block, last = block;
    if (style) boundHeadingScope(first, last, qMax(1, style));
    else first = bodyRunBoundary(block);
    const auto lines = textBetween(block.document(), first.previous(), block.next());
    const auto items = classify(lines);
    const auto &v = items.last();
    return v.kind != Counter::None && v.kind != Counter::Bullet &&
           (v.start != items.size() - 1 || (v.inherited && v.value() == baseline(v)));
}

QString GenericList::placeCut(QString text, const QTextCursor &destination, const QString &proposal, bool headings)
{
    if (destination.hasSelection()) return text;
    const auto block = destination.block();
    const auto destText = block.text();
    if (destination.positionInBlock() > PrettyText::prefixSize(PrettyText::heading(destText)))
        return text;
    if (destText.isEmpty() && text.endsWith(u'\n')) text.chop(1);
    auto lines = text.split(u'\n');
    auto moved = classify(lines);
    if (moved.isEmpty()) return text;
    const int style = PrettyText::heading(lines.first());
    auto &first = moved.first();
    if (first.kind == Counter::None || first.kind == Counter::Bullet) return text;
    QString initial;
    if (style && headings) {
        initial = decimalLabel(headingNumber(block, style));
    } else if (!style) {
        QString target = proposal;
        if (target.isEmpty()) target = destText.isEmpty() ? nextPrefix(block.previous()) : prefixBefore(block);
        const auto dest = readItem(target + u'x');
        if (dest.counter.isEmpty() || !sameEnclosure(first.marker, dest) ||
            first.value().front().isDigit() != dest.counter.front().isDigit() ||
            first.value().front().isLower() != dest.counter.front().isLower())
            return text;
        initial = dest.counter;
    }
    if (initial.isEmpty() || initial == first.value()) return text;
    // The selection's first item continued its old siblings. Rebase that
    // sequence and its inherited children, preserving all independent starts.
    const auto original = moved;
    for (int i = 0; i < moved.size(); ++i) {
        auto &v = moved[i];
        if (v.kind == Counter::None || v.kind == Counter::Bullet || (v.rank && !headings)) continue;
        QString label = v.value();
        if (i == 0) label = initial;
        else if (v.start != i && v.previous >= 0) label = moved[v.previous].successor();
        if (v.inherited && v.parent >= 0 && label.startsWith(original[v.parent].value() + u'.'))
            label = moved[v.parent].value() + label.mid(original[v.parent].value().size());
        if (!label.isEmpty() && label != v.value()) {
            lines[i].replace(v.at, v.value().size(), label);
            v.marker.counter = label;
        }
    }
    return lines.join(u'\n');
}
