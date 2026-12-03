#include "manuscripteditor.h"
#include "editorcolors.h"

#include <QApplication>
#include <QInputMethodEvent>
#include <QPainter>
#include <QScrollBar>
#include <cmath>
#include <tuple>

namespace {
using PrettyTable::Position;

Position positionIn(const ManuscriptEditor::LocatedTable& grid, const QTextCursor& cursor)
{
    return grid.parsed.layout.position(cursor.blockNumber() - grid.firstBlock, cursor.positionInBlock());
}

QTextCursor sourceCursor(QTextDocument* doc, const ManuscriptEditor::LocatedTable& grid, Position position)
{
    const auto source = grid.parsed.layout.source(position);
    QTextCursor cursor(doc->findBlockByNumber(grid.firstBlock + source.line));
    cursor.setPosition(cursor.position() + source.offset);
    return cursor;
}
}

ManuscriptEditor::ScreenPart ManuscriptEditor::screenPart(const QTextBlock& block) const
{
    if (showManuscriptMarkup_ || !block.isValid() || !model_ || !model_->isGeneric()) return {};
    const auto grid = tableAt(block);
    if (!grid) return {};
    const auto& layout = grid->parsed.layout;
    const int physical = block.blockNumber() - grid->firstBlock;
    const bool rail = layout.mapping[physical].row < 0;
    const int row = rail ? layout.position(physical, 0).row : layout.mapping[physical].row;
    const int first = grid->firstBlock + layout.rowStarts[row];
    const int end = grid->firstBlock + layout.rowEnd(row);
    auto& screen = screenRows_[first];
    if (!screen) {
        Position fresh;
        if (!freshCell_.isNull() && freshCell_.blockNumber() >= first && freshCell_.blockNumber() < end)
            fresh = positionIn(*grid, freshCell_);
        const auto width = qMax(1., viewport()->width() - 2 * document()->documentMargin() - 4);
        screen = std::make_shared<TableView::Row>(grid->parsed.table, row, width, font(), viewport(),
            spacing_.blankHeight, fresh, draftRowStart_ == first ? tableDraft_ : TableView::Draft{});
    }
    const int width = qCeil(screen->width() + 2*document()->documentMargin() + 4);
    if (width > viewport()->width() && width > tableMinimumWidth_) {
        tableMinimumWidth_ = width;
        queueTableScrollUpdate();
    }
    if (rail) return {screen, first, end, 1, 0, 4, true};
    // Qt scrolls a plain-text manuscript by visual lines. Apportion the row's
    // screen height among its storage blocks, including cases with many more
    // lines in either representation. No storage block defines a cell wrap.
    const int index = block.blockNumber() - first, count = end - first;
    const int a = int(qint64(index) * screen->steps() / count);
    const int b = int(qint64(index + 1) * screen->steps() / count);
    const qreal unit = screen->height() / screen->steps();
    return {screen, first, end, b - a, unit * a, unit * (b - a), false};
}

QRectF ManuscriptEditor::tableBlockBounds(const QTextBlock& block, const ScreenPart& part) const
{
    // These native lines supply scrollbar stops only. The row owns both text
    // painting and caret geometry, even if a cell crosses several source blocks.
    auto* layout = block.layout();
    const int desired = qMax(1, part.steps);
    if (layout->lineCount() != desired || layout->textOption().wrapMode() != QTextOption::WrapAnywhere) {
        auto option = document()->defaultTextOption();
        option.setWrapMode(QTextOption::WrapAnywhere);
        layout->setTextOption(option);
        layout->beginLayout();
        for (int i = 0;; ++i) {
            auto line = layout->createLine();
            if (!line.isValid()) break;
            const int remaining = block.length() - line.textStart();
            if (i + 1 < desired) line.setNumColumns(qMax(1, remaining / (desired - i)));
            else line.setLineWidth(1e9);
        }
        layout->endLayout();
    }
    const int count = layout->lineCount();
    for (int i = 0; i < count; ++i) {
        auto line = layout->lineAt(i);
        line.setPosition({0, (i + 1) * part.height / count - line.height()});
    }
    auto mutableBlock = block;
    const int stops = part.steps ? count : 0;
    if (mutableBlock.lineCount() != stops) {
        mutableBlock.setLineCount(stops);
        queueTableScrollUpdate();
    }
    return {0, 0, qreal(viewport()->width()), part.height + (block.next().isValid() ? 0 : document()->documentMargin())};
}

void ManuscriptEditor::queueTableScrollUpdate() const
{
    if (tableScrollQueued_) return;
    tableScrollQueued_ = true;
    QTimer::singleShot(0, this, [this] {
        tableScrollQueued_ = false;
        auto* layout = document()->documentLayout();
        Q_EMIT layout->documentSizeChanged(layout->documentSize());
    });
}

qreal ManuscriptEditor::screenRowTop(const QTextBlock& block, const ScreenPart& part) const
{
    const auto top = firstVisibleBlock();
    if (top.blockNumber() >= part.first && top.blockNumber() < part.end)
        return contentOffset().y() - screenPart(top).offset;
    return blockBoundingGeometry(block).top() + contentOffset().y() - part.offset;
}

QRect ManuscriptEditor::cursorRect(const QTextCursor& cursor) const
{
    const auto part = screenPart(cursor.block());
    if (!part.row) return QPlainTextEdit::cursorRect(cursor);
    const auto grid = tableAt(cursor.block());
    const auto pos = positionIn(*grid, cursor);
    const auto canonical = sourceCursor(document(), *grid, pos);
    const auto geometry = screenPart(canonical.block());
    auto box = geometry.row->caret(pos.column, pos.offset, tableTrailing_ && cursor.position() == textCursor().position());
    box.translate(contentOffset().x() + document()->documentMargin() + 2, screenRowTop(canonical.block(), geometry));
    return box.toRect();
}

std::optional<QTextCursor> ManuscriptEditor::tableCursorAt(QPoint point, bool onCharacter, bool* trailing) const
{
    if (showManuscriptMarkup_ || !model_ || !model_->isGeneric() || virtualTop_) return {};
    qreal y = contentOffset().y();
    for (auto block = firstVisibleBlock(); block.isValid() && y <= point.y(); block = block.next()) {
        const auto bounds = blockBoundingRect(block);
        if (y + bounds.height() > point.y()) {
            const auto part = screenPart(block);
            if (!part.row || (onCharacter && part.rail)) return {};
            const qreal rowY = part.rail ? (block.blockNumber() < part.first ? 0 : part.row->height()) : point.y() - y + part.offset;
            const auto pos = part.row->hit({point.x() - contentOffset().x() - document()->documentMargin() - 2, rowY}, onCharacter, trailing);
            if (!pos.valid()) return {};
            return sourceCursor(document(), *tableAt(block), pos);
        }
        y += bounds.height();
    }
    return {};
}

QTextCursor ManuscriptEditor::cursorForPosition(const QPoint& point) const
{
    if (const auto cursor = tableCursorAt(point)) return *cursor;
    return QPlainTextEdit::cursorForPosition(point);
}

void ManuscriptEditor::setTextCursor(const QTextCursor& cursor)
{
    const bool table = !showManuscriptMarkup_ && model_ && tableAt(cursor.block()).has_value();
    const int scroll = verticalScrollBar()->value();
    QPlainTextEdit::setTextCursor(cursor);
    if (table) {
        verticalScrollBar()->setValue(scroll);
        ensureCursorVisible();
        viewport()->update();
    }
}

void ManuscriptEditor::ensureCursorVisible()
{
    const auto cursor = textCursor();
    const auto part = screenPart(cursor.block());
    if (!part.row || rows_) { QPlainTextEdit::ensureCursorVisible(); return; }
    const QRect box = cursorRect(cursor);
    auto* horizontal = horizontalScrollBar();
    if (box.left() < 0) horizontal->setValue(horizontal->value() + box.left() - 2);
    else if (box.right() >= viewport()->width()) horizontal->setValue(horizontal->value() + box.right() - viewport()->width() + 3);
    if (box.top() >= 0 && box.bottom() < viewport()->height()) return;
    const auto grid = tableAt(cursor.block());
    const auto pos = positionIn(*grid, cursor);
    const auto local = part.row->caret(pos.column, pos.offset, tableTrailing_);
    const auto first = document()->findBlockByNumber(part.first);
    for (auto b = first; b.isValid() && b.blockNumber() < part.end; b = b.next()) blockBoundingRect(b);
    auto* layout = document()->documentLayout();
    Q_EMIT layout->documentSizeChanged(layout->documentSize());
    const qreal unit = part.row->height() / part.row->steps();
    const int topStep = box.top() < 0 ? qFloor(local.top() / unit) :
        qCeil((local.bottom() - viewport()->height() + 2) / unit);
    auto* bar = verticalScrollBar();
    const int steps = part.row->steps();
    const int step = qBound(0, topStep, steps - 1);
    const int blocks = part.end - part.first;
    const int index = int((qint64(step+1)*blocks - 1) / steps);
    const auto target = document()->findBlockByNumber(part.first + index);
    const int inBlock = step - int(qint64(index)*steps / blocks);
    bar->setValue(target.firstLineNumber() + qBound(0, inBlock, qMax(0, target.lineCount()-1)));
    // Native scrollbar stops are integral, and fallback glyphs can have a
    // different ascent. Bring the full caret inside at the nearest stop.
    for (int i = 0; i < 3; ++i) {
        const auto actual = cursorRect(cursor);
        if (actual.top() >= 0 && actual.bottom() < viewport()->height()) break;
        const int before = bar->value();
        bar->setValue(before + (actual.top() < 0 ? -1 : 1));
        if (bar->value() == before) break;
    }
}

void ManuscriptEditor::updateTableCaret()
{
    if (!model_ || showManuscriptMarkup_ || !tableAtCaret()) { tableBlink_.stop(); return; }
    tableCaretOn_ = true;
    const int flash = QApplication::cursorFlashTime();
    if (hasFocus() && flash > 0) tableBlink_.start(qMax(1, flash / 2));
    viewport()->update();
}

void ManuscriptEditor::clearTableDraft()
{
    if (draftRowStart_ >= 0) screenRows_.remove(draftRowStart_);
    draftRowStart_ = -1;
    tableDraft_ = {};
}

void ManuscriptEditor::setTablePreedit(QInputMethodEvent* event)
{
    clearTableDraft();
    const auto cursor = textCursor();
    const auto grid = tableAt(cursor.block());
    if (!grid) return;
    if (!event->preeditString().isEmpty()) {
        const auto pos = positionIn(*grid, cursor);
        draftRowStart_ = grid->firstBlock + grid->parsed.layout.rowStarts[pos.row];
        tableDraft_ = {pos.column, pos.offset, int(event->preeditString().size()), event->preeditString(), {}};
        for (const auto& a : event->attributes()) {
            if (a.type == QInputMethodEvent::Cursor) tableDraft_.cursor = qBound(0, a.start, int(tableDraft_.text.size()));
            if (a.type == QInputMethodEvent::TextFormat)
                tableDraft_.formats.append({a.start, a.length, a.value.value<QTextFormat>().toCharFormat()});
        }
        screenRows_.remove(draftRowStart_);
    }
    viewport()->update();
    ensureCursorVisible();
    event->accept();
}

void ManuscriptEditor::paintTables(QPainter& painter, const QRect& clip, QRegion& prose)
{
    const qreal x = contentOffset().x() + document()->documentMargin() + 2;
    const auto cursor = textCursor();
    const auto active = rows_ ? ScreenPart{} : screenPart(cursor.block());
    auto extras = extraSelections();
    qreal y = contentOffset().y();
    for (auto block = firstVisibleBlock(); block.isValid() && y <= clip.bottom(); block = block.next()) {
        const auto part = screenPart(block);
        const qreal h = blockBoundingRect(block).height();
        if (!part.row || y + h < clip.top()) { y += h; continue; }
        const auto grid = tableAt(block);
        const auto& layout = grid->parsed.layout;
        const int row = part.row->number();
        painter.save();
        painter.setPen(palette().text().color());
        if (part.rail) {
            const auto strip = QRectF(0, y, viewport()->width(), h).toAlignedRect();
            prose -= strip;
            painter.fillRect(strip, palette().base());
            const int physical = block.blockNumber() - grid->firstBlock;
            const int n = block.blockNumber();
            if (activePaper_ && active.row && (n == active.first - 1 || n == active.end)) {
                const qreal half = part.height / 2;
                painter.fillRect(QRectF(x, y + (n == active.end ? 0 : half), part.row->width(), half), EditorColors::currentPaper(palette()));
            }
            part.row->drawHorizontal(painter, {x, y + part.height / 2}, physical == 0, physical + 1 == layout.lines.size());
            y += h;
        } else {
            const qreal top = y - part.offset;
            const QRectF band(0, top, viewport()->width(), part.row->height());
            prose -= band.toAlignedRect();
            painter.fillRect(band, palette().base());
            if (activePaper_ && active.row == part.row)
                painter.fillRect(QRectF(x, top, part.row->width(), band.height()), EditorColors::currentPaper(palette()));
            QList<TableView::Highlight> marks;
            const auto& columns = grid->parsed.table.rows[row];
            auto add = [&](Position a, Position b, const QTextCharFormat& format) {
                if (std::tie(a.row,a.column,a.offset) > std::tie(b.row,b.column,b.offset)) std::swap(a,b);
                if (row < a.row || row > b.row) return;
                for (int c = row == a.row ? a.column : 0; c <= (row == b.row ? b.column : int(columns.size()) - 1); ++c)
                    marks.append({c, row == a.row && c == a.column ? a.offset : 0,
                        row == b.row && c == b.column ? b.offset : int(columns[c].size()), format});
            };
            // Search and spelling return physical fragments; selections use whole
            // logical cells in reading order, including across source-line wraps.
            const auto first = document()->findBlockByNumber(part.first);
            const auto next = document()->findBlockByNumber(part.end);
            for (const auto& s : extras) {
                const int start = qMax(s.cursor.selectionStart(), first.position());
                const int end = qMin(s.cursor.selectionEnd(), next.position() - 1);
                if (start >= end) continue;
                for (auto b = document()->findBlock(start); b.isValid() && b.position() < end; b = b.next()) {
                    const auto& spans = layout.mapping[b.blockNumber() - grid->firstBlock].cells;
                    for (int c = 0; c < spans.size(); ++c) {
                        const auto& span = spans[c];
                        const int a = qMax(0, start - b.position() - span.begin);
                        const int z = qMin(span.length, end - b.position() - span.begin);
                        if (a < z) marks.append({c, span.offset + a, span.offset + z, s.format});
                    }
                }
            }
            if (cursor.hasSelection()) {
                auto pos = [&](int p) {
                    const auto target = at(p);
                    if (target.blockNumber() < grid->firstBlock) return Position{-1,0,0};
                    if (target.blockNumber() >= grid->firstBlock + layout.lines.size()) return Position{int(grid->parsed.table.rows.size()),0,0};
                    return positionIn(*grid, target);
                };
                QTextCharFormat selected;
                selected.setBackground(palette().highlight());
                selected.setForeground(palette().highlightedText());
                add(pos(cursor.anchor()), pos(cursor.position()), selected);
            }
            part.row->draw(painter, {x, top}, marks);
            if (active.row == part.row && hasFocus() && !isReadOnly()) {
                auto box = cursorRect();
                if (tableProposalAt_.valid() && !proposal_.isEmpty()) {
                    painter.setFont(font());
                    painter.setPen(palette().placeholderText().color());
                    painter.drawText(QRect(box.left(), box.top(), viewport()->width(), box.height()),
                                     Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, proposal_);
                    box = proposalCaretRect();
                }
                if (tableCaretOn_) painter.fillRect(box, palette().text());
            }
            // The first visible storage block can be in the middle of this row.
            y = top + part.row->height();
            block = document()->findBlockByNumber(part.end - 1);
        }
        painter.restore();
    }
}
