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

Qt::CheckState ManuscriptEditor::emphasisState(int bit) const
{
    const auto cursor = textCursor();
    if (showManuscriptMarkup_ || literalGuillemets_)
        return Qt::Unchecked;
    if (!cursor.hasSelection()) {
        if (cursor.positionInBlock() < emphasisStart(cursor.block()))
            return Qt::Unchecked;
        if (typingMask_ >= 0)
            return (typingMask_ & bit) ? Qt::Checked : Qt::Unchecked;
        const auto text = cursor.block().text();
        if (!text.contains(u'«') && !text.contains(u'‹'))
            return Qt::Unchecked;
        const auto line = PrettyText::analyze(text, model().isGeneric());
        return (line.styleAtCaret(cursor.positionInBlock()) & bit) ? Qt::Checked : Qt::Unchecked;
    }
    bool yes = false, no = false;
    for (auto b = document()->findBlock(cursor.selectionStart());
        b.isValid() && b.position() < cursor.selectionEnd(); b = b.next()) {
        const auto p = PrettyText::analyze(b.text(), model().isGeneric(), literalGuillemets_);
        const int start = p.visibleOffset(cursor.selectionStart() - b.position()),
                  end = p.visibleOffset(cursor.selectionEnd() - b.position());
        const int editable = emphasisStart(b);
        for (int i = start; i < end; ++i) {
            if (p.source[i] < editable || p.insideFootnote(p.source[i]))
                continue;
            if (p.styles[i] & bit)
                yes = true;
            else
                no = true;
            if (yes && no)
                return Qt::PartiallyChecked;
        }
    }
    return yes ? Qt::Checked : Qt::Unchecked;
}

void ManuscriptEditor::toggleGuillemets()
{
    toggleEmphasis(PrettyText::Italic);
}

void ManuscriptEditor::toggleEmphasis(int bit)
{
    if (showManuscriptMarkup_ || isReadOnly() || literalGuillemets_)
        return;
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
    const bool add = emphasisState(bit) != Qt::Checked;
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
    const auto parsed = PrettyText::analyze(original, model().isGeneric(), literalGuillemets_);
    if (parsed.styleAtCaret(offset) == typingMask_ || offset < emphasisStart(block))
        return false;
    const int target = parsed.visibleOffset(offset) + int(text.size());
    const auto replacement = parsed.replace(original, offset, offset, text, typingMask_);
    ManuscriptText::updateBlock(block, original, replacement);
    const auto revised = PrettyText::analyze(replacement, model().isGeneric(), literalGuillemets_);
    c.setPosition(block.position() + revised.source.value(target - 1, int(replacement.size()) - 1) + 1);
    return true;
}

void ManuscriptEditor::clearProposal()
{
    pendingHeading_ = 0;
    proposalBlock_ = {};
    proposalInsertedBlock_ = false;
    proposal_.clear();
    priorList_ = {};
    viewport()->update();
}

void ManuscriptEditor::setProposal(const QTextBlock& block, const QString& value, int style)
{
    proposalBlock_ = block;
    proposal_ = value;
    pendingHeading_ = style;
    viewport()->update();
}

void ManuscriptEditor::surroundNewTitle(QTextBlock block)
{
    const auto original = block.blockFormat();
    if (spacing_.enabled[TitleSpacing::BlankAfter]) {
        auto afterFormat = original;
        afterFormat.setProperty(TitleSpacing::blockSideProperty, TitleSpacing::BlankAfter);
        QTextCursor after(block);
        after.movePosition(QTextCursor::EndOfBlock);
        after.insertBlock(afterFormat);
    }
    if (spacing_.enabled[TitleSpacing::BlankBefore]) {
        QTextCursor before(block);
        before.insertBlock(original);
        before.movePosition(QTextCursor::PreviousBlock);
        auto beforeFormat = original;
        beforeFormat.setProperty(TitleSpacing::blockSideProperty, TitleSpacing::BlankBefore);
        before.setBlockFormat(beforeFormat);
    }
}

void ManuscriptEditor::applyHeading(int style)
{
    if (showManuscriptMarkup_ || isReadOnly() || !model().isGeneric() || style < -1 || style > 5 || onRule())
        return;
    finishTyping();
    clearVirtual();
    auto caret = textCursor();
    const auto block = caret.block();
    const auto text = block.text();
    if (text.isEmpty()) {
        if (!style)
            clearProposal();
        else {
            setProposal(block, smartLists_ && numberHeadings_ ? GenericList::headingNumber(block, style) : QString(), style);
            priorList_ = GenericList::beforeEdit(caret, {}, smartLists_ && numberHeadings_, style);
        }
        return;
    }
    const int prior = PrettyText::heading(text);
    if (prior == style)
        return;
    QScopedValueRollback<bool> guard(editing_, true);
    auto prefix = PrettyText::prefix(style);
    const int oldPrefix = PrettyText::prefixSize(prior);
    int consumed = oldPrefix;
    if (style && smartLists_ && numberHeadings_) {
        const auto typed = GenericList::decimalLabel(QStringView(text).mid(oldPrefix));
        const auto next = GenericList::headingNumber(block, style);
        if (typed.isEmpty()) {
            prefix += next;
        } else if (prior && qMax(1, prior) != qMax(1, style) && !next.isEmpty()) {
            // Moving an already numbered heading into a new sibling sequence.
            // A newly styled line with an explicit number keeps the author's value.
            consumed += int(typed.size()) + 1;
            if (text.mid(consumed, 1) == u" ") ++consumed;
            prefix += next;
        }
    }
    QTextCursor edit(block);
    edit.beginEditBlock();
    auto membership = GenericList::beforeEdit(edit, {}, smartLists_ && numberHeadings_, style ? style : prior);
    edit.setPosition(block.position() + consumed, QTextCursor::KeepAnchor);
    ManuscriptText::insert(edit, prefix);
    if (!prior && style)
        surroundNewTitle(edit.block());
    GenericList::recalculate(document(), membership, numberHeadings_);
    edit.endEditBlock();
    setTextCursor(caret);
}

bool ManuscriptEditor::onRule() const
{
    return model().isGeneric() && PrettyText::isRule(textCursor().block().text());
}

void ManuscriptEditor::changeRule(bool insert)
{
    if (showManuscriptMarkup_ || isReadOnly() || !model().isGeneric())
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

QString ManuscriptEditor::selectionText() const
{
    return ManuscriptText::selectedText(textCursor());
}
