#include "manuscripteditor.h"
#include "tableview.h"
#include "prettytext.h"
#include "editorcolors.h"

#include <QtCore/QScopedValueRollback>
#include <QtCore/QTimer>
#include <QtGui/QAbstractTextDocumentLayout>
#include <QtGui/QMouseEvent>
#include "genericparagraph.h"
#include <QtGui/QPainter>
#include <QtGui/QTextBlock>
#include <QtGui/QTextLayout>
#include <QtWidgets/QApplication>
#include <QtWidgets/QScrollBar>
#include <climits>

namespace {
int ruleStrokeY(const QTextBlock& block, qreal top)
{
    const qreal height = qMax(qreal(2 * ManuscriptEditor::ruleSelectionPadding + 1),
                              block.layout()->lineAt(0).height());
    return qRound(top + (height - 1) / 2);
}
}

void ManuscriptEditor::setPaperPalette(const QPalette &palette)
{
    paper_ = palette;
    applyPaper();
}

void ManuscriptEditor::setPaperActive(bool active)
{
    if (activePaper_ != active) {
        activePaper_ = active;
        applyPaper();
    }
}

void ManuscriptEditor::applyPaper()
{
    auto colors = paper_;
    for (auto group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
        // The inactive cue is relative to the paper the writer was just using.
        // Some desktop palettes already dim both Base and Text on deactivation.
        const auto source = !activePaper_ && group == QPalette::Inactive ? QPalette::Active : group;
        const QColor paper = paper_.color(source, QPalette::Base);
        const QColor base = activePaper_ ? paper : EditorColors::inactivePaper(paper);
        colors.setColor(group, QPalette::Base, base);
        colors.setColor(group, QPalette::Window, base);
        colors.setColor(group, QPalette::Text, paper_.color(source, QPalette::Text));
    }
    setPalette(colors);
    setAutoFillBackground(true);
    viewport()->update();
}

QColor ManuscriptEditor::paperAtCaret() const
{
    return !showManuscriptMarkup_ && activePaper_ && activeLine_ == textCursor().blockNumber()
        ? EditorColors::currentPaper(palette()) : palette().base().color();
}

void ManuscriptEditor::paintCrumbBackground(QPainter &p)
{
    if (showManuscriptMarkup_ || activeLine_ < 0 || !activePaper_)
        return;
    auto block = firstVisibleBlock();
    if (!block.isValid() || block.blockNumber() > activeLine_ || tableAtCaret())
        return;
    qreal y = contentOffset().y();
    while (block.isValid() && y <= viewport()->height()) {
        const QRectF bounds = blockBoundingRect(block);
        if (block.blockNumber() == activeLine_) {
            auto *layout = block.layout();
            if (model_->paragraphRole(activeLine_) == ParagraphRole::HorizontalRule) {
                const int stroke = ruleStrokeY(block, y);
                p.fillRect(QRect(0, stroke - ruleSelectionPadding, viewport()->width(),
                                 2 * ruleSelectionPadding + 1), EditorColors::currentPaper(palette()));
            } else if (layout->lineCount()) {
                const auto first = layout->lineAt(0).rect();
                const auto last = layout->lineAt(layout->lineCount()-1).rect();
                p.fillRect(QRectF(0, y + first.top(), viewport()->width(), last.bottom() - first.top()),
                           EditorColors::currentPaper(palette()));
            }
            return;
        }
        y += bounds.height();
        block = block.next();
    }
}

void ManuscriptEditor::paintEvent(QPaintEvent *event)
{
    if (rows_ && virtualTop_) {
        QPainter p(viewport());
        p.fillRect(event->rect(), palette().base());
    } else {
        QRegion prose = event->region();
        {
            QPainter p(viewport());
            p.setClipRegion(prose);
            paintCrumbBackground(p);
            if (!showManuscriptMarkup_ && model_->isGeneric()) paintTables(p, event->rect(), prose);
        }
        if (prose == event->region()) QPlainTextEdit::paintEvent(event);
        else for (const auto& area : prose) {
            QPaintEvent section(area);
            QPlainTextEdit::paintEvent(&section);
        }
        if (!showManuscriptMarkup() && model_->isGeneric()) {
            QPainter painter(viewport());
            painter.setClipRect(event->rect());
            painter.setPen(palette().text().color());
            for (auto block = firstVisibleBlock(); block.isValid(); block = block.next()) {
                const auto bounds = blockBoundingGeometry(block).translated(contentOffset());
                if (bounds.top() > event->rect().bottom()) break;
                if (bounds.bottom() < event->rect().top())
                    continue;
                if (isTableBlock(block)) continue;
                if (model_->paragraphRole(block.blockNumber()) == ParagraphRole::HorizontalRule) {
                    const int margin = qRound(document()->documentMargin());
                    const int stroke = ruleStrokeY(block, bounds.top());
                    painter.fillRect(QRect(margin, stroke, viewport()->width() - 2 * margin + 1, 1),
                                     palette().text());
                }
                // A blank line (and a title containing only its hidden prefix)
                // has no visible glyph run to supply the native caret metrics.
                // Use the same measured rectangle as navigation and IME.
                if (!rows_ && hasFocus() && block == textCursor().block() && !textCursor().hasSelection()
                    && proposal_.isEmpty() && block.layout()->preeditAreaText().isEmpty()
                    && (block.length() == 1 || (model_->headingLevel(block.blockNumber()) &&
                        block.length() == PrettyText::prefixSize(PrettyText::heading(block.text())) + 1))
                    && (QApplication::cursorFlashTime() <= 0 || getPaintContext().cursorPosition >= 0))
                    painter.fillRect(cursorRect(), palette().text());
                if (!rows_ && block == textCursor().block() && block.length() == 1
                    && block.layout()->preeditAreaText().isEmpty()) {
                    const int side = titleSpacingSide(block);
                    if (side >= 0) {
                        const auto caret = cursorRect();
                        const int start = caret.right() + 2;
                        painter.setFont(paragraphFont(block));
                        painter.setPen(EditorColors::titleSpacingHint(paperAtCaret()));
                        painter.drawText(QRect(start, caret.top(), viewport()->width() - start, caret.height()),
                                         Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine,
                                         tr("Leave this line blank for title spacing."));
                        continue;
                    }
                }
                if (block == proposalBlock_ && !proposal_.isEmpty()) {
                    const auto box = tableProposalAt_.valid() ? cursorRect() : cursorRect(QTextCursor(block));
                    painter.fillRect(box, paperAtCaret());
                    painter.setFont(paragraphFont(block));
                    painter.setPen(palette().color(QPalette::PlaceholderText));
                    painter.drawText(QRect(box.left(), box.top(), viewport()->width() - box.left(), box.height()),
                                     Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, proposal_);
                    if (hasFocus()) painter.fillRect(proposalCaretRect(), palette().text());
                }
            }
        }
    }
    if (rows_ && hasFocus()) {
        QPainter p(viewport());
        p.fillRect(virtualCaretRect(), palette().text());
    }
}

int ManuscriptEditor::rowPitch() const
{
    if (model_->isGeneric())
        return qMax(1, QFontMetrics(font(), viewport()).height());
    return qMax(1, cursorRect(visibleEnd()).height());
}

QRect ManuscriptEditor::virtualCaretRect() const
{
    const auto end = cursorRect(visibleEnd());
    const int pitch = rowPitch();
    const qint64 y = virtualTop_ ? qint64(rows_ - virtualTop_) * pitch
                                 : end.bottom() + 1 + qint64(rows_ - 1) * pitch;
    return QRect(qRound(document()->documentMargin()), int(qBound(qint64(INT_MIN)/2, y, qint64(INT_MAX)/2)), 2, pitch);
}

bool ManuscriptEditor::onLastVisualRow() const
{
    const auto c = textCursor();
    if (c.block() != visibleEnd().block())
        return false;
    // Request layout only for the active block, including after a resize.
    blockBoundingRect(c.block());
    const auto *layout = c.block().layout();
    const auto row = layout->lineForTextPosition(c.positionInBlock());
    return row.isValid() && row.lineNumber()+1 == layout->lineCount();
}

void ManuscriptEditor::setVirtualRows(int rows)
{
    rows = qMax(0, rows);
    if (rows_ == rows)
        return;
    if (rows && !rows_) {
        freshParagraph_ = {};
        freshCell_ = {};
        finishTyping();
        trimPending();
    }
    {
        QScopedValueRollback<bool> guard(editing_, true);
        rows_ = rows;
        virtualTop_ = 0;
        setCursorWidth(rows ? 0 : 1);
        if (rows) {
            auto c = visibleEnd();
            if (textCursor().hasSelection() || textCursor().position() != c.position())
                setTextCursor(c);
        }
        clearAlignment();
        if (rows)
            align(Alignment::Visible);
        else
            ensureCursorVisible();
    }
    if (rows) model_->confirmMarkerOutside(-1);
    refreshBand();
    viewport()->update();
    if (onVirtualChanged)
        onVirtualChanged();
}

void ManuscriptEditor::clearVirtual()
{
    if (rows_)
        setVirtualRows(0);
}

void ManuscriptEditor::setTopInset(int value)
{
    value = qBound(0, value, qMax(0, contentsRect().height()-1));
    if (topInset_ != value) {
        topInset_ = value;
        setViewportMargins(0, value, 0, 0);
    }
}

void ManuscriptEditor::clearAlignment()
{
    alignment_ = Alignment::Visible;
    setTopInset(0);
}

void ManuscriptEditor::align(Alignment mode)
{
    if (aligning_)
        return;
    QScopedValueRollback<bool> guard(aligning_, true);
    alignment_ = mode;
    setTopInset(0);
    virtualTop_ = 0;
    auto *bar = verticalScrollBar();
    const int height = qMax(1, viewport()->height());
    if (!rows_) {
        if (mode == Alignment::Visible) {
            ensureCursorVisible();
        } else if (mode == Alignment::Top) {
            const auto block = textCursor().block();
            blockBoundingRect(block);
            bar->setValue(block.firstLineNumber());
        } else {
            centerCursor();
            int y = cursorRect().center().y();
            const int middle = height/2;
            if (y > middle && bar->value() < bar->maximum()) {
                bar->setValue(bar->value()+1);
                y = cursorRect().center().y();
            }
            // A first paragraph cannot otherwise be centered by a scrollbar
            // whose first legal position is zero. The inset is view-only.
            if (y < middle)
                setTopInset(middle-y);
        }
    } else {
        const int pitch = rowPitch();
        auto r = virtualCaretRect();
        int target = mode == Alignment::Top ? 0 : (height-pitch)/2;
        if (mode == Alignment::Visible) {
            if (r.y() >= 0 && r.bottom() < height)
                return;
            target = r.y() < 0 ? 0 : qMax(0, height-pitch);
        }
        const qint64 advance = qRound64((r.y()-qreal(target))/pitch);
        bar->setValue(int(qBound(qint64(0), bar->value()+advance, qint64(bar->maximum()))));
        r = virtualCaretRect();
        // Past the last actual block, Qt has no more blocks to scroll. Draw
        // the blank rows as a view-only continuation until input materializes.
        if (r.y() > target && bar->value() == bar->maximum()) {
            virtualTop_ = qMax(1, rows_ - target/pitch);
            r = virtualCaretRect();
        }
        if (mode != Alignment::Visible && r.y() < target)
            setTopInset(target-r.y());
    }
    viewport()->update();
}

void ManuscriptEditor::centerCurrentLine() { align(Alignment::Center); }
void ManuscriptEditor::topCurrentCrumb() { align(Alignment::Top); }

void ManuscriptEditor::finishOpeningViewport()
{
    ensureCursorVisible();
    // Qt preserves the visible top line when extending the scrollbar below EOF.
    setCenterOnScroll(true);
}

void ManuscriptEditor::showEvent(QShowEvent *e)
{
    QPlainTextEdit::showEvent(e);
    if (!centerOnScroll())
        finishOpeningViewport();
}

void ManuscriptEditor::resizeEvent(QResizeEvent *e)
{
    QPlainTextEdit::resizeEvent(e);
    const int margin = viewport()->width() > 56 ? 8 : 0;
    if (document()->documentMargin() != margin)
        document()->setDocumentMargin(margin);
    // QAbstractScrollArea sends viewport resizes here. A scrollbar takes space
    // from table columns even when the editor's outer size stays the same.
    if (e->size().width() != e->oldSize().width() && !tableWidthRefreshQueued_) {
        tableWidthRefreshQueued_ = true;
        QTimer::singleShot(0, this, [this] {
            tableWidthRefreshQueued_ = false;
            refreshTableWidths();
        });
    }
    if (size() == outerSize_)
        return;
    outerSize_ = size();
    if (!aligning_ && !alignQueued_ && (alignment_ != Alignment::Visible || rows_)) {
        alignQueued_ = true;
        QTimer::singleShot(0, this, [this] {
            alignQueued_ = false;
            if (alignment_ != Alignment::Visible || rows_)
                align(alignment_);
        });
    }
}

void ManuscriptEditor::mousePressEvent(QMouseEvent *e)
{
    if (e->button() == Qt::LeftButton && !(e->modifiers() & ~Qt::ShiftModifier) && !virtualTop_) {
        bool trailing = false;
        if (const auto target = tableCursorAt(e->position().toPoint(), false, &trailing)) {
            clearVirtual();
            setFocus(Qt::MouseFocusReason);
            auto cursor = textCursor();
            cursor.setPosition(target->position(), e->modifiers().testFlag(Qt::ShiftModifier) ? QTextCursor::KeepAnchor : QTextCursor::MoveAnchor);
            setTextCursor(cursor);
            tableTrailing_ = trailing;
            clearAlignment();
            draggingAcrossTable_ = true;
            e->accept();
            return;
        }
    }
    if (!showManuscriptMarkup_ && e->button() == Qt::LeftButton && e->modifiers() == Qt::NoModifier) {
        const int y = qFloor(e->position().y());
        int rows = 0;
        if (virtualTop_) {
            rows = virtualTop_ + y / rowPitch();
        } else if (cursorForPosition(e->position().toPoint()).block() == visibleEnd().block()) {
            const QRect end = cursorRect(visibleEnd());
            if (y >= end.bottom()+1)
                rows = 1 + (y-end.bottom()-1)/rowPitch();
        }
        if (rows > 0) {
            setFocus(Qt::MouseFocusReason);
            setVirtualRows(rows);
            e->accept();
            return;
        }
    }
    clearVirtual();
    // Qt translates the click relative to the current viewport. Consume it
    // before removing the inset that produced those visual coordinates.
    QPlainTextEdit::mousePressEvent(e);
    clearAlignment();
}

void ManuscriptEditor::wheelEvent(QWheelEvent *e)
{
    clearVirtual();
    clearAlignment();
    QPlainTextEdit::wheelEvent(e);
}

void ManuscriptEditor::mouseMoveEvent(QMouseEvent* e)
{
    if (!showManuscriptMarkup_ && (e->buttons() & Qt::LeftButton)) {
        const auto point = e->position().toPoint();
        if (draggingAcrossTable_ || tableCursorAt(point)) {
            draggingAcrossTable_ = true;
            if (point.y() < 0 || point.y() >= viewport()->height())
                verticalScrollBar()->triggerAction(point.y() < 0 ? QAbstractSlider::SliderSingleStepSub : QAbstractSlider::SliderSingleStepAdd);
            auto cursor = textCursor();
            cursor.setPosition(cursorForPosition(point).position(), QTextCursor::KeepAnchor);
            setTextCursor(cursor);
            e->accept();
            return;
        }
    }
    QPlainTextEdit::mouseMoveEvent(e);
}

void ManuscriptEditor::mouseReleaseEvent(QMouseEvent* e)
{
    if (draggingAcrossTable_ && e->button() == Qt::LeftButton) {
        draggingAcrossTable_ = false;
        e->accept();
        return;
    }
    QPlainTextEdit::mouseReleaseEvent(e);
}
