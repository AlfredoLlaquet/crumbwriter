#include "manuscripteditor.h"
#include "committedpunctuation.h"
#include "manuscripttext.h"
#include "prettytext.h"

#include <QScopedValueRollback>
#include <QTextBoundaryFinder>

namespace {
using PrettyTable::Position;
using Located = ManuscriptEditor::LocatedTable;

int lastBlock(const Located& grid)
{
    return grid.firstBlock + int(grid.parsed.layout.lines.size()) - 1;
}

int gridEnd(const QTextDocument* document, const Located& grid)
{
    const auto block = document->findBlockByNumber(lastBlock(grid));
    return block.position() + block.length() - 1;
}

Position cellAt(const Located& grid, const QTextCursor& cursor)
{
    return grid.parsed.layout.position(cursor.blockNumber() - grid.firstBlock, cursor.positionInBlock());
}

int documentPosition(const QTextDocument* document, const Located& grid, Position pos)
{
    const auto target = grid.parsed.layout.source(pos);
    return document->findBlockByNumber(grid.firstBlock + target.line).position() + target.offset;
}

int stringPosition(const QStringList& lines, PrettyTable::Source pos)
{
    int result = pos.offset;
    for (int i = 0; i < pos.line; ++i) result += int(lines[i].size()) + 1;
    return result;
}

QString rawRange(const QTextCursor& cursor)
{
    const int first = cursor.selectionStart(), last = cursor.selectionEnd();
    QString text;
    auto block = cursor.document()->findBlock(first);
    for (; block.isValid() && block.position() <= last; block = block.next()) {
        if (block.position() > first) text += u'\n';
        int left = qMax(0, first - block.position());
        int right = qMin(block.length() - 1, last - block.position());
        text += ManuscriptText::blockText(block).mid(left, right - left);
    }
    return text;
}

int nextStop(const QString& text, int offset, bool backwards, bool word)
{
    if (word) {
        QTextDocument doc;
        ManuscriptText::load(&doc, text);
        QTextCursor cursor(&doc);
        cursor.setPosition(offset);
        cursor.movePosition(backwards ? QTextCursor::PreviousWord : QTextCursor::NextWord);
        return cursor.position();
    }
    QTextBoundaryFinder boundary(QTextBoundaryFinder::Grapheme, text);
    boundary.setPosition(offset);
    const int next = backwards ? boundary.toPreviousBoundary() : boundary.toNextBoundary();
    return next < 0 ? (backwards ? 0 : int(text.size())) : int(next);
}

// A cell owns its emphasis even when its text wraps over several physical
// rows. Work in that logical text and put the caret back after a visible
// character. The same Pretty Text rewrite is used for ordinary prose.
QString replaceCellText(const QString& original, int first, int last, const QString& insertion,
                        int typingStyle, int& caret)
{
    if (typingStyle <= 0 && !PrettyText::hasPresentation(original, false)) {
        caret = first + int(insertion.size());
        return original.left(first) + insertion + original.mid(last);
    }
    const auto parsed = PrettyText::analyze(original, false);
    const int left = parsed.visibleOffset(first);
    const int inherited = last > first && left < parsed.styles.size()
        ? parsed.styles[left] : parsed.styleAtCaret(first);
    const int style = typingStyle < 0 ? inherited : typingStyle;
    const auto result = parsed.replace(original, first, last, insertion, style);
    caret = PrettyText::analyze(result, false).caretAfter(left + int(insertion.size()));
    return result;
}

bool before(Position a, Position b)
{
    return a.row < b.row || (a.row == b.row && (a.column < b.column ||
        (a.column == b.column && a.offset < b.offset)));
}

bool sameCell(Position a, Position b) { return a.row == b.row && a.column == b.column; }

bool bottom(QStringView text)
{
    return !text.isEmpty() && (text.front() == u'└' || text.front() == u'┗' || text.front() == u'╚');
}

}

std::optional<ManuscriptEditor::LocatedTable> ManuscriptEditor::tableAt(const QTextBlock& block) const
{
    if (!block.isValid() || !model_ || !model_->isGeneric()) return {};
    const int number = block.blockNumber();
    auto found = tableCache_.upperBound(number);
    if (found != tableCache_.cbegin()) {
        --found;
        if (number <= lastBlock(found.value())) return found.value();
    }
    if (!PrettyTable::isFrameLine(block.text())) return {};
    auto first = block;
    while (!PrettyTable::isOpening(first.text())) {
        first = first.previous();
        if (!first.isValid() || !PrettyTable::isFrameLine(first.text()) || bottom(first.text())) return {};
    }
    QStringList text;
    for (auto line = first; line.isValid(); line = line.next()) {
        const auto value = ManuscriptText::blockText(line);
        if (!PrettyTable::isFrameLine(value) || (line != first && PrettyTable::isOpening(value))) break;
        text.append(value);
        if (bottom(value)) break;
    }
    auto parsed = PrettyTable::parse(text);
    if (!parsed) return {};
    LocatedTable result{first.blockNumber(), std::move(*parsed)};
    tableCache_.insert(result.firstBlock, result);
    return number <= lastBlock(result) ? std::optional<LocatedTable>(result) : std::nullopt;
}

bool ManuscriptEditor::isTableBlock(const QTextBlock& block) const { return tableAt(block).has_value(); }
bool ManuscriptEditor::tableAtCaret() const { return !rows_ && isTableBlock(textCursor().block()); }

void ManuscriptEditor::repairTables(bool opening)
{
    if (!model_->isGeneric()) return;
    QTextCursor transaction(document());
    bool repairing = false;
    for (auto block = document()->begin(); block.isValid();) {
        if (!PrettyTable::isOpening(block.text())) { block = block.next(); continue; }
        auto grid = tableAt(block);
        if (!grid) { block = block.next(); continue; }
        const auto following = document()->findBlockByNumber(lastBlock(*grid)).next();
        if (grid->parsed.repaired) {
            if (!repairing) { transaction.beginEditBlock(); repairing = true; }
            QTextCursor edit(block);
            edit.setPosition(gridEnd(document(), *grid), QTextCursor::KeepAnchor);
            ManuscriptText::insert(edit, grid->parsed.table.render().lines.join(u'\n'));
        }
        block = following;
    }
    if (repairing) {
        transaction.endEditBlock();
        if (opening) document()->clearUndoRedoStacks();
        if (onPasteRefused) onPasteRefused(tr("The table borders and spacing have been repaired."));
    }
}

void ManuscriptEditor::replaceTableRange(int start, int end, const QString& source, int caretOffset, int anchorOffset,
                                         const TableState* newTable)
{
    if (isReadOnly()) return;
    finishTyping();
    clearProposal();
    clearAlignment();
    auto edit = at(start);
    edit.setPosition(clampPosition(end), QTextCursor::KeepAnchor);
    const auto old = rawRange(edit);
    int prefix = 0, suffix = 0;
    const int shared = int(qMin(old.size(), source.size()));
    while (prefix < shared && old[prefix] == source[prefix]) ++prefix;
    if (prefix > 0 && prefix < old.size() && old[prefix - 1].isHighSurrogate()) --prefix;
    while (suffix < shared - prefix && old[old.size() - suffix - 1] == source[source.size() - suffix - 1]) ++suffix;
    if (suffix && old[old.size() - suffix].isLowSurrogate()) --suffix;
    std::unique_ptr<EditViewUndoItem> view;
    if (document()->isUndoRedoEnabled()) {
        auto previous = tableAt(document()->findBlock(start));
        if (!previous && start < end) previous = tableAt(document()->findBlock(start + 1));
        const bool coversGrid = previous && !previous->parsed.repaired &&
            start <= document()->findBlockByNumber(previous->firstBlock).position() && end >= gridEnd(document(), *previous);
        const bool cellsChanged = newTable && coversGrid && newTable->table.rows != previous->parsed.table.rows;
        if (old != source || cellsChanged) {
            view = std::make_unique<EditViewUndoItem>(*this);
            if (coversGrid) view->oldTable = TableState{previous->firstBlock, previous->parsed.table};
            if (newTable) view->newTable = *newTable;
        }
    }
    QScopedValueRollback<bool> editing(editing_, true);
    clearVirtual();
    edit.beginEditBlock();
    if (old != source) {
        edit.setPosition(start + prefix);
        edit.setPosition(end - suffix, QTextCursor::KeepAnchor);
        ManuscriptText::insert(edit, source.mid(prefix, source.size() - prefix - suffix));
    }
    auto caret = at(start + anchorOffset);
    caret.setPosition(clampPosition(start + caretOffset), QTextCursor::KeepAnchor);
    if (view) {
        view->saveSelection(caret);
        document()->appendUndoItem(view.release());
    }
    edit.endEditBlock();
    setTextCursor(caret);
    ensureCursorVisible();
}

void ManuscriptEditor::replaceTableSource(int start, int end, const QString& source, int caretOffset)
{
    replaceTableRange(start, end, source, caretOffset, caretOffset);
}

void ManuscriptEditor::writeTable(int start, int end, const PrettyTable::Table& table, Position caret,
                                  const QString& beforeText, const QString& afterText, Position anchor)
{
    if (isReadOnly() || !model_->isGeneric()) return;
    auto layout = table.render();
    const int position = int(beforeText.size()) + stringPosition(layout.lines, layout.source(caret));
    const int selection = anchor.valid()
        ? int(beforeText.size()) + stringPosition(layout.lines, layout.source(anchor)) : position;
    const auto source = beforeText + layout.lines.join(u'\n') + afterText;
    const TableState state{document()->findBlock(start).blockNumber() + int(beforeText.count(u'\n')), table};
    replaceTableRange(start, end, source, position, selection, &state);
    tableCache_.insert(state.firstBlock, {state.firstBlock, {table, std::move(layout), false}});
}

QString ManuscriptEditor::tableSelectionText(const QTextCursor& cursor, bool* inside) const
{
    *inside = false;
    if (!cursor.hasSelection() || showManuscriptMarkup_) return {};
    const auto grid = tableAt(cursor.block());
    if (!grid) return {};
    auto other = at(cursor.anchor());
    if (other.blockNumber() < grid->firstBlock || other.blockNumber() > lastBlock(*grid)) return {};
    *inside = true;
    if (cursor.selectionStart() == document()->findBlockByNumber(grid->firstBlock).position() &&
        cursor.selectionEnd() == gridEnd(document(), *grid)) return rawRange(cursor);
    auto a = cellAt(*grid, cursor), b = cellAt(*grid, other);
    if (before(b, a)) std::swap(a, b);
    const auto& table = grid->parsed.table;
    const int cols = int(table.widths.size());
    QStringList parts;
    for (int i = a.row * cols + a.column; i <= b.row * cols + b.column; ++i) {
        const int row = i / cols, col = i % cols;
        const auto& cell = table.rows[row][col];
        const int begin = (row == a.row && col == a.column) ? a.offset : 0;
        const int end = (row == b.row && col == b.column) ? b.offset : int(cell.size());
        const auto visible = PrettyText::analyze(cell, false);
        const int from = visible.visibleOffset(begin), to = visible.visibleOffset(end);
        parts.append(visible.words.mid(from, to - from));
    }
    return parts.join(u'\n');
}

bool ManuscriptEditor::pasteTable(const QString& text)
{
    if (isReadOnly() || showManuscriptMarkup_ || !model_->isGeneric() || !PrettyTable::isOpening(text)) return false;
    const auto cursor = textCursor();
    int start = cursor.selectionStart(), end = cursor.selectionEnd();
    if (!rows_) {
        for (const int pos : {start, end}) {
            const auto existing = tableAt(document()->findBlock(pos));
            if (existing && (start > document()->findBlockByNumber(existing->firstBlock).position() ||
                             end < gridEnd(document(), *existing))) return false;
        }
    }
    QString source = text;
    source.replace(QStringLiteral("\r\n"), QStringLiteral("\n")).replace(u'\r', u'\n');
    const auto lines = source.split(u'\n');
    const auto parsed = PrettyTable::parse(lines);
    if (!parsed) return false;
    const int consumed = int(parsed->layout.lines.size());
    for (int i = consumed; i < lines.size(); ++i)
        if (!lines[i].isEmpty()) return false;
    QString before;
    if (rows_) {
        start = end = document()->characterCount() - 1;
        before = QString(rows_, u'\n');
    } else if (!at(start).atBlockStart()) {
        before = u'\n';
    }
    const int breaks = int(lines.size()) - consumed;
    QString after(qMax(breaks, at(end).atBlockEnd() ? 0 : 1), u'\n');
    const auto removed = removedSelection(cursor);
    writeTable(start, end, parsed->table, {0, 0, 0}, before, after);
    copyRemovedText(removed);
    if (parsed->repaired && onPasteRefused) onPasteRefused(tr("The table borders and spacing have been repaired."));
    return true;
}

bool ManuscriptEditor::editTableSelection(const QTextCursor& cursor, const QString& input, Input kind,
                                          QString* pasteReason, bool explicitList, bool copyRemoval)
{
    if (showManuscriptMarkup_ || rows_ || !model_->isGeneric()) return false;
    auto grid = tableAt(cursor.block());
    if (!grid && cursor.hasSelection()) grid = tableAt(document()->findBlock(cursor.anchor()));
    if (!grid) return false;
    const int first = document()->findBlockByNumber(grid->firstBlock).position();
    const int end = gridEnd(document(), *grid);
    if (cursor.hasSelection() && cursor.selectionStart() <= first && cursor.selectionEnd() >= end)
        return false; // A selection that covers a whole table is an ordinary manuscript range.
    if (isReadOnly()) return true;
    if (cursor.selectionStart() < first || cursor.selectionEnd() > end) {
        if (onPasteRefused) onPasteRefused(tr("Select the whole table, or edit the text inside its cells."));
        return true;
    }
    if (!allowsWritingInput(cursor, input, false, pasteReason)) return true;

    auto a = cellAt(*grid, cursor), b = cellAt(*grid, at(cursor.anchor()));
    if (before(b, a)) std::swap(a, b);
    auto table = grid->parsed.table;
    const int cols = int(table.widths.size());
    const QString removed = copyRemoval && copyDeleted_ && cursor.hasSelection() ? selectionText(cursor) : QString();
    QString insertion = input;
    insertion.replace(QStringLiteral("\r\n"), QStringLiteral("\n")).replace(u'\r', u'\n').replace(u'\t', u' ');
    const bool enter = kind == Input::Typed && input == u"\n";
    QString nextProposal, error;
    Position destination = a;
    if (!sameCell(a, b)) {
        const int lo = a.row * cols + a.column, hi = b.row * cols + b.column;
        for (int i = lo; i <= hi; ++i) {
            const int r = i / cols, c = i % cols;
            const auto& original = table.rows[r][c];
            const int from = i == lo ? a.offset : 0;
            const int to = i == hi ? b.offset : int(original.size());
            int caret;
            const auto kept = replaceCellText(original, from, to, i == lo ? insertion : QString(), -1, caret);
            if (i == lo) destination.offset = caret;
            if (!table.setCell(r, c, kept, &error)) break;
        }
    } else {
        const QString original = table.rows[a.row][a.column];
        if (kind == Input::Typed && input.isEmpty() && a.offset == b.offset && !explicitList) return true;
        if (kind == Input::Typed && overwriteMode() && a.offset == b.offset && !enter && !explicitList) {
            const auto line = PrettyText::analyze(original, false);
            int next = line.visibleOffset(a.offset);
            QTextBoundaryFinder typed(QTextBoundaryFinder::Grapheme, insertion);
            while (typed.toNextBoundary() >= 0 && next < line.words.size())
                next = nextStop(line.words, next, false, false);
            b.offset = qMax(a.offset, line.caretAfter(next));
        }
        // A temporary document contains just this column. The existing smart-list grammar
        // can therefore see earlier items in this cell or above it, including intervening
        // blank lines, without interpreting a number in a neighboring column as a sibling.
        QStringList cells;
        int cellStart = 0;
        for (int r = 0; r < table.rows.size(); ++r) {
            cells << table.rows[r][a.column];
            if (r < a.row) cellStart += int(cells.last().size()) + 1;
        }
        QTextDocument column;
        ManuscriptText::load(&column, cells.join(u'\n'));
        QTextCursor local(&column);
        local.setPosition(cellStart + a.offset);
        local.setPosition(cellStart + b.offset, QTextCursor::KeepAnchor);
        auto previous = local.block().previous();
        while (previous.isValid() && previous.text().trimmed().isEmpty()) previous = previous.previous();
        const bool empty = local.block().text().isEmpty() && !local.hasSelection();
        QString prefix;
        if ((smartLists_ || explicitList) && !local.hasSelection()) {
            if (explicitList || enter) prefix = GenericList::nextPrefix(empty ? previous : local.block(), explicitList);
            else if (empty && kind != Input::Erase && kind != Input::WholeWord &&
                     !(declinedListParagraph_ == cursor.block() && sameCell(a, declinedTableAt_))) {
                prefix = GenericList::nextPrefix(previous);
            }
        }
        if (tableProposalAt_.valid() && sameCell(a, tableProposalAt_) && a.offset == tableProposalAt_.offset) {
            if (enter && !explicitList) {
                declinedTableAt_ = a;
                declinedListParagraph_ = cursor.block();
                clearProposal();
                if (!spacing_.autoBlank) return true;
                prefix.clear();
            } else {
                if (!insertion.isEmpty() && insertion.trimmed().isEmpty() && !enter) return true;
                prefix = proposal_;
            }
        }
        if (explicitList && prefix.isEmpty()) return true;

        if (explicitList) {
            if (!empty) local.movePosition(QTextCursor::EndOfBlock);
            insertion = empty ? QString() : paragraphBreak();
            nextProposal = prefix;
        } else if (enter) {
            insertion = paragraphBreak();
            if (local.atBlockEnd()) nextProposal = prefix;
            else insertion += prefix;
        } else if (!prefix.isEmpty() && !GenericList::suppliedPrefix(insertion, prefix)) {
            insertion.prepend(prefix);
        }
        const int oldLines = original.count(u'\n') + 1;
        const QString selected = rawRange(local);
        const int newLines = oldLines - selected.count(u'\n') + insertion.count(u'\n');
        const auto membership = GenericList::beforeEdit(local, insertion, smartLists_, 0);
        const int from = local.selectionStart() - cellStart;
        const int to = local.selectionEnd() - cellStart;
        const int style = kind == Input::Typed && !enter && !explicitList ? typingMask_ : -1;
        if (style > 0 || PrettyText::hasPresentation(original, false)) {
            int caret;
            const auto revised = replaceCellText(original, from, to, insertion, style, caret);
            local.setPosition(cellStart);
            local.setPosition(cellStart + int(original.size()), QTextCursor::KeepAnchor);
            ManuscriptText::insert(local, revised);
            local.setPosition(cellStart + caret);
        } else {
            ManuscriptText::insert(local, insertion);
        }
        if (smart_ && kind == Input::Typed && !insertion.isEmpty() && !explicitList) {
            if (!tablePunctuation_) tablePunctuation_ = std::make_unique<CommittedPunctuation>();
            // A formatting rewrite can move the input past opening guillemets.
            const int start = local.position() - int(insertion.size());
            auto typed = local;
            typed.setPosition(qMax(0, start), QTextCursor::KeepAnchor);
            if (start >= 0 && rawRange(typed) == insertion)
                tablePunctuation_->feed(&column, start, insertion, false);
            else tablePunctuation_->reset();
        } else if (tablePunctuation_) tablePunctuation_->reset();
        GenericList::recalculate(&column, membership, false);
        auto block = column.begin();
        for (int r = 0; r < cells.size(); ++r) {
            const int count = r == a.row ? newLines : int(cells[r].count(u'\n')) + 1;
            if (r == a.row) destination.offset = local.position() - block.position();
            QStringList lines;
            for (int n = 0; n < count && block.isValid(); ++n, block = block.next())
                lines << ManuscriptText::blockText(block);
            const auto value = lines.join(u'\n');
            if (value != cells[r] && !table.setCell(r, a.column, value, &error)) break;
        }
    }
    if (!error.isEmpty()) {
        if (onPasteRefused) onPasteRefused(error);
        return true;
    }
    freshCell_ = {};
    writeTable(first, end, table, destination);
    if ((kind == Input::Typed && input == u"\n") || (explicitList && !nextProposal.isEmpty())) {
        freshCell_ = textCursor();
        screenRows_.clear();
        viewport()->update();
    }
    if (!nextProposal.isEmpty()) {
        setProposal(textCursor().block(), nextProposal);
        tableProposalAt_ = destination;
    }
    if (!removed.isEmpty()) copyRemovedText(removed);
    if (kind == Input::Typed && !input.isEmpty() && onTypedText) onTypedText();
    return true;
}

bool ManuscriptEditor::eraseTableCharacter(bool backward, bool word)
{
    if (rows_ || showManuscriptMarkup_) return false;
    auto c = textCursor();
    auto grid = tableAt(c.block());
    if (!grid) {
        if (c.hasSelection() || !(backward ? c.atBlockStart() : c.atBlockEnd())) return false;
        const auto adjacent = tableAt(backward ? c.block().previous() : c.block().next());
        if (!adjacent) return false;
        // Joining this prose line to the outer rail would destroy the grid.
        const auto& rows = adjacent->parsed.table.rows;
        Position edge{0, 0, 0};
        if (backward) edge = {int(rows.size()) - 1, int(rows.last().size()) - 1, int(rows.last().last().size())};
        c.setPosition(documentPosition(document(), *adjacent, edge));
        setTextCursor(c);
        return true;
    }
    if (c.hasSelection()) return editTableSelection(c, {}, Input::Erase);
    if (tableProposalAt_.valid() && backward) {
        declinedTableAt_ = tableProposalAt_;
        declinedListParagraph_ = c.block();
        clearProposal();
        return true;
    }
    auto pos = cellAt(*grid, c);
    const auto& text = grid->parsed.table.rows[pos.row][pos.column];
    const auto visible = PrettyText::analyze(text, false);
    const int wordOffset = visible.visibleOffset(pos.offset);
    const int target = nextStop(visible.words, wordOffset, backward, word);
    if (target == wordOffset) return true;
    const int left = qMin(target, wordOffset), right = qMax(target, wordOffset);
    pos.offset = visible.source.value(left, int(text.size()));
    c.setPosition(documentPosition(document(), *grid, pos));
    pos.offset = visible.source.value(right - 1, int(text.size()) - 1) + 1;
    c.setPosition(documentPosition(document(), *grid, pos), QTextCursor::KeepAnchor);
    return editTableSelection(c, {}, Input::Erase, nullptr, false, false);
}

std::optional<ManuscriptEditor::EmphasisState> ManuscriptEditor::tableEmphasisState(int bits) const
{
    const auto cursor = textCursor();
    const auto grid = tableAt(cursor.block());
    if (!grid || rows_) return {};
    auto a = cellAt(*grid, cursor);
    const auto &table = grid->parsed.table;
    EmphasisState state;
    if (!cursor.hasSelection()) {
        const auto line = PrettyText::analyze(table.rows[a.row][a.column], false);
        state.present = (typingMask_ >= 0 ? typingMask_ : line.styleAtCaret(a.offset)) & bits;
        return state;
    }
    const auto anchor = at(cursor.anchor());
    if (anchor.blockNumber() < grid->firstBlock || anchor.blockNumber() > lastBlock(*grid)) return {};
    auto b = cellAt(*grid, anchor);
    if (before(b, a)) std::swap(a, b);
    const int cols = table.widths.size();
    const int first = a.row * cols + a.column, last = b.row * cols + b.column;
    for (int i = first; i <= last; ++i) {
        const auto line = PrettyText::analyze(table.rows[i / cols][i % cols], false);
        const int from = i == first ? line.visibleOffset(a.offset) : 0;
        const int to = i == last ? line.visibleOffset(b.offset) : int(line.styles.size());
        for (int j = from; j < to; ++j) {
            if (line.insideFootnote(line.source[j])) continue;
            state.present |= line.styles[j] & bits;
            state.absent |= ~line.styles[j] & bits;
        }
    }
    return state;
}

bool ManuscriptEditor::toggleTableEmphasis(int bit)
{
    auto c = textCursor();
    const auto grid = tableAt(c.block());
    if (!grid || rows_) return false;
    auto a = cellAt(*grid, c);
    const auto& original = grid->parsed.table.rows[a.row][a.column];
    auto parsed = PrettyText::analyze(original, false);
    if (!c.hasSelection()) {
        if (a.offset && parsed.insideFootnote(a.offset - 1) && parsed.insideFootnote(a.offset)) return true;
        if (typingMask_ < 0) typingMask_ = parsed.styleAtCaret(a.offset);
        typingMask_ ^= bit;
        return true;
    }
    const auto other = at(c.anchor());
    if (other.blockNumber() < grid->firstBlock || other.blockNumber() > lastBlock(*grid)) return true;
    auto b = cellAt(*grid, other);
    const bool reverse = before(a,b);
    if (before(b,a)) std::swap(a,b);
    auto table = grid->parsed.table;
    const int cols = int(table.widths.size());
    const int first = a.row * cols + a.column, last = b.row * cols + b.column;
    const bool add = emphasisState(bit).checkState(bit) != Qt::Checked;
    for (int i = first; i <= last; ++i) {
        auto& cell = table.rows[i / cols][i % cols];
        const auto line = PrettyText::analyze(cell, false);
        const int from = i == first ? line.visibleOffset(a.offset) : 0;
        const int to = i == last ? line.visibleOffset(b.offset) : int(line.styles.size());
        auto styles = line.styles;
        for (int j = from; j < to; ++j) {
            if (!line.insideFootnote(line.source[j]))
                styles[j] = add ? (styles[j] | bit) : (styles[j] & ~bit);
        }
        cell = line.restyled(cell, styles);
        const auto revised = PrettyText::analyze(cell, false);
        if (i == first) a.offset = revised.source.value(from, int(cell.size()));
        if (i == last) b.offset = to > 0 ? revised.source.value(to - 1, int(cell.size()) - 1) + 1 : 0;
    }
    writeTable(document()->findBlockByNumber(grid->firstBlock).position(), gridEnd(document(), *grid),
               table, reverse ? a : b, {}, {}, reverse ? b : a);
    return true;
}

bool ManuscriptEditor::moveTableCaret(int key, Qt::KeyboardModifiers modifiers)
{
    if (showManuscriptMarkup_ || rows_ || modifiers & ~(Qt::ControlModifier | Qt::ShiftModifier)) return false;
    const bool tab = key == Qt::Key_Tab || key == Qt::Key_Backtab;
    const bool horizontal = key == Qt::Key_Left || key == Qt::Key_Right;
    const bool vertical = key == Qt::Key_Up || key == Qt::Key_Down;
    const bool edge = key == Qt::Key_Home || key == Qt::Key_End;
    if ((!tab && !horizontal && !vertical && !edge) || (!horizontal && modifiers.testFlag(Qt::ControlModifier)))
        return false;
    auto c = textCursor();
    auto grid = tableAt(c.block());
    if (!grid) {
        if (!vertical) return false;
        const bool up = key == Qt::Key_Up;
        const auto neighbor = up ? c.block().previous() : c.block().next();
        const auto adjacent = tableAt(neighbor);
        if (!adjacent) return false;
        blockBoundingRect(c.block());
        const auto* prose = c.block().layout();
        const auto line = prose->lineForTextPosition(c.positionInBlock());
        if (!line.isValid() || line.lineNumber() != (up ? 0 : prose->lineCount()-1)) return false;
        const auto screen = screenPart(neighbor).row;
        const qreal x = cursorRect(c).x() - contentOffset().x() - document()->documentMargin() - 2;
        bool trailing = false;
        const auto pos = screen->hit({x, up ? screen->height() : 0}, false, &trailing);
        c.setPosition(documentPosition(document(), *adjacent, pos), modifiers.testFlag(Qt::ShiftModifier) ? QTextCursor::KeepAnchor : QTextCursor::MoveAnchor);
        setTextCursor(c);
        tableTrailing_ = trailing;
        tableGoalX_ = x;
        ensureCursorVisible();
        return true;
    }
    const auto& table = grid->parsed.table;
    const int cols = int(table.widths.size());
    const bool backward = key == Qt::Key_Left || key == Qt::Key_Up || key == Qt::Key_Backtab ||
                          (tab && modifiers.testFlag(Qt::ShiftModifier));
    const bool extending = !tab && modifiers.testFlag(Qt::ShiftModifier);
    if (c.hasSelection() && horizontal && !extending) {
        const auto anchor = at(c.anchor());
        if (anchor.blockNumber() >= grid->firstBlock && anchor.blockNumber() <= lastBlock(*grid)) {
            const bool caretFirst = before(cellAt(*grid, c), cellAt(*grid, anchor));
            c.setPosition(backward == caretFirst ? c.position() : c.anchor());
        } else c.setPosition(backward ? c.selectionStart() : c.selectionEnd());
        setTextCursor(c);
        return true;
    }
    const auto mode = extending ? QTextCursor::KeepAnchor : QTextCursor::MoveAnchor;
    auto pos = cellAt(*grid, c);
    const auto& text = table.rows[pos.row][pos.column];
    auto leave = [&](bool up) {
        const auto neighbor = up ? document()->findBlockByNumber(grid->firstBlock).previous()
                                 : document()->findBlockByNumber(lastBlock(*grid)).next();
        if (neighbor.isValid()) {
            c.setPosition(neighbor.position() + (up ? neighbor.length() - 1 : 0), mode);
            setTextCursor(c);
        } else if (!up && !extending) setVirtualRows(1);
    };
    const auto screen = screenPart(c.block()).row;
    const qreal goal = tableGoalX_ >= 0 ? tableGoalX_ : screen->caret(pos.column, pos.offset, tableTrailing_).x();
    bool trailing = false;
    if (edge) {
        trailing = key == Qt::Key_End;
        pos.offset = screen->edge(pos.column, pos.offset, trailing, tableTrailing_);
    } else if (vertical) {
        const int step = backward ? -1 : 1;
        const int offset = screen->move(pos.column, pos.offset, step, goal, tableTrailing_, trailing);
        if (offset >= 0) pos.offset = offset;
        else {
            pos.row += step;
            if (pos.row < 0 || pos.row >= table.rows.size()) { leave(backward); return true; }
            const auto dest = document()->findBlockByNumber(grid->firstBlock + grid->parsed.layout.rowStarts[pos.row]);
            const auto other = screenPart(dest).row;
            pos.offset = other->enter(pos.column, backward, goal, trailing);
        }
    } else {
        const auto visible = PrettyText::analyze(text, false);
        const int offset = visible.visibleOffset(pos.offset);
        const int dest = nextStop(visible.words, offset, backward, modifiers.testFlag(Qt::ControlModifier));
        if (tab || dest == offset) {
            const int index = pos.row * cols + pos.column + (backward ? -1 : 1);
            if (index < 0 || index >= table.rows.size() * cols) { leave(backward); return true; }
            pos.row = index / cols;
            pos.column = index % cols;
            pos.offset = backward && !tab ? int(table.rows[pos.row][pos.column].size()) : 0;
        } else {
            pos.offset = visible.source.value(dest, int(text.size()));
        }
    }
    c.setPosition(documentPosition(document(), *grid, pos), mode);
    setTextCursor(c);
    tableTrailing_ = trailing;
    if (vertical) tableGoalX_ = goal;
    ensureCursorVisible();
    return true;
}
