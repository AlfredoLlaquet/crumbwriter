#include "manuscripteditor.h"
#include "editorcolors.h"
#include "manuscriptlinks.h"
#include "textkeys.h"
#include "committedpunctuation.h"
#include "genericlist.h"
#include "prettytext.h"
#include "manuscripttext.h"
#include "manuscriptspacing.h"
#include "viselection.h"
#include "wordselection.h"

#include <algorithm>
#include <climits>

#include <QtCore/QMimeData>
#include <QtCore/QScopedValueRollback>
#include <QtGui/QClipboard>
#include <QtGui/QContextMenuEvent>
#include <QtGui/QGuiApplication>
#include <QtGui/QInputMethodEvent>
#include <QtGui/QKeyEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QTextBlock>
#include <QtGui/QTextLayout>
#include <QtWidgets/QMenu>

namespace {
using ManuscriptSpacing::horizontal;
bool newline(QChar ch) { return ch == u'\n' || ch == QChar::ParagraphSeparator; }

QString writingInsertion(QString text, bool keepFinalSpace, bool generic)
{
    if (!generic || !(text.contains(u'┌') || text.contains(u'┏') || text.contains(u'╔')))
        return ManuscriptSpacing::normalizeInsertion(std::move(text), keepFinalSpace, generic);
    text.replace(QStringLiteral("\r\n"), QStringLiteral("\n")).replace(u'\r', u'\n');
    const auto lines = text.split(u'\n');
    QStringList output;
    for (int line = 0; line < lines.size();) {
        if (PrettyTable::isOpening(lines[line])) {
            if (const auto table = PrettyTable::parse(lines, line)) {
                output += table->repaired ? table->table.render().lines : table->layout.lines;
                line += int(table->layout.lines.size());
                continue;
            }
        }
        output.append(ManuscriptSpacing::normalizeInsertion(lines[line], keepFinalSpace && line + 1 == lines.size(), true));
        ++line;
    }
    return output.join(u'\n');
}
}

QString ManuscriptEditor::normalizeInsertion(QString text, bool keepFinalSpace)
{
    return ManuscriptSpacing::normalizeInsertion(std::move(text), keepFinalSpace);
}

void ManuscriptEditor::trackSeparator(const QTextCursor &cursor)
{
    if (showManuscriptMarkup_ || isTableBlock(cursor.block()))
        return;
    settleSpacesAt(cursor, false);
    if (!pendingSpace_.isNull() && !insidePendingSpaces(cursor.position())) {
        const int position = pendingSpace_.position();
        // Keep only an unfinished repeated run. An ordinary space between
        // words is already final and needs no bookmark or later scan.
        if (position > 1 && horizontal(document()->characterAt(position - 1))
            && (horizontal(document()->characterAt(position - 2)) || horizontal(document()->characterAt(position))))
            deferredSpaces_.append(pendingSpace_);
        pendingSpace_ = {};
    }
    if (!cursor.hasSelection() && cursor.positionInBlock() > 0
        && horizontal(document()->characterAt(cursor.position() - 1))) {
        pendingSpace_ = cursor;
        pendingSpace_.setKeepPositionOnInsert(true);
    }
}

void ManuscriptEditor::settleSpacesAt(const QTextCursor& cursor, bool moved)
{
    if (pendingSpace_.isNull() && deferredSpaces_.isEmpty())
        return;
    if (insidePendingSpaces(cursor.position()))
        return;
    const auto pendingBlock = pendingSpace_.isNull() ? deferredSpaces_.first().block() : pendingSpace_.block();
    const int pos = cursor.position();
    const bool betweenLetters = !cursor.atBlockStart() && !cursor.atBlockEnd()
        && !document()->characterAt(pos - 1).isSpace() && !document()->characterAt(pos).isSpace();
    if (cursor.block() != pendingBlock || betweenLetters || (moved && cursor.atBlockEnd()))
        trimPending();
}

bool ManuscriptEditor::insidePendingSpaces(int position) const
{
    if (pendingSpace_.isNull()) return false;
    int i = pendingSpace_.position();
    while (i > position && horizontal(document()->characterAt(i - 1))) --i;
    while (i < position && horizontal(document()->characterAt(i))) ++i;
    return i == position;
}

void ManuscriptEditor::trimPending(bool joinPrevious)
{
    if (pendingSpace_.isNull() && deferredSpaces_.isEmpty())
        return;
    auto pending = std::move(deferredSpaces_);
    deferredSpaces_.clear();
    if (!pendingSpace_.isNull())
        pending.append(pendingSpace_);
    pendingSpace_ = {};
    bool joined = false;
    QTextCursor transaction(document());
    QScopedValueRollback<bool> guard(editing_, true);
    for (auto p : pending) {
        if (isTableBlock(p.block())) continue;
        int left = p.position(), right = left;
        while (left > 0 && horizontal(document()->characterAt(left - 1))) --left;
        while (horizontal(document()->characterAt(right))) ++right;
        p.setPosition(right);
        const int keep = p.atBlockEnd() ? 0 : 1;
        if (right == left || (right - left == keep && document()->characterAt(left) == u' '))
            continue;
        if (model_->isGeneric() && left - p.block().position() < PrettyText::prefixSize(PrettyText::heading(p.block().text())))
            continue;
        if (joinPrevious && !joined) {
            transaction.joinPreviousEditBlock();
            joined = true;
        }
        p.setPosition(left, QTextCursor::KeepAnchor);
        if (keep) p.insertText(QStringLiteral(" "));
        else p.removeSelectedText();
    }
    if (joined)
        transaction.endEditBlock();
}

bool ManuscriptEditor::replaceAt(QTextCursor &cursor, const QString &input, Input kind)
{
    if (showManuscriptMarkup_) {
        ManuscriptText::insert(cursor, input);
        return true;
    }
    if (kind == Input::Typed && input.contains(u'\n'))
        trimPending(false);
    int first = cursor.selectionStart();
    int end = cursor.selectionEnd();
    const QChar right = document()->characterAt(end);
    const bool atEnd = end == document()->characterCount() - 1 || newline(right);
    const bool typedLine = kind == Input::Typed && !input.contains(u'\n') && !input.contains(u'\r');
    QString text = typedLine ? input
        : writingInsertion(input, kind == Input::Typed || !atEnd, model_->isGeneric());
    if (typedLine && text.contains(u'\t'))
        text.replace(u'\t', u' ');
    if (!text.isEmpty() && horizontal(text.front()) && model_->isGeneric()) {
        const auto block = document()->findBlock(first);
        const int prefix = PrettyText::prefixSize(PrettyText::heading(block.text()));
        if (prefix && first == block.position() + prefix) {
            int leading = 0;
            while (leading < text.size() && horizontal(text[leading])) ++leading;
            text.remove(0, leading);
        }
    }
    const bool leftSpace = first > 0 && horizontal(document()->characterAt(first - 1));
    const bool editingGap = kind == Input::Erase || typedLine;
    if (typedLine && !text.isEmpty()) {
        // Typing in the middle of a gap can divide it into two independent
        // runs. Anchor either affected half before inserting the new text.
        if (!horizontal(text.front()) && first > 1 && leftSpace && horizontal(document()->characterAt(first - 2))) {
            auto left = at(first);
            left.setKeepPositionOnInsert(true);
            deferredSpaces_.append(left);
        }
        if (!horizontal(text.back()) && horizontal(right) && horizontal(document()->characterAt(end + 1)))
            deferredSpaces_.append(at(end));
    }
    if (leftSpace && !editingGap) {
        if (text.startsWith(u' '))
            text.remove(0, 1);
        // Typing and erasing can expose a separator at the active caret.
        // trackSeparator keeps it available until the paragraph is finished.
        const bool literal = kind == Input::Paste || kind == Input::Replacement;
        if (text.startsWith(u'\n') || (literal && text.isEmpty() && atEnd))
            --first;
    }
    // At most one horizontal separator exists on either side of an already
    // normalized selection. Include just the overlapping byte-sized space.
    if (!editingGap && horizontal(right) && (text.endsWith(u' ') || (text.isEmpty() && leftSpace)))
        ++end;
    cursor.setPosition(first);
    cursor.setPosition(end, QTextCursor::KeepAnchor);
    if (text.isEmpty() && !cursor.hasSelection()) return false;
    if (kind != Input::Typed || !insertWithEmphasis(cursor, text))
        ManuscriptText::replaceVisibleRange(cursor, text);
    if (typedLine && text.contains(QStringLiteral("  "))) {
        // A single IME commit can contain several words and spaces. Remember
        // only repeated runs inside that commit, just as for separate keys.
        const int start = cursor.position() - int(text.size());
        for (int i = 1; i < text.size(); ++i) {
            if (text[i - 1] != u' ' || text[i] != u' ')
                continue;
            while (i + 1 < text.size() && text[i + 1] == u' ')
                ++i;
            if (i + 1 < text.size()) {
                auto p = at(start + i + 1);
                p.setKeepPositionOnInsert(true);
                deferredSpaces_.append(p);
            }
        }
    }
    if (kind == Input::Typed && smart_ && !text.isEmpty()) {
        // Formatting can insert an opening delimiter before the first letter.
        // Feed the punctuation engine the actual source offset of committed text.
        const int start = !text.contains(u'\n') ? qMax(0, cursor.position() - int(text.size())) : first;
        punctuation_->feed(document(), start, text, model_->isGeneric());
    }
    if ((kind == Input::Typed && !text.endsWith(u'\n')) || kind == Input::Erase)
        model_->deferTypedMarker(cursor.block());
    return true;
}

void ManuscriptEditor::recordEditForHash(QTextCursor &cursor, const QString &input)
{
    // Pasted hashes are literal. Only an actual typed hash can continue a
    // number. A multi-character IM commit ending in a hash follows the same rule.
    if (!model_->isGeneric() && input.endsWith(u'#') && cursor.positionInBlock() > 0) {
        const auto digits = model_->completeGenre(cursor.blockNumber(), cursor.positionInBlock()-1);
        if (!digits.isEmpty())
            ManuscriptText::insert(cursor, digits);
    }
}

void ManuscriptEditor::beginInputBlock(QTextCursor &cursor, EditRun run)
{
    // Close each key's transaction before returning to Qt. Observers and live
    // saving see every edit. Only the undo boundary joins the preceding key.
    if (run != EditRun::None && run == editRun_ && !textCursor().hasSelection())
        cursor.joinPreviousEditBlock();
    else
        cursor.beginEditBlock();
}

void ManuscriptEditor::setCopyDeletedText(bool enabled)
{
    if (copyDeleted_ == enabled) return;
    finishTyping();
    copyDeleted_ = enabled;
}

QString ManuscriptEditor::removedSelection(const QTextCursor &cursor) const
{
    return copyDeleted_ && cursor.hasSelection() ? ManuscriptText::selectedText(cursor) : QString();
}

void ManuscriptEditor::copyRemovedText(const QString &text)
{
    if (copyDeleted_ && !text.isEmpty())
        QGuiApplication::clipboard()->setText(text);
}

void ManuscriptEditor::insertListPrefix(QTextCursor &cursor, const QString &prefix)
{
    if (prefix.isEmpty()) return;
    GenericList::insertPrefix(cursor, prefix);
    // A newly suggested "- " is still being written, just like a typed one.
    model_->deferTypedMarker(cursor.block());
}

QString ManuscriptEditor::paragraphBreak() const
{
    return !showManuscriptMarkup_ && model_->isGeneric() && spacing_.autoBlank
        ? QStringLiteral("\n\n") : QStringLiteral("\n");
}

bool ManuscriptEditor::typeListItem(QTextCursor &cursor, const QString &text)
{
    if (!smartLists_ || showManuscriptMarkup_ || !model_->isGeneric() || cursor.hasSelection() || text.isEmpty())
        return false;
    const bool lineBreak = text == QStringLiteral("\n");
    if (lineBreak) {
        if (GenericList::selectEmptyGeneratedPrefix(cursor)) {
            cursor.removeSelectedText();
            if (spacing_.autoBlank) replaceAt(cursor, paragraphBreak(), Input::Typed);
            declinedListParagraph_ = cursor.block();
            return true;
        }
        // A heading opens ordinary prose. A split inside a body item creates
        // a real sibling, while a split before its wording proposes one above.
        if (PrettyText::heading(cursor.block().text()))
            return false;
        if (!cursor.atBlockEnd()) {
            const QString prefix = GenericList::nextPrefix(cursor.block());
            if (prefix.isEmpty())
                return false;
            const int start = GenericList::prefixLength(cursor.block());
            if (cursor.positionInBlock() <= start) {
                const auto before = GenericList::prefixBefore(cursor.block());
                cursor.movePosition(QTextCursor::StartOfBlock);
                const auto breaks = paragraphBreak();
                replaceAt(cursor, breaks, Input::Typed);
                cursor.movePosition(QTextCursor::PreviousBlock, QTextCursor::MoveAnchor, breaks.size());
                setProposal(cursor.block(), before);
                proposalInsertedBlock_ = true;
            } else {
                replaceAt(cursor, paragraphBreak(), Input::Typed);
                // The separator in the new label also separates its wording.
                while (!cursor.atBlockEnd() && horizontal(document()->characterAt(cursor.position())))
                    cursor.deleteChar();
                cursor.insertText(prefix);
            }
            return true;
        }
        const QString prefix = GenericList::nextPrefix(cursor.block());
        if (prefix.isEmpty()) return false;
        replaceAt(cursor, paragraphBreak(), Input::Typed);
        setProposal(cursor.block(), prefix);
        proposalInsertedBlock_ = true;
        return true;
    }
    // First committed text in an existing blank (or materialized virtual)
    // paragraph follows its neighbor. Visiting that paragraph never edits it.
    if (!cursor.atBlockStart() || !cursor.atBlockEnd() || cursor.block() == declinedListParagraph_ ||
        text.contains(u'\n') || text.contains(u'\r')) return false;
    const QString prefix = GenericList::nextPrefix(cursor.block().previous());
    if (prefix.isEmpty()) return false;
    insertListPrefix(cursor, prefix);
    replaceAt(cursor, text, Input::Typed);
    return true;
}

void ManuscriptEditor::continueList()
{
    if (showManuscriptMarkup_ || isReadOnly() || !model_->isGeneric() || textCursor().hasSelection() || rows_ > 1)
        return;
    auto cursor = textCursor();
    if (editTableSelection(cursor, {}, Input::Typed, nullptr, true)) return;
    if (rows_) cursor.movePosition(QTextCursor::End);
    const bool openParagraph = rows_ || !cursor.block().text().isEmpty();
    const auto item = openParagraph ? cursor.block() : cursor.block().previous();
    const QString prefix = GenericList::nextPrefix(item, true);
    if (prefix.isEmpty()) return;

    finishTyping();
    QScopedValueRollback<bool> guard(editing_, true);
    clearVirtual();
    clearAlignment();
    cursor.movePosition(QTextCursor::EndOfBlock);
    cursor.beginEditBlock();
    const auto membership = GenericList::beforeEdit(cursor, QStringLiteral("\n"), smartLists_);
    if (openParagraph) replaceAt(cursor, paragraphBreak(), Input::Typed);
    setProposal(cursor.block(), prefix);
    proposalInsertedBlock_ = openParagraph;
    priorList_ = membership;
    cursor.endEditBlock();
    setTextCursor(cursor);
    trackSeparator(cursor);
    setFocus();
    ensureCursorVisible();
}

bool ManuscriptEditor::allowsWritingInput(const QTextCursor& selection, const QString& input, bool freshLine, QString *pasteReason) const
{
    if (showManuscriptMarkup_ || input.isEmpty()) return true;
    for (QChar symbol : QStringView(u"«»‹›")) {
        if (!input.contains(symbol)) continue;
        if (pasteReason) {
            *pasteReason = (symbol == u'«' || symbol == u'»')
                ? tr("The pasted text contains %1, which marks bold text in Pretty Text.").arg(symbol)
                : tr("The pasted text contains %1, which marks italic text in Pretty Text.").arg(symbol);
        }
        return false;
    }
    if (!model_->isGeneric() || isTableBlock(selection.block())) return true;

    const auto first = document()->findBlock(selection.selectionStart());
    const auto last = document()->findBlock(selection.selectionEnd());
    const bool multiline = input.contains(u'\n') || input.contains(u'\r');
    const int left = freshLine ? 0 : selection.selectionStart() - first.position();
    const auto structural = [](QChar c) { return c == u'━' || c == u'—' || c == u'–' || c == u'⸺'; };
    constexpr int context = 41; // One character beyond the longest historical divider.
    if (!multiline && (left > context || (!structural(input.front())
            && !structural(document()->characterAt(first.position())) && !horizontal(input.front())))) return true;

    // Only the beginning of a physical line and a complete divider can be markup.
    // Read bounded context even when the writer is editing a very long paragraph.
    auto slice = [this](int start, int count) {
        auto cursor = at(start);
        cursor.setPosition(start + count, QTextCursor::KeepAnchor);
        return cursor.selectedText();
    };
    const QString before = freshLine ? QString() : slice(first.position(), qMin(left, context));
    const int end = selection.selectionEnd();
    const QString after = freshLine ? QString() : slice(end, qMin(context, last.position() + last.length() - 1 - end));
    const auto original = freshLine ? 0 : PrettyText::heading(slice(first.position(), qMin(context, first.length() - 1)));
    const auto normalized = ManuscriptSpacing::normalizeInsertion(input, true, true);
    auto lines = normalized.split(u'\n');
    lines.first().prepend(before);
    lines.last().append(after);
    for (qsizetype i = 0; i < lines.size(); ++i) {
        const auto& line = lines[i];
        if (line.isEmpty() || !structural(line.front())) continue;
        const int heading = PrettyText::heading(ManuscriptSpacing::normalizeInsertion(line.left(context), true, true));
        if ((heading && (i || heading != original)) || (line.size() == 1 && line.front() != u'⸺' && (!left || i))) {
            if (pasteReason) *pasteReason = tr("At the start of this line, %1 marks a title in Pretty Text.").arg(line.front());
            return false;
        }
        if (PrettyText::isRule(line) || line == PrettyText::oldDivider()) {
            if (pasteReason) *pasteReason = tr("The row of %1 characters marks a divider in Pretty Text.").arg(line.front());
            return false;
        }
    }
    return true;
}

void ManuscriptEditor::typeText(const QString &text, int replaceStart, int replaceLength)
{
    if (isReadOnly())
        return;
    const auto current = textCursor();
    auto target = current;
    if (replaceStart || replaceLength) {
        const int base = current.selectionStart();
        const int start = clampPosition(base + replaceStart);
        target.setPosition(start);
        target.setPosition(clampPosition(start + replaceLength + (start <= base ? current.selectionEnd() - base : 0)),
                           QTextCursor::KeepAnchor);
    }
    if (editTableSelection(target, text, Input::Typed)) return;
    if (!allowsWritingInput(target, text, rows_ || (!current.hasSelection() && onRule()))) return;
    if (text == u"\n" && !replaceStart && !replaceLength && !rows_ && !current.hasSelection()
        && !spacing_.autoBlank && !showManuscriptMarkup_ && model_->isGeneric() && PrettyText::heading(current.block().text())) {
        const auto title = PrettyText::analyze(current.block().text(), true);
        if (title.visibleOffset(current.positionInBlock()) == title.words.size()) {
            finishTyping();
            clearProposal();
            const auto next = current.block().next();
            if (spacing_.titles.enabled[TitleSpacing::BlankAfter] && next.isValid()
                && !PrettyText::heading(next.text()) && !PrettyText::isRule(next.text())) {
                setTextCursor(QTextCursor(next));
                return;
            }
        }
    }
    QScopedValueRollback<bool> guard(editing_, true);
    clearAlignment();
    auto c = textCursor();
    if (!replaceStart && !replaceLength && !c.hasSelection()) {
        if (c.block() == proposalBlock_ && !text.contains(u'\n') && !text.contains(u'\r') && text.trimmed().isEmpty())
            return; // The proposed separator is already visible; wait for its wording.
        if (text == u" ") {
            auto confirmed = c;
            if (GenericList::selectEmptyGeneratedPrefix(confirmed)) return;
        }
    }
    const bool separate = replaceStart || replaceLength || text.contains(u'\n') || text.contains(u'\r');
    const auto run = separate ? EditRun::None : EditRun::Typing;
    if (proposalInsertedBlock_ && c.block() == proposalBlock_ && text != u"\n")
        c.joinPreviousEditBlock();
    else
        beginInputBlock(c, run);
    if (rows_) {
        const int count = rows_;
        clearVirtual();
        c.movePosition(QTextCursor::End);
        ManuscriptText::insert(c, QString(count, u'\n'));
    }
    if (!c.hasSelection() && model_->isGeneric() && PrettyText::isRule(c.block().text()) && !text.isEmpty()) {
        // A rule is one structural item. Start prose on the following line,
        // never among its source characters.
        c.movePosition(QTextCursor::EndOfBlock);
        c.insertBlock();
        if (text == u"\n") {
            if (spacing_.autoBlank) c.insertBlock();
            freshParagraph_ = c.block();
            c.endEditBlock();
            setTextCursor(c);
            editRun_ = EditRun::None;
            return;
        }
    }
    QString selectionRemovedByIme;
    const int selectionStart = c.selectionStart();
    if (replaceStart || replaceLength) {
        if (c.hasSelection()) {
            selectionRemovedByIme = removedSelection(c);
            c.removeSelectedText();
        }
        const int pos = clampPosition(c.position() + replaceStart);
        c.setPosition(pos);
        c.setPosition(clampPosition(pos + replaceLength), QTextCursor::KeepAnchor);
        punctuation_->reset();
    } else if (c.hasSelection()) {
        punctuation_->reset();
    } else if (overwriteMode() && !text.contains(u'\n')) {
        for (qsizetype n = 0; n < text.size() && !c.atBlockEnd(); ++n) {
            if (!text.at(n).isLowSurrogate())
                c.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor);
        }
    }
    // An input method may remove both the selection and a surrounding range.
    // Reconstruct the original reading order before either is published.
    QString removed = removedSelection(c);
    if (!selectionRemovedByIme.isEmpty()) {
        const int split = qBound(0, selectionStart - c.selectionStart(), int(removed.size()));
        removed.insert(split, selectionRemovedByIme);
    }
    // A discarded duplicate space creates no undo command to join later.
    bool changed = false;
    const bool hasProposal = proposalBlock_.isValid() && proposalBlock_ == c.block();
    const bool newTitle = !PrettyText::heading(c.block().text());
    auto members = hasProposal && !priorList_.lines.isEmpty() ? priorList_ :
        GenericList::beforeEdit(c, text, smartLists_ && model_->isGeneric() && !showManuscriptMarkup_);
    if (hasProposal && text == u"\n") {
        clearProposal();
        if (spacing_.autoBlank) changed = replaceAt(c, paragraphBreak(), Input::Typed);
        declinedListParagraph_ = c.block();
    } else {
        if (hasProposal) {
            const QString suggestion = proposal_;
            clearProposal();
            if (!suggestion.isEmpty() && !GenericList::suppliedPrefix(text, suggestion))
                GenericList::insertPrefix(c, suggestion);
        }
        changed = (!hasProposal && !replaceStart && !replaceLength && typeListItem(c, text))
            || replaceAt(c, text == u"\n" ? paragraphBreak() : text, Input::Typed);
        if (changed && model_->isGeneric() && !showManuscriptMarkup_ && run == EditRun::Typing)
            GenericList::resolveTypedPrefix(c);
        if (newTitle && PrettyText::heading(c.block().text()) && model_->isGeneric()) {
            c.setKeepPositionOnInsert(true);
            surroundNewTitle(c.block());
            c.setKeepPositionOnInsert(false);
            c.clearSelection();
        }
        if (changed && proposalBlock_.isValid() && !hasProposal)
            priorList_ = members;
        else if (changed)
            GenericList::recalculate(document(), members, numberHeadings_);
    }
    if (changed) editRun_ = run;
    else if (editRun_ != run) editRun_ = EditRun::None;
    if (changed) freshParagraph_ = text == u"\n" && c.block().length() == 1 ? c.block() : QTextBlock();
    if (!showManuscriptMarkup_)
        recordEditForHash(c, text);
    c.endEditBlock();
    setTextCursor(c);
    trackSeparator(c);
    copyRemovedText(removed);
    if (changed && !text.isEmpty() && onTypedText) onTypedText();
}

void ManuscriptEditor::insertSelection(const QString &text, Input kind, QString *pasteReason)
{
    if (isReadOnly() || editTableSelection(textCursor(), text, kind, pasteReason)
        || !allowsWritingInput(textCursor(), text, rows_, pasteReason)) return;
    finishTyping();
    QScopedValueRollback<bool> guard(editing_, true);
    clearAlignment();
    auto c = textCursor();
    if (kind == Input::Paste && c.block() == proposalBlock_ && !c.hasSelection()) {
        auto firstBreak = text.indexOf(u'\n');
        const auto cr = text.indexOf(u'\r');
        if (cr >= 0 && (firstBreak < 0 || cr < firstBreak)) firstBreak = cr;
        if (QStringView(text).left(firstBreak < 0 ? text.size() : firstBreak).trimmed().isEmpty()) {
            if (firstBreak < 0) return;
            clearProposal(); // A blank first pasted paragraph does not accept a number.
        }
    }
    if (kind == Input::Paste && proposalInsertedBlock_ && c.block() == proposalBlock_)
        c.joinPreviousEditBlock();
    else
        c.beginEditBlock();
    if (rows_) {
        const int count = rows_;
        clearVirtual();
        c.movePosition(QTextCursor::End);
        ManuscriptText::insert(c, QString(count, u'\n'));
    }
    const bool activeProposal = proposalBlock_.isValid() && c.block() == proposalBlock_;
    const auto members = activeProposal && !priorList_.lines.isEmpty() ? priorList_ :
        GenericList::beforeEdit(c, text, smartLists_ && model_->isGeneric() && !showManuscriptMarkup_);
    const QString removed = removedSelection(c);
    if (!showManuscriptMarkup_ && proposalBlock_.isValid() && c.block() == proposalBlock_ && kind == Input::Paste) {
        const auto prefix = proposal_;
        clearProposal();
        if (!prefix.isEmpty() && !GenericList::suppliedPrefix(text, prefix))
            GenericList::insertPrefix(c, prefix);
    }
    replaceAt(c, text, kind);
    GenericList::recalculate(document(), members, numberHeadings_);
    c.endEditBlock();
    setTextCursor(c);
    trackSeparator(c);
    copyRemovedText(removed);
}

int ManuscriptEditor::replaceRangeLiteral(int start, int end, const QString &text, bool copyRemoval)
{
    // Search may use this inside an outer edit block spanning many ranges.
    if (isReadOnly())
        return start;
    auto c = at(start);
    c.setPosition(clampPosition(end), QTextCursor::KeepAnchor);
    if (editTableSelection(c, text, Input::Replacement, nullptr, false, copyRemoval)) return textCursor().position();
    if (!allowsWritingInput(c, text)) return c.selectionEnd();
    finishTyping();
    QScopedValueRollback<bool> guard(editing_, true);
    const QString removed = copyRemoval ? removedSelection(c) : QString();
    c.beginEditBlock();
    const auto members = GenericList::beforeEdit(c, text, smartLists_ && model_->isGeneric() && !showManuscriptMarkup_);
    replaceAt(c, text, Input::Replacement);
    GenericList::recalculate(document(), members, numberHeadings_);
    c.endEditBlock();
    copyRemovedText(removed);
    return c.position();
}

namespace {
constexpr auto continuedCut = "application/x-crumbwriter-list-continuation";
}

void ManuscriptEditor::insertFromMimeData(const QMimeData *source)
{
    if (!source || !source->hasText())
        return;
    auto text = source->text();
    if (pasteTable(text)) return;
    if (!showManuscriptMarkup_ && smartLists_ && model_->isGeneric() && source->hasFormat(continuedCut))
        text = GenericList::placeCut(std::move(text), textCursor(), proposal_, numberHeadings_);
    if (text.isEmpty()) return;
    QString reason;
    insertSelection(text, Input::Paste, &reason);
    if (!reason.isEmpty() && onPasteRefused)
        onPasteRefused(tr("Paste canceled. %1 To paste it directly, choose View → Show pretty text and paste again.").arg(reason));
}

void ManuscriptEditor::insertLiteral(const QString &text)
{
    if (!text.isEmpty())
        insertSelection(text, Input::Paste);
}

QMimeData *ManuscriptEditor::createMimeDataFromSelection() const
{
    auto *mime = new QMimeData;
    mime->setText(selectionText());
    return mime;
}

void ManuscriptEditor::cut()
{
    if (isReadOnly() || !textCursor().hasSelection())
        return;
    auto* selection = createMimeDataFromSelection();
    if (!showManuscriptMarkup_ && smartLists_ && model_->isGeneric()
        && GenericList::cutContinuesList(textCursor(), numberHeadings_))
        selection->setData(continuedCut, "1");
    insertSelection({}, Input::Erase);
    QGuiApplication::clipboard()->setMimeData(selection);
}

void ManuscriptEditor::undo() { replayEdit(false); }
void ManuscriptEditor::redo() { replayEdit(true); }

void ManuscriptEditor::removeByKey(bool backward, bool byWord)
{
    if (eraseTableCharacter(backward, byWord)) return;
    auto c = textCursor();
    if (backward && !byWord && proposalBlock_.isValid() && c.block() == proposalBlock_) {
        clearProposal();
        declinedListParagraph_ = c.block();
        return;
    }
    if (backward && !byWord && model_->isGeneric() && GenericList::selectEmptyGeneratedPrefix(c)) {
        declinedListParagraph_ = c.block();
        eraseSelection(c, EditRun::Backspace);
        return;
    }
    if (smartLists_ && model_->isGeneric() && !byWord && !c.hasSelection()
        && (backward ? c.atBlockStart() : c.atBlockEnd())) {
        const auto left = backward ? c.block().previous() : c.block();
        const auto right = backward ? c.block() : c.block().next();
        const int prefix = GenericList::joinedPrefixSize(left, right);
        if (prefix) {
            c.setPosition(left.position() + left.length() - 1);
            c.setPosition(right.position() + prefix, QTextCursor::KeepAnchor);
            setTextCursor(c);
            insertSelection(left.text().endsWith(u' ') ? QString() : QStringLiteral(" "), Input::Replacement);
            return;
        }
    }
    if (!c.hasSelection()) {
        const auto op = backward ? (byWord ? QTextCursor::PreviousWord : QTextCursor::PreviousCharacter)
                                 : (byWord ? QTextCursor::NextWord : QTextCursor::NextCharacter);
        if (onRule()) {
            changeRule(false);
            return;
        }
        const auto neighbor = backward ? c.block().previous() : c.block().next();
        if ((backward ? c.atBlockStart() : c.atBlockEnd()) && neighbor.isValid()
            && model_->isGeneric() && PrettyText::isRule(neighbor.text())) {
            setTextCursor(QTextCursor(neighbor));
            changeRule(false);
            return;
        }
        const bool formatted = moveVisibleCharacter(c, backward, byWord, QTextCursor::KeepAnchor);
        if (!formatted)
            c.movePosition(op, QTextCursor::KeepAnchor);
        if (!formatted && byWord) {
            const int origin = textCursor().position();
            for (int i = origin; backward ? i > c.position() : i < c.position(); i += backward ? -1 : 1) {
                if (document()->characterAt(backward ? i - 1 : i) == u'—') {
                    const int stop = i == origin ? i + (backward ? -1 : 1) : i;
                    c.setPosition(origin);
                    c.setPosition(stop, QTextCursor::KeepAnchor);
                    break;
                }
            }
        }
    }
    const auto run = byWord || textCursor().hasSelection() ? EditRun::None
                          : backward ? EditRun::Backspace : EditRun::Delete;
    eraseSelection(c, run);
}

void ManuscriptEditor::deleteWord()
{
    if (rows_ || isReadOnly())
        return;
    auto c = textCursor();
    if (!c.hasSelection()) {
        if (c.atBlockEnd() && !c.atBlockStart()) c.movePosition(QTextCursor::PreviousCharacter);
        c = WordSelection::atCharacter(c);
    }
    eraseSelection(c, EditRun::None, true);
}

void ManuscriptEditor::eraseSelection(QTextCursor c, EditRun run, bool wholeWord)
{
    if (isReadOnly() || !c.hasSelection()) {
        if (run != editRun_) editRun_ = EditRun::None;
        return;
    }
    if (editTableSelection(c, {}, wholeWord ? Input::WholeWord : Input::Erase)) return;
    punctuation_->reset();
    QScopedValueRollback<bool> guard(editing_, true);
    clearAlignment();
    beginInputBlock(c, run);
    const QString removed = run == EditRun::None ? removedSelection(c) : QString();
    const auto members = GenericList::beforeEdit(c, {}, smartLists_ && model_->isGeneric() && !showManuscriptMarkup_);
    replaceAt(c, {}, wholeWord ? Input::WholeWord : Input::Erase);
    GenericList::recalculate(document(), members, numberHeadings_);
    c.endEditBlock();
    setTextCursor(c);
    trackSeparator(c);
    copyRemovedText(removed);
    editRun_ = run;
}

void ManuscriptEditor::showPreedit(QInputMethodEvent *event)
{
    const QString &draft = event->preeditString();
    if (draft.isEmpty() || !model_->isGeneric()) {
        QPlainTextEdit::inputMethodEvent(event);
        return;
    }

    // Supply the heading or prose font across the draft, keeping the input
    // method's own candidate styling.
    QTextCharFormat writing;
    const auto block = textCursor().block();
    writing.setFont(block.length() == 1 && titleSpacingSide(block) < 0 ? font() : paragraphFont(block));
    if (titleSpacingSide(textCursor().block()) >= 0)
        writing.setForeground(EditorColors::warning(palette().base().color()));
    auto attributes = event->attributes();
    QVector<std::pair<int, int>> spans;
    const int length = int(draft.size());
    for (auto &a : attributes) {
        if (a.type != QInputMethodEvent::TextFormat) continue;
        auto format = writing;
        format.merge(a.value.value<QTextFormat>());
        a.value = QVariant::fromValue<QTextFormat>(format);
        const int first = qBound(0, a.start, length);
        const int last = int(std::clamp<qint64>(qint64(a.start) + a.length, first, length));
        if (last > first)
            spans.append({first, last});
    }
    std::sort(spans.begin(), spans.end());
    int end = 0;
    auto addGap = [&](int next) {
        if (end < next)
            attributes.append({QInputMethodEvent::TextFormat, end, next - end, writing});
    };
    for (const auto &[first, last] : spans) {
        addGap(first);
        end = qMax(end, last);
    }
    addGap(length);
    QInputMethodEvent display(draft, attributes);
    QPlainTextEdit::inputMethodEvent(&display);
    event->setAccepted(display.isAccepted());
}

void ManuscriptEditor::commitRawText(const QString& text, int replaceStart, int replaceLength)
{
    if (isReadOnly())
        return;
    QScopedValueRollback<bool> editing(editing_, true);
    auto c = textCursor();
    const bool replacing = replaceStart || replaceLength;
    const auto run = replacing || text.contains(u'\n') ? EditRun::None : EditRun::Typing;
    beginInputBlock(c, run);
    if (replacing) {
        c.removeSelectedText();
        const int start = clampPosition(c.position() + replaceStart);
        c.setPosition(start);
        c.setPosition(clampPosition(start + replaceLength), QTextCursor::KeepAnchor);
    } else if (overwriteMode() && !c.hasSelection() && !text.contains(u'\n')) {
        for (auto unit : text)
            if (!unit.isLowSurrogate() && !c.atBlockEnd())
                c.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor);
    }
    ManuscriptText::insert(c, text);
    c.endEditBlock();
    setTextCursor(c);
    editRun_ = run;
}

void ManuscriptEditor::inputMethodEvent(QInputMethodEvent *e)
{
    if (showManuscriptMarkup_) {
        if (e->commitString().isEmpty() && !e->replacementLength()) {
            QPlainTextEdit::inputMethodEvent(e);
            return;
        }
        if (!textCursor().block().layout()->preeditAreaText().isEmpty()) {
            QInputMethodEvent clear;
            QPlainTextEdit::inputMethodEvent(&clear);
        }
        commitRawText(e->commitString(), e->replacementStart(), e->replacementLength());
        QInputMethodEvent remaining(e->preeditString(), e->attributes());
        QPlainTextEdit::inputMethodEvent(&remaining);
        e->accept();
        return;
    }
    if (vi_->active()) {
        vi_->inputMethod(*e);
        e->accept();
        return;
    }
    if (tableAtCaret()) {
        clearTableDraft();
        if (e->replacementStart() || e->replacementLength()) {
            auto cursor = textCursor();
            const auto grid = tableAt(cursor.block());
            const auto& layout = grid->parsed.layout;
            auto pos = layout.position(cursor.blockNumber() - grid->firstBlock, cursor.positionInBlock());
            const auto cell = PrettyText::analyze(grid->parsed.table.rows[pos.row][pos.column], false);
            const int first = qBound(0, cell.visibleOffset(pos.offset) + e->replacementStart(), int(cell.words.size()));
            const int last = qBound(first, first + e->replacementLength(), int(cell.words.size()));
            auto source = [&](int v) {
                pos.offset = cell.caretAfter(v);
                const auto point = layout.source(pos);
                return document()->findBlockByNumber(grid->firstBlock + point.line).position() + point.offset;
            };
            cursor.setPosition(source(first));
            cursor.setPosition(source(last), QTextCursor::KeepAnchor);
            editTableSelection(cursor, e->commitString(), Input::Typed);
        } else if (!e->commitString().isEmpty()) typeText(e->commitString());
        setTablePreedit(e);
        return;
    }
    if (e->commitString().isEmpty() && !e->replacementLength()) {
        showPreedit(e);
        return;
    }
    // Let Qt own preedit display and candidate attributes. Only the committed
    // string enters the text buffer and the smart-punctuation undo action.
    if (!textCursor().block().layout()->preeditAreaText().isEmpty()) {
        QInputMethodEvent clear;
        QPlainTextEdit::inputMethodEvent(&clear);
    }
    typeText(e->commitString(), e->replacementStart(), e->replacementLength());
    if (!e->preeditString().isEmpty() || !e->attributes().isEmpty()) {
        QInputMethodEvent preedit(e->preeditString(), e->attributes());
        showPreedit(&preedit);
    }
    e->accept();
}

bool ManuscriptEditor::event(QEvent *e)
{
    if (!showManuscriptMarkup_ && vi_ && vi_->active()) {
        if (e->type() == QEvent::InputMethodQuery) {
            QPlainTextEdit::event(e);
            vi_->inputMethodQuery(*static_cast<QInputMethodQueryEvent *>(e));
            return true;
        }
        if (e->type() == QEvent::ShortcutOverride) {
            e->accept();
            return true;
        }
        if (e->type() == QEvent::KeyPress) {
            vi_->key(*static_cast<QKeyEvent *>(e));
            e->accept();
            return true;
        }
    }
    if (e->type() == QEvent::KeyPress) {
        auto *key = static_cast<QKeyEvent*>(e);
        const auto mods = key->modifiers() & ~Qt::KeypadModifier;
        if ((key->key() == Qt::Key_Tab || key->key() == Qt::Key_Backtab) &&
            (mods == Qt::NoModifier || mods == Qt::ShiftModifier)) {
            if (showManuscriptMarkup_) {
                if (mods == Qt::NoModifier)
                    commitRawText(QStringLiteral("\t"));
                return true;
            }
            if (moveTableCaret(key->key(), mods)) return true;
            navigate(key->key() == Qt::Key_Backtab || mods == Qt::ShiftModifier, true);
            return true;
        }
    }
    return QPlainTextEdit::event(e);
}

// A formatted paragraph has fewer caret stops than its source. Use Unicode
// grapheme boundaries (or native Qt word movement) in the displayed string
// and translate back only once, including at a physical paragraph boundary.
bool ManuscriptEditor::moveVisibleCharacter(QTextCursor& c, bool backward, bool word, QTextCursor::MoveMode mode) const
{
    const auto block = c.block();
    const auto structured = [this](const QTextBlock& b) {
        if (!b.isValid())
            return false;
        const auto text = b.text();
        return PrettyText::hasPresentation(text, model().isGeneric());
    };
    const bool structuredHere = structured(block);
    const auto neighbor = backward ? block.previous() : block.next();
    if (!structuredHere && !(backward ? c.atBlockStart() : c.atBlockEnd()))
        return false;
    if (!structuredHere && !structured(neighbor))
        return false;
    const auto parsed = PrettyText::analyze(block.text(), model().isGeneric());
    const int pos = parsed.visibleOffset(c.positionInBlock());
    if (backward ? pos == 0 : pos == parsed.words.size()) {
        if (neighbor.isValid()) {
            const auto next = PrettyText::analyze(neighbor.text(), model().isGeneric());
            const int prefix = PrettyText::prefixSize(next.headingStyle);
            const int column = backward ? (next.source.isEmpty() ? prefix : next.source.last() + 1)
                                        : next.source.value(0, prefix);
            c.setPosition(neighbor.position() + column, mode);
        }
        return true;
    }
    const QTextLayout visible(parsed.words);
    const auto skip = word ? QTextLayout::SkipWords : QTextLayout::SkipCharacters;
    int dest = backward ? visible.previousCursorPosition(pos, skip) : visible.nextCursorPosition(pos, skip);
    if (word) {
        for (int i = pos; backward ? i > dest : i < dest; i += backward ? -1 : 1) {
            if (parsed.words[backward ? i - 1 : i] == u'—') {
                dest = i == pos ? i + (backward ? -1 : 1) : i;
                break;
            }
        }
    }
    if (dest != pos) {
        const int column = backward ? parsed.source[dest] : parsed.source[dest - 1] + 1;
        c.setPosition(block.position() + column, mode);
    }
    return true;
}

void ManuscriptEditor::keyPressEvent(QKeyEvent *e)
{
    const int key = e->key();
    const auto mods = e->modifiers() & ~Qt::KeypadModifier;
    const bool enter = key == Qt::Key_Return || key == Qt::Key_Enter;
    if (showManuscriptMarkup_) {
        if (e->matches(QKeySequence::Cut)) {
            cut();
            return;
        }
        if (e->matches(QKeySequence::Undo)) { undo(); return; }
        if (e->matches(QKeySequence::Redo)) { redo(); return; }
        // Some keyboards include U+007F as the text of the forward Delete key.
        if (key == Qt::Key_Delete) {
            QPlainTextEdit::keyPressEvent(e);
            return;
        }
        if (isComposedTextKey(*e) || (!e->text().isEmpty() && e->text().front().unicode() >= 0x20
            && !(mods & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)))) {
            commitRawText(e->text());
            return;
        }
        QPlainTextEdit::keyPressEvent(e);
        return;
    }
    if (key == Qt::Key_Escape && proposalBlock_.isValid()) {
        declinedTableAt_ = tableProposalAt_;
        clearProposal();
        declinedListParagraph_ = textCursor().block();
        return;
    }
    if (moveTableCaret(key, mods)) return;
    if (isComposedTextKey(*e)) { typeText(e->text()); return; }
#ifdef Q_OS_MACOS
    if (mods == (Qt::ControlModifier | Qt::ShiftModifier) && key == Qt::Key_Space) {
        startViSelection();
        return;
    }
    // StandardKey on macOS describes physical Command. The manuscript also
    // accepts its documented physical Control alternatives.
    if ((mods == (Qt::ControlModifier | Qt::ShiftModifier) || mods == (Qt::MetaModifier | Qt::ShiftModifier)) &&
        key == Qt::Key_Z) { redo(); return; }
    if (mods == Qt::ControlModifier || mods == Qt::MetaModifier) {
        switch (key) {
        case Qt::Key_A: selectAll(); return;
        case Qt::Key_C: copy(); return;
        case Qt::Key_V: paste(); return;
        case Qt::Key_X: cut(); return;
        case Qt::Key_Z: undo(); return;
        default: break;
        }
    }
#endif
    if ((key == Qt::Key_Left || key == Qt::Key_Right) && !(mods & ~(Qt::ShiftModifier | Qt::ControlModifier)) && !rows_) {
        auto c = textCursor();
        if (!c.hasSelection() || mods.testFlag(Qt::ShiftModifier)) {
            const auto mode = mods.testFlag(Qt::ShiftModifier) ? QTextCursor::KeepAnchor : QTextCursor::MoveAnchor;
            if (moveVisibleCharacter(c, key == Qt::Key_Left, mods.testFlag(Qt::ControlModifier), mode)) {
                setTextCursor(c);
                return;
            }
        }
    }
    if (enter && mods == Qt::ControlModifier) { centerCurrentLine(); return; }
    if (enter && mods == Qt::AltModifier) { topCurrentCrumb(); return; }
    if (enter && mods == (Qt::ControlModifier | Qt::ShiftModifier)) { continueList(); return; }
    if ((mods == Qt::ControlModifier || mods == (Qt::ControlModifier | Qt::ShiftModifier)) &&
        moveByControlKey(key, mods.testFlag(Qt::ShiftModifier))) return;
    if (mods == Qt::ControlModifier) {
        switch (key) {
        case Qt::Key_Q: copyCrumb(); return;
        case Qt::Key_1: copyHeader(); return;
        case Qt::Key_Y: deleteCrumb(); return;
        case Qt::Key_W: deleteWord(); return;
        case Qt::Key_B: toggleEmphasis(PrettyText::Bold); return;
        case Qt::Key_K: toggleGuillemets(); return;
        case Qt::Key_N: appendCrumb(); return;
        case Qt::Key_Space: startViSelection(); return;
        default: break;
        }
    }
    if (e->matches(QKeySequence::Undo)) { undo(); return; }
    if (e->matches(QKeySequence::Redo)) { redo(); return; }
    if (e->matches(QKeySequence::Cut)) { cut(); return; }
    if (e->matches(QKeySequence::Paste)) { paste(); return; }
    if (key == Qt::Key_Escape && !mods) { clearEditorSelection(); return; }

    if (!mods && key == Qt::Key_Down && !textCursor().hasSelection() &&
        (rows_ || onLastVisualRow())) {
        if (rows_ < INT_MAX - document()->characterCount())
            setVirtualRows(rows_ + 1);
        return;
    }
    if (rows_) {
        if (!mods && (key == Qt::Key_Up || key == Qt::Key_Left || key == Qt::Key_Backspace)) {
            setVirtualRows(rows_ - 1);
            return;
        }
        if (key == Qt::Key_Delete || (!mods && (key == Qt::Key_Right || key == Qt::Key_Home || key == Qt::Key_End)))
            return;
        if (key == Qt::Key_PageDown || key == Qt::Key_PageUp || (mods && key == Qt::Key_Backspace))
            clearVirtual();
    }
    if ((key == Qt::Key_Delete || key == Qt::Key_Backspace) &&
        (mods == Qt::NoModifier || mods == Qt::ControlModifier)) {
        removeByKey(key == Qt::Key_Backspace, mods == Qt::ControlModifier);
        return;
    }
    if (enter && (mods == Qt::NoModifier || mods == Qt::ShiftModifier)) {
        typeText(QStringLiteral("\n"));
        return;
    }
    if (!e->text().isEmpty() && e->text().front().unicode() >= 0x20 &&
        !(mods & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))) {
        typeText(e->text());
        return;
    }
    // Include the platform's alternative editing keys, such as Option–Delete
    // on macOS, in the same deletion and clipboard policy as the physical keys.
    if (e->matches(QKeySequence::DeleteStartOfWord) || e->matches(QKeySequence::DeleteEndOfWord)) {
        removeByKey(e->matches(QKeySequence::DeleteStartOfWord), true);
        return;
    }
    if (e->matches(QKeySequence::Backspace) || e->matches(QKeySequence::Delete)) {
        removeByKey(e->matches(QKeySequence::Backspace), false);
        return;
    }
    if (e->matches(QKeySequence::DeleteEndOfLine) || e->matches(QKeySequence::DeleteCompleteLine)) {
        auto c = textCursor();
        if (!c.hasSelection()) {
            if (e->matches(QKeySequence::DeleteCompleteLine)) {
                c.movePosition(QTextCursor::StartOfBlock);
                c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
                c.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor);
            } else if (c.atBlockEnd()) {
                c.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor);
            } else {
                c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
            }
        }
        eraseSelection(c);
        return;
    }
    QPlainTextEdit::keyPressEvent(e);
}

// cursorForPosition snaps to an insertion point even in the empty margin.
// A pointer gesture must hit an actual printed character to offer its link.
int ManuscriptEditor::characterUnderPointer(const QPoint &point) const
{
    if (tableCursorAt(point)) {
        const auto hit = tableCursorAt(point, true);
        return hit ? hit->position() : -1;
    }
    const auto cursor = cursorForPosition(point);
    const QRect caret = cursorRect(cursor);
    if (point.y() < caret.top() || point.y() > caret.bottom()) return -1;
    const auto line = cursor.block().layout()->lineForTextPosition(cursor.positionInBlock());
    if (!line.isValid()) return -1;
    const qreal x = point.x() - caret.left() + line.cursorToX(cursor.positionInBlock());
    const auto bounds = line.naturalTextRect();
    if (x < bounds.left() || x >= bounds.right()) return -1;
    return cursor.block().position() + line.xToCursor(x, QTextLine::CursorOnCharacter);
}

void ManuscriptEditor::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (!showManuscriptMarkup_ && event->button() == Qt::LeftButton && event->modifiers() == Qt::NoModifier && !rows_) {
        const int position = characterUnderPointer(event->position().toPoint());
        if (position >= 0) {
            if (const auto target = tableCursorAt(event->position().toPoint(), true)) {
                const auto grid = tableAt(target->block());
                const auto& layout = grid->parsed.layout;
                auto pos = layout.position(target->blockNumber() - grid->firstBlock, target->positionInBlock());
                const auto cell = PrettyText::analyze(grid->parsed.table.rows[pos.row][pos.column], false);
                QTextDocument local;
                ManuscriptText::load(&local, cell.words);
                QTextCursor atWord(&local);
                atWord.setPosition(cell.visibleOffset(pos.offset));
                const auto word = WordSelection::atCharacter(atWord);
                auto source = [&](int v) {
                    pos.offset = cell.caretAfter(v);
                    const auto point = layout.source(pos);
                    return document()->findBlockByNumber(grid->firstBlock + point.line).position() + point.offset;
                };
                auto selection = at(source(word.anchor()));
                selection.setPosition(source(word.position()), QTextCursor::KeepAnchor);
                setTextCursor(selection);
                event->accept();
                return;
            }
            QPlainTextEdit::mouseDoubleClickEvent(event);
            setTextCursor(WordSelection::atCharacter(at(position)));
            return;
        }
    }
    QPlainTextEdit::mouseDoubleClickEvent(event);
}

void ManuscriptEditor::contextMenuEvent(QContextMenuEvent *event)
{
    if (showManuscriptMarkup_) {
        QPlainTextEdit::contextMenuEvent(event);
        return;
    }
    QMenu menu(this);
    const bool keyboard = event->reason() == QContextMenuEvent::Keyboard;
    const int pos = keyboard ? (virtualRows() ? -1 : textCursor().position())
                             : characterUnderPointer(event->pos());
    if (pos >= 0) {
        const auto block = document()->findBlock(pos);
        const auto link = ManuscriptLinks::at(ManuscriptText::blockText(block), pos - block.position(), keyboard);
        if (!link.isEmpty())
            menu.addAction(tr("&Open Link"), this, [this, link] { ManuscriptLinks::open(link, this); });
    }
    if (spellingMenu && pos >= 0)
        spellingMenu(&menu, pos);
    if (!menu.isEmpty())
        menu.addSeparator();
    auto *undoAction = menu.addAction(tr("Undo"), this, &ManuscriptEditor::undo);
    undoAction->setEnabled(document()->isUndoAvailable());
    auto *redoAction = menu.addAction(tr("Redo"), this, &ManuscriptEditor::redo);
    redoAction->setEnabled(document()->isRedoAvailable());
    menu.addSeparator();
    auto *cutAction = menu.addAction(tr("Cut"), this, &ManuscriptEditor::cut);
    cutAction->setEnabled(textCursor().hasSelection() && !isReadOnly());
    auto *copyAction = menu.addAction(tr("Copy"), this, &QPlainTextEdit::copy);
    copyAction->setEnabled(textCursor().hasSelection());
    auto *pasteAction = menu.addAction(tr("Paste"), this, &QPlainTextEdit::paste);
    pasteAction->setEnabled(canPaste() && !isReadOnly());
    menu.addSeparator();
    menu.addAction(tr("Select All"), this, &QPlainTextEdit::selectAll);
    menu.exec(event->globalPos());
}

void ManuscriptEditor::rememberListContext()
{
    if (model_->isGeneric() && suspendedLists_.lines.isEmpty())
        suspendedLists_ = GenericList::wholeDocument(document());
}

void ManuscriptEditor::setSmartLists(bool body, bool headings)
{
    if ((smartLists_ && !body) || (numberHeadings_ && !headings))
        rememberListContext();
    smartLists_ = body;
    numberHeadings_ = headings;
    if (!body || (!headings && proposalBlock_.isValid() && PrettyText::heading(proposalBlock_.text())))
        clearProposal();
}

void ManuscriptEditor::recalculateLists(bool wholeDocument)
{
    if (!smartLists_ || showManuscriptMarkup_ || isReadOnly() || !model_->isGeneric()) return;
    if (suspendedLists_.lines.isEmpty()) return; // Visible jumps on open are deliberate starts.
    finishTyping();
    QScopedValueRollback<bool> editing(editing_, true);
    auto caret = textCursor();
    caret.beginEditBlock();
    GenericList::recalculate(document(), suspendedLists_, numberHeadings_, wholeDocument ? QTextBlock{} : caret.block());
    caret.endEditBlock();
    setTextCursor(caret);
    if (wholeDocument) suspendedLists_ = {};
}
