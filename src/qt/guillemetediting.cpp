#include "manuscripteditor.h"
#include "manuscripttext.h"
#include "prettytext.h"
#include "genericlist.h"
#include <algorithm>
#include <QScopedValueRollback>
#include <QTextLayout>

// The Crumb parser owns the collection prefix, the numbered header and genre
// fields. Adding delimiters there would change their stored identity.
int ManuscriptEditor::emphasisStart(const QTextBlock& block) const
{
    if (model().isGeneric())
        return 0;
    const auto& record = model().record(block.blockNumber());
    if (record.valid)
        return record.bodyStart;
    if (block.blockNumber() == 0 && record.hasWorkSeparator)
        return int(block.text().indexOf(QStringLiteral("//"))) + 2;
    return 0;
}

ManuscriptEditor::EmphasisState ManuscriptEditor::emphasisState(int bits) const
{
    const auto cursor = textCursor();
    if (showManuscriptMarkup_)
        return {};
    if (const auto cell = tableEmphasisState(bits)) return *cell;
    if (!cursor.hasSelection()) {
        if (cursor.positionInBlock() < emphasisStart(cursor.block()))
            return {};
        if (typingMask_ >= 0)
            return {typingMask_ & bits, 0};
        const auto text = cursor.block().text();
        if (!text.contains(u'«') && !text.contains(u'‹'))
            return {};
        const auto line = PrettyText::analyze(text, model().isGeneric());
        return {line.styleAtCaret(cursor.positionInBlock()) & bits, 0};
    }
    EmphasisState result;
    for (auto b = document()->findBlock(cursor.selectionStart());
        b.isValid() && b.position() < cursor.selectionEnd(); b = b.next()) {
        const auto p = PrettyText::analyze(b.text(), model().isGeneric());
        const int start = p.visibleOffset(cursor.selectionStart() - b.position()),
                  end = p.visibleOffset(cursor.selectionEnd() - b.position());
        const int editable = emphasisStart(b);
        for (int i = start; i < end; ++i) {
            if (p.source[i] < editable || p.insideFootnote(p.source[i]))
                continue;
            result.present |= p.styles[i] & bits;
            result.absent |= ~p.styles[i] & bits;
            if ((result.present & result.absent) == bits) return result;
        }
    }
    return result;
}

void ManuscriptEditor::toggleGuillemets()
{
    toggleEmphasis(PrettyText::Italic);
}

void ManuscriptEditor::toggleEmphasis(int bit)
{
    if (showManuscriptMarkup_ || isReadOnly())
        return;
    if (toggleTableEmphasis(bit)) return;
    finishTyping();
    auto caret = textCursor();
    if (!caret.hasSelection()) {
        const auto line = PrettyText::analyze(caret.block().text(), model().isGeneric());
        const int offset = caret.positionInBlock();
        if (line.horizontal || offset < emphasisStart(caret.block())
            || (offset && line.insideFootnote(offset - 1) && line.insideFootnote(offset)))
            return;
        if (typingMask_ < 0)
            typingMask_ = line.styleAtCaret(offset);
        typingMask_ ^= bit;
        return;
    }
    const bool add = emphasisState(bit).checkState(bit) != Qt::Checked;
    const bool reverse = caret.position() < caret.anchor();
    const auto first = document()->findBlock(caret.selectionStart()),
               last = document()->findBlock(caret.selectionEnd());
    const int left = caret.selectionStart() - first.position(), right = caret.selectionEnd() - last.position();
    int newLeft = left, newRight = right;
    QScopedValueRollback<bool> guard(editing_, true);
    caret.beginEditBlock();
    for (auto b = last; b.isValid(); b = b.previous()) {
        const auto original = ManuscriptText::blockText(b);
        const auto parsed = PrettyText::analyze(original, model().isGeneric());
        const int start = b == first ? parsed.visibleOffset(left) : 0;
        const int end = b == last ? parsed.visibleOffset(right) : int(parsed.words.size());
        if (end > start) {
            auto styles = parsed.styles;
            const int editable = emphasisStart(b);
            for (int i = start; i < end; ++i) {
                if (parsed.source[i] >= editable && !parsed.insideFootnote(parsed.source[i]))
                    styles[i] = add ? (styles[i] | bit) : (styles[i] & ~bit);
            }
            const auto line = parsed.restyled(original, styles);
            ManuscriptText::updateBlock(b, original, line);
            const auto updated = PrettyText::analyze(line, model().isGeneric());
            if (b == first)
                newLeft = updated.source.value(start, int(line.size()));
            if (b == last)
                newRight = updated.source.value(end - 1) + 1;
        }
        if (b == first)
            break;
    }
    caret.endEditBlock();
    caret.setPosition((reverse ? last.position() + newRight : first.position() + newLeft));
    caret.setPosition((reverse ? first.position() + newLeft : last.position() + newRight), QTextCursor::KeepAnchor);
    setTextCursor(caret);
}

bool ManuscriptEditor::insertWithEmphasis(QTextCursor& c, const QString& text)
{
    if (typingMask_ < 0 || c.hasSelection() || text.isEmpty() || text.contains(u'\n'))
        return false;
    const auto block = c.block();
    const int offset = c.positionInBlock();
    const auto original = ManuscriptText::blockText(block);
    const auto parsed = PrettyText::analyze(original, model().isGeneric());
    if (parsed.styleAtCaret(offset) == typingMask_ || offset < emphasisStart(block))
        return false;
    const int target = parsed.visibleOffset(offset) + int(text.size());
    const auto replacement = parsed.replace(original, offset, offset, text, typingMask_);
    ManuscriptText::updateBlock(block, original, replacement);
    const auto revised = PrettyText::analyze(replacement, model().isGeneric());
    c.setPosition(block.position() + revised.source.value(target - 1, int(replacement.size()) - 1) + 1);
    return true;
}

void ManuscriptEditor::clearProposal()
{
    proposalBlock_ = {};
    tableProposalAt_ = {};
    proposalInsertedBlock_ = false;
    proposal_.clear();
    priorList_ = {};
    viewport()->update();
}

void ManuscriptEditor::setProposal(const QTextBlock& block, const QString& value)
{
    proposalBlock_ = block;
    proposal_ = value;
    viewport()->update();
}

void ManuscriptEditor::surroundNewTitle(QTextBlock block)
{
    if (spacing_.titles.enabled[TitleSpacing::BlankAfter]) {
        QTextCursor after(block);
        after.movePosition(QTextCursor::EndOfBlock);
        after.insertBlock();
    }
    const auto previous = block.previous();
    const bool sharedBlank = previous.isValid() && previous.text().trimmed().isEmpty()
        && previous.previous().isValid() && PrettyText::heading(previous.previous().text());
    if (spacing_.titles.enabled[TitleSpacing::BlankBefore] && !sharedBlank) {
        QTextCursor before(block);
        before.insertBlock();
    }
}

void ManuscriptEditor::applyHeading(int style)
{
    if (showManuscriptMarkup_ || isReadOnly() || !model().isGeneric() || style < -1 || style > 5
        || tableAtCaret() || (rows_ ? !style : onRule()))
        return;
    finishTyping();
    const int virtualLines = rows_;
    auto caret = textCursor();
    const auto text = virtualLines ? QString() : caret.block().text();
    const int prior = PrettyText::heading(text);
    if (prior == style) {
        if (!style)
            clearProposal();
        return;
    }
    auto view = document()->isUndoRedoEnabled() ? std::make_unique<EditViewUndoItem>(*this) : nullptr;
    clearVirtual();
    clearProposal();
    QScopedValueRollback<bool> guard(editing_, true);
    QTextCursor edit(caret.block());
    edit.beginEditBlock();
    if (virtualLines) {
        edit.movePosition(QTextCursor::End);
        ManuscriptText::insert(edit, QString(virtualLines, u'\n'));
        caret = edit;
    }
    const auto block = edit.block();
    auto prefix = PrettyText::prefix(style);
    const int oldPrefix = PrettyText::prefixSize(prior);
    int consumed = oldPrefix;
    QString suggestion;
    if (style && smartLists_ && numberHeadings_) {
        const auto typed = GenericList::decimalLabel(QStringView(text).mid(oldPrefix));
        const auto next = GenericList::headingNumber(block, style);
        if (text.size() == oldPrefix) {
            suggestion = next;
        } else if (typed.isEmpty()) {
            prefix += next;
        } else if (prior && qMax(1, prior) != qMax(1, style) && !next.isEmpty()) {
            // Moving an already numbered heading into a new sibling sequence.
            // A newly styled line with an explicit number keeps the author's value.
            consumed += int(typed.size()) + 1;
            if (text.mid(consumed, 1) == u" ") ++consumed;
            prefix += next;
        }
    }
    const bool selected = caret.hasSelection();
    auto membership = GenericList::beforeEdit(edit, {}, smartLists_ && numberHeadings_, style ? style : prior);
    edit.setPosition(block.position() + consumed, QTextCursor::KeepAnchor);
    ManuscriptText::insert(edit, prefix);
    if (!prior && style) {
        // Adding a block at end of the title must leave the caret there,
        // even when the title has no wording beyond its prefix.
        caret.setKeepPositionOnInsert(true);
        surroundNewTitle(edit.block());
        caret.setKeepPositionOnInsert(false);
        if (!selected)
            caret.clearSelection();
        membership.edited = caret.block();
    }
    if (suggestion.isEmpty()) {
        GenericList::recalculate(document(), membership, numberHeadings_);
    } else {
        setProposal(caret.block(), suggestion);
        priorList_ = membership;
    }
    if (view) {
        view->saveSelection(caret);
        document()->appendUndoItem(view.release());
    }
    edit.endEditBlock();
    setTextCursor(caret);
}

bool ManuscriptEditor::onRule() const
{
    const auto block = textCursor().block();
    return model().isGeneric() && block.length() == PrettyText::rule().size() + 1 && PrettyText::isRule(block.text());
}

void ManuscriptEditor::changeRule(bool insert)
{
    if (showManuscriptMarkup_ || isReadOnly() || !model().isGeneric()
        || tableAtCaret() || (insert && titleSpacingSide(textCursor().block()) >= 0))
        return;
    finishTyping();
    clearProposal();
    auto c = textCursor();
    c.clearSelection();
    const auto block = c.block();
    const auto text = block.text();
    const bool rule = PrettyText::isRule(text);
    if (!insert && !rule)
        return;
    QScopedValueRollback<bool> guard(editing_, true);
    c.beginEditBlock();
    if (!insert) {
        c.movePosition(QTextCursor::StartOfBlock);
        if (block.next().isValid())
            c.movePosition(QTextCursor::NextBlock, QTextCursor::KeepAnchor);
        else {
            c.movePosition(QTextCursor::EndOfBlock);
            c.setPosition(qMax(0, block.position() - 1), QTextCursor::KeepAnchor);
        }
        c.removeSelectedText();
    } else if (std::all_of(text.cbegin(), text.cend(), [](QChar ch) { return ch == u' ' || ch == u'\t'; })) {
        c.movePosition(QTextCursor::StartOfBlock);
        c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        c.insertText(PrettyText::rule());
    } else {
        blockBoundingRect(block);
        auto* layout = block.layout();
        const bool after = rule || !layout->lineCount()
            || layout->lineForTextPosition(c.positionInBlock()).lineNumber() == layout->lineCount() - 1;
        c.movePosition(after ? QTextCursor::EndOfBlock : QTextCursor::StartOfBlock);
        if (after) {
            c.insertBlock();
            c.insertText(PrettyText::rule());
        } else {
            c.insertText(PrettyText::rule());
            c.insertBlock();
            c.movePosition(QTextCursor::PreviousBlock);
        }
    }
    c.endEditBlock();
    if (insert)
        c.movePosition(QTextCursor::StartOfBlock);
    setTextCursor(c);
}

QString ManuscriptEditor::selectionText(const QTextCursor &cursor) const
{
    bool inTable = false;
    const auto text = tableSelectionText(cursor, &inTable);
    return inTable ? text : ManuscriptText::selectedText(cursor);
}
