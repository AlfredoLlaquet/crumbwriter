#include "manuscripttext.h"
#include "prettytext.h"
#include <algorithm>

#include <QtGui/QTextBlock>
#include <QtGui/QTextCursor>
#include <QtGui/QTextDocument>
#include <QtGui/QTextFormat>

namespace {
constexpr int originalCodeUnit = QTextFormat::UserProperty + 1;
constexpr auto hasLiterals = "crumbwriterLiteralCharacters";

bool reserved(QChar ch)
{
    return ch == QChar::ParagraphSeparator || ch == QChar(0xfdd0) || ch == QChar(0xfdd1);
}

qsizetype nextReserved(const QString &text, qsizetype from = 0)
{
    for (qsizetype i = from; i < text.size(); ++i)
        if (reserved(text.at(i)))
            return i;
    return text.size();
}

QString restore(const QTextDocument *doc, int start, QString text)
{
    if (!doc->property(hasLiterals).toBool())
        return text;
    // A cursor at the end of an encoded character sees that character's own
    // format. Native Qt undo and range edits track these formats automatically.
    QTextCursor cursor(doc->begin());
    for (qsizetype i = 0; i < text.size(); ++i) {
        if (text.at(i) != QChar::LineSeparator && text.at(i) != QChar::ReplacementCharacter)
            continue;
        cursor.setPosition(start + int(i) + 1);
        const auto original = cursor.charFormat().intProperty(originalCodeUnit);
        if (original)
            text[i] = QChar(static_cast<ushort>(original));
    }
    return text;
}
}

void ManuscriptText::load(QTextDocument *doc, const QString &text)
{
    doc->setProperty(hasLiterals, false);
    if (nextReserved(text) == text.size()) {
        doc->setPlainText(text);
        return;
    }
    const bool undo = doc->isUndoRedoEnabled();
    doc->setUndoRedoEnabled(false);
    doc->clear();
    QTextCursor cursor(doc);
    cursor.beginEditBlock();
    insert(cursor, text);
    cursor.endEditBlock();
    doc->setUndoRedoEnabled(undo);
}

void ManuscriptText::insert(QTextCursor &cursor, const QString &text)
{
    QTextDocument *doc = cursor.document();
    const qsizetype first = nextReserved(text);
    if (first == text.size() && !doc->property(hasLiterals).toBool()) {
        cursor.insertText(text);
        return;
    }
    QTextCharFormat normal = cursor.charFormat();
    normal.clearProperty(originalCodeUnit);
    if (first == text.size()) {
        cursor.insertText(text, normal);
        return;
    }
    doc->setProperty(hasLiterals, true);
    qsizetype pos = 0;
    for (qsizetype i = first; i < text.size(); i = nextReserved(text, pos)) {
        if (i > pos)
            cursor.insertText(text.mid(pos, i-pos), normal);
        QTextCharFormat literal = normal;
        const auto value = text.at(i);
        literal.setProperty(originalCodeUnit, int(value.unicode()));
        const QChar visible = value == QChar::ParagraphSeparator
                ? QChar::LineSeparator : QChar::ReplacementCharacter;
        cursor.insertText(QString(visible), literal);
        pos = i + 1;
    }
    if (pos < text.size())
        cursor.insertText(text.mid(pos), normal);
}

QString ManuscriptText::documentText(const QTextDocument *doc)
{
    // Qt's toPlainText() also replaces NBSP. Convert only physical line ends.
    QString text = doc->toRawText();
    text.replace(QChar::ParagraphSeparator, u'\n');
    return restore(doc, 0, text);
}

void ManuscriptText::updateBlock(const QTextBlock& block, const QString& original, const QString& replacement)
{
    if (original == replacement)
        return;
    const int common = int(qMin(original.size(), replacement.size()));
    int prefix = 0, suffix = 0;
    while (prefix < common && original[prefix] == replacement[prefix])
        ++prefix;
    while (suffix < common - prefix && original[original.size() - 1 - suffix] == replacement[replacement.size() - 1 - suffix])
        ++suffix;
    QTextCursor edit(block);
    edit.setPosition(block.position() + prefix);
    edit.setPosition(block.position() + int(original.size()) - suffix, QTextCursor::KeepAnchor);
    insert(edit, replacement.mid(prefix, replacement.size() - prefix - suffix));
}

QString ManuscriptText::blockText(const QTextBlock &block)
{
    if (!block.isValid())
        return {};
    return restore(block.document(), block.position(), block.text());
}

QString ManuscriptText::selectedText(const QTextCursor &cursor)
{
    const auto *doc = cursor.document();
    const auto first = doc->findBlock(cursor.selectionStart());
    const auto last = doc->findBlock(cursor.selectionEnd());
    QString result;
    const bool raw = doc->property("prettyRaw").toBool();
    const bool generic = !doc->property("crumbMode").toBool();
    for (auto block = first; block.isValid(); block = block.next()) {
        if (block != first)
            result += u'\n';
        const auto text = blockText(block);
        const int start = qMax(0, cursor.selectionStart() - block.position());
        const int end = qMin(block.length() - 1, cursor.selectionEnd() - block.position());
        if (raw)
            result += text.mid(start, end - start);
        else {
            const auto p = PrettyText::analyze(text, generic, doc->property("prettyLiteral").toBool());
            const int from = p.visibleOffset(start);
            result += p.words.mid(from, p.visibleOffset(end) - from);
        }
        if (block == last) break;
    }
    return result;
}

QString ManuscriptText::VisibleText::reset(const QTextDocument *doc, bool foldMarkers)
{
    folds_.clear();
    QString raw = documentText(doc);
    if (!foldMarkers) return raw;
    QString text;
    for (auto block = doc->begin(); block.isValid(); block = block.next()) {
        if (block != doc->begin())
            text += u'\n';
        const auto line = blockText(block);
        const auto parsed = PrettyText::analyze(
            line, !doc->property("crumbMode").toBool(), doc->property("prettyLiteral").toBool());
        int last = 0;
        for (int i = 0; i <= parsed.source.size(); ++i) {
            const int offset = parsed.source.value(i, int(line.size()));
            if (offset > last)
                folds_.append({ block.position() + last, int(text.size()) + i, offset - last });
            last = offset + 1;
        }
        text += parsed.words;
    }
    return text;
}

int ManuscriptText::VisibleText::sourcePosition(int visible, bool afterHidden) const
{
    auto it = std::lower_bound(folds_.cbegin(), folds_.cend(), visible,
                               [](Fold f, int pos) { return f.visible < pos; });
    if (afterHidden)
        while (it != folds_.cend() && it->visible == visible)
            ++it;
    if (it == folds_.cbegin()) return visible;
    --it;
    return visible + it->source + it->length - it->visible;
}

int ManuscriptText::VisibleText::visiblePosition(int source) const
{
    auto it = std::lower_bound(folds_.cbegin(), folds_.cend(), source,
                               [](Fold f, int pos) { return f.source < pos; });
    if (it == folds_.cbegin()) return source;
    --it;
    return it->visible + qMax(0, source - it->source - it->length);
}

QTextBlock ManuscriptText::adjacentVisibleBlock(QTextBlock block, bool backward)
{
    do { block = backward ? block.previous() : block.next(); } while (block.isValid() && !block.isVisible());
    return block;
}

bool ManuscriptText::crossHiddenMarker(QTextCursor &cursor, bool backward, QTextCursor::MoveMode mode)
{
    if (backward ? !cursor.atBlockStart() : !cursor.atBlockEnd()) return false;
    const auto adjacent = backward ? cursor.block().previous() : cursor.block().next();
    if (!adjacent.isValid() || adjacent.isVisible()) return false;
    if (backward) cursor.setPosition(adjacent.position() - 1, mode);
    else if (adjacent.next().isValid()) cursor.setPosition(adjacent.next().position(), mode);
    return true;
}

void ManuscriptText::replaceVisibleRange(QTextCursor &cursor, const QString &text)
{
    if (!cursor.hasSelection() && !text.contains(u'\n')) {
        insert(cursor, text);
        return;
    }
    auto* doc = cursor.document();
    if (doc->property("prettyRaw").toBool()) {
        insert(cursor, text);
        return;
    }
    auto first = doc->findBlock(cursor.selectionStart()), last = doc->findBlock(cursor.selectionEnd());
    const bool generic = !doc->property("crumbMode").toBool(), literal = doc->property("prettyLiteral").toBool();
    const auto firstText = blockText(first), lastText = first == last ? firstText : blockText(last);
    if (!PrettyText::hasPresentation(firstText, generic, literal) && !PrettyText::hasPresentation(lastText, generic, literal)) {
        insert(cursor, text);
        return;
    }
    const auto a = PrettyText::analyze(firstText, generic, literal),
               b = first == last ? a : PrettyText::analyze(lastText, generic, literal);
    if (!a.headingStyle && !b.headingStyle && a.spans.isEmpty() && b.spans.isEmpty()) {
        insert(cursor, text);
        return;
    }
    const int left = a.visibleOffset(cursor.selectionStart() - first.position()),
              right = b.visibleOffset(cursor.selectionEnd() - last.position());
    const auto l = a.words.left(left), r = b.words.mid(right);
    const int inherited = cursor.hasSelection() && left < a.styles.size()
        ? a.styles[left] : a.styleAtCaret(cursor.selectionStart() - first.position());
    if (first == last && !text.contains(u'\n')) {
        const auto line = a.replace(firstText, cursor.selectionStart() - first.position(),
            cursor.selectionEnd() - first.position(), text, inherited);
        updateBlock(first, firstText, line);
        const auto revised = PrettyText::analyze(line, generic, literal);
        const int next = left + int(text.size());
        const int at = next > 0 ? revised.source.value(next - 1, int(line.size()) - 1) + 1
                                : revised.source.value(0, PrettyText::prefixSize(revised.headingStyle));
        cursor.setPosition(first.position() + at);
        return;
    }
    auto content = l + text + r;
    auto styles = a.styles.mid(0, left);
    styles.append(QVector<quint8>(text.size(), inherited));
    styles.append(b.styles.mid(right));
    // At the start of a heading Enter puts the old title on the following
    // line. In the middle it keeps the heading on its first paragraph.
    const bool moveTitle = first == last && left == 0 && !r.isEmpty() && text.startsWith(u'\n');
    const int style = moveTitle ? 0 : (first == last || left > 0) ? a.headingStyle : b.headingStyle;
    QString output;
    int start = 0;
    for (int end = 0; end <= content.size(); ++end) {
        if (end < content.size() && content[end] != u'\n')
            continue;
        if (start)
            output += u'\n';
        if (!start && (end > start || first == last))
            output += PrettyText::prefix(style);
        else if (end == content.size() && (moveTitle || (first != last && !r.isEmpty())))
            output += PrettyText::prefix(b.headingStyle);
        output += PrettyText::marked(QStringView(content).mid(start, end - start), styles.mid(start, end - start));
        start = end + 1;
    }
    const int base = first.position();
    cursor.setPosition(base);
    cursor.setPosition(last.position() + last.length() - 1, QTextCursor::KeepAnchor);
    insert(cursor, output);
    const int target = left + text.size();
    const int lastBreak = content.left(target).lastIndexOf(u'\n');
    const auto block
        = doc->findBlockByNumber(doc->findBlock(base).blockNumber() + int(content.left(target).count(u'\n')));
    const auto parsed = PrettyText::analyze(block.text(), generic, literal);
    const int next = target - lastBreak - 1;
    cursor.setPosition(block.position()
        + (next ? parsed.source.value(next - 1, block.length() - 2) + 1
                : PrettyText::prefixSize(parsed.headingStyle)));
}
