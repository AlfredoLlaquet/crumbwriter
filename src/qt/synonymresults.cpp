#include "synonymresults.h"
#include "manuscripttext.h"
#include "synonymmatch.h"

#include <QAbstractTableModel>
#include <QApplication>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QHelpEvent>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPushButton>
#include <QPainter>
#include <QStyledItemDelegate>
#include <QElapsedTimer>
#include <QScreen>
#include <QScrollBar>
#include <QTableView>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextEdit>
#include <QTextLayout>
#include <QToolTip>
#include <QVBoxLayout>
#include <algorithm>
#include <vector>

namespace {
constexpr int passageMatchRole = Qt::UserRole + 2;

// Paint the native cell background, selection and focus. Lay out its plain
// text separately so only this row's match is bold, even if it occurs twice.
class PassageDelegate final : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        auto cell = option;
        initStyleOption(&cell, index);
        const auto span = index.data(passageMatchRole).toPoint(); // start, length
        const QString passage = cell.text;
        const auto *style = cell.widget ? cell.widget->style() : QApplication::style();
        QRect rect = style->subElementRect(QStyle::SE_ItemViewItemText, &cell, cell.widget);
        const int margin = style->pixelMetric(QStyle::PM_FocusFrameHMargin, &cell, cell.widget) + 1;
        rect.adjust(margin, 0, -margin, 0);
        cell.text.clear();
        style->drawControl(QStyle::CE_ItemViewItem, &cell, painter, cell.widget);
        if (rect.isEmpty()) return;

        QFont bold = cell.font;
        bold.setBold(true);
        const QFontMetrics boldMetrics(bold, painter->device());
        const QFontMetrics metrics(cell.font, painter->device());
        QString match = boldMetrics.elidedText(passage.mid(span.x(), span.y()), Qt::ElideRight, rect.width());
        const int space = qMax(0, rect.width() - boldMetrics.horizontalAdvance(match));
        const auto suffix = passage.mid(span.x() + span.y());
        const int leftRoom = qMax(space / 2, space - metrics.horizontalAdvance(suffix));
        const QString left = metrics.elidedText(passage.left(span.x()), Qt::ElideLeft, leftRoom);
        const QString right = metrics.elidedText(suffix, Qt::ElideRight, qMax(0, space - metrics.horizontalAdvance(left)));
        QTextLayout layout(left + match + right, cell.font, painter->device());
        QTextOption textOption;
        textOption.setTextDirection(Qt::LayoutDirectionAuto);
        textOption.setAlignment(cell.displayAlignment & Qt::AlignHorizontal_Mask);
        layout.setTextOption(textOption);
        QTextLayout::FormatRange range;
        range.start = int(left.size());
        range.length = int(match.size());
        range.format.setFontWeight(QFont::Bold);
        layout.setFormats({range});
        layout.beginLayout();
        auto line = layout.createLine();
        if (line.isValid()) line.setLineWidth(rect.width());
        layout.endLayout();
        if (!line.isValid()) return;
        const auto group = !(cell.state & QStyle::State_Enabled) ? QPalette::Disabled :
                           (cell.state & QStyle::State_Active) ? QPalette::Active : QPalette::Inactive;
        const auto role = cell.state & QStyle::State_Selected ? QPalette::HighlightedText : QPalette::Text;
        painter->save();
        painter->setClipRect(rect, Qt::IntersectClip);
        painter->setPen(cell.palette.color(group, role));
        layout.draw(painter, QPointF(rect.left(), rect.top() + (rect.height() - line.height()) / 2));
        painter->restore();
    }
};

struct Occurrence {
    int line, start, end; // UTF-16 columns within the physical line.
};

void collect(const QTextBlock &block, const SynonymMatcher &matcher, int group, std::vector<Occurrence> &rows)
{
    for (const auto &hit : matcher.mentions(block)) {
        if (hit.groups.contains(group))
            rows.push_back({block.blockNumber(), hit.start - block.position(), hit.end - block.position()});
    }
}
}

class SynonymMatchModel final : public QAbstractTableModel {
public:
    SynonymMatchModel(QTextDocument *document, QObject *parent) : QAbstractTableModel(parent), document_(document) {}
    int rowCount(const QModelIndex &parent = {}) const override
    {
        return parent.isValid() ? 0 : int(rows_.size());
    }
    int columnCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : 3; }
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override
    {
        if (orientation != Qt::Horizontal || role != Qt::DisplayRole) return {};
        switch (section) {
        case 0: return QStringLiteral("Line");
        case 1: return QStringLiteral("Match");
        case 2: return QStringLiteral("Passage");
        }
        return {};
    }

    QVariant data(const QModelIndex &index, int role) const override
    {
        if (!document_ || !index.isValid() || index.row() >= rowCount()) return {};
        const auto &hit = rows_.at(index.row());
        const auto block = document_->findBlockByNumber(hit.line);
        if (!block.isValid()) return {};
        if (role == Qt::UserRole) return block.position() + hit.start;
        if (role == Qt::UserRole + 1) return block.position() + hit.end;
        if (role != Qt::DisplayRole && role != Qt::ToolTipRole && role != passageMatchRole) return {};
        if (role == Qt::ToolTipRole) return passageHint(block);
        if (index.column() == 0) return hit.line + 1;
        const auto text = ManuscriptText::blockText(block);
        if (index.column() == 1) return text.mid(hit.start, hit.end - hit.start);
        int left = std::max(0, hit.start - 50);
        if (left && text.at(left).isLowSurrogate()) --left;
        if (role == passageMatchRole) return QPoint(hit.start - left + (left != 0), hit.end - hit.start);
        int right = hit.end + std::min(70, int(text.size()) - hit.end);
        if (right < text.size() && text.at(right).isLowSurrogate()) ++right;
        QString excerpt = text.mid(left, right - left);
        if (left > 0) excerpt.prepend(QChar(0x2026));
        if (right < text.size()) excerpt.append(QChar(0x2026));
        return excerpt;
    }

    void clear()
    {
        if (rows_.empty()) return;
        beginResetModel();
        rows_.clear();
        endResetModel();
    }

    void replaceLines(int first, int oldPast, int delta, const std::vector<Occurrence> &replacement)
    {
        const auto atLine = [this](int line) {
            return int(std::lower_bound(rows_.begin(), rows_.end(), line,
                       [](const Occurrence &entry, int n) { return entry.line < n; }) - rows_.begin());
        };
        const int from = atLine(first), to = atLine(oldPast), added = int(replacement.size());
        // Preserve the selected result and scroll position for edits elsewhere.
        if (to - from == added) {
            std::copy(replacement.begin(), replacement.end(), rows_.begin() + from);
            if (added) Q_EMIT dataChanged(index(from, 0), index(from + added - 1, 2));
        } else {
            if (from < to) {
                beginRemoveRows({}, from, to - 1);
                rows_.erase(rows_.begin() + from, rows_.begin() + to);
                endRemoveRows();
            }
            if (added) {
                beginInsertRows({}, from, from + added - 1);
                rows_.insert(rows_.begin() + from, replacement.begin(), replacement.end());
                endInsertRows();
            }
        }
        if (delta && from + added < rowCount()) {
            for (int row = from + added; row < rowCount(); ++row) rows_[row].line += delta;
            Q_EMIT dataChanged(index(from + added, 0), index(rowCount() - 1, 2));
        }
    }
private:
    QString passageHint(const QTextBlock &block) const
    {
        const QString text = ManuscriptText::blockText(block);
        const int line = block.blockNumber();
        auto it = std::lower_bound(rows_.begin(), rows_.end(), line,
            [](const Occurrence &entry, int number) { return entry.line < number; });
        QString html = QStringLiteral("<span style=\"white-space: pre-wrap\">");
        int copied = 0;
        // The index already contains every alias of this group, including
        // intersecting matches. Emit each manuscript character exactly once.
        for (; it != rows_.end() && it->line == line; ++it) {
            if (it->end <= copied) continue;
            if (it->start > copied) html += text.mid(copied, it->start - copied).toHtmlEscaped();
            const int start = std::max(copied, it->start);
            html += QStringLiteral("<b>") + text.mid(start, it->end - start).toHtmlEscaped() + QStringLiteral("</b>");
            copied = it->end;
        }
        return html + text.mid(copied).toHtmlEscaped() + QStringLiteral("</span>");
    }

    QPointer<QTextDocument> document_;
    std::vector<Occurrence> rows_;
};

SynonymResults::SynonymResults(QTextDocument *document, SynonymMatcher *matcher, QWidget *parent)
    : QDialog(parent), document_(document), matcher_(matcher), model_(new SynonymMatchModel(document, this)),
      view_(new QTableView(this)), hint_(new QTextEdit(this)), status_(new QLabel(this)), lineCount_(document->blockCount())
{
    setObjectName(QStringLiteral("synonymOccurrences"));
    setModal(false);
    status_->setTextFormat(Qt::PlainText);
    status_->setWordWrap(true);
    auto *layout = new QVBoxLayout(this);
    layout->addWidget(status_);
    view_->setObjectName(QStringLiteral("synonymMatches"));
    view_->setAccessibleName(QStringLiteral("Manuscript occurrences"));
    view_->setModel(model_);
    view_->setItemDelegateForColumn(2, new PassageDelegate(view_));
    view_->setSelectionBehavior(QAbstractItemView::SelectRows);
    view_->setSelectionMode(QAbstractItemView::SingleSelection);
    view_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    view_->setTabKeyNavigation(false);
    view_->setWordWrap(false);
    view_->verticalHeader()->hide();
    view_->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    view_->horizontalHeader()->setStretchLastSection(true);
    view_->setColumnWidth(0, 65);
    view_->setColumnWidth(1, 150);
    view_->installEventFilter(this);
    view_->viewport()->installEventFilter(this);
    view_->setMouseTracking(true);
    hint_->setWindowFlags(Qt::ToolTip | Qt::WindowDoesNotAcceptFocus);
    hint_->setAttribute(Qt::WA_ShowWithoutActivating);
    hint_->setFocusPolicy(Qt::NoFocus);
    hint_->setObjectName(QStringLiteral("occurrenceHint"));
    hint_->setAccessibleName(tr("Full occurrence paragraph"));
    hint_->setReadOnly(true);
    hint_->setTextInteractionFlags(Qt::NoTextInteraction);
    hint_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    hint_->setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    hint_->installEventFilter(this);
    leaveHint_.setSingleShot(true);
    leaveHint_.setInterval(180);
    connect(&leaveHint_, &QTimer::timeout, this, [this] {
        const auto pointer = QCursor::pos();
        const auto local = view_->viewport()->mapFromGlobal(pointer);
        const bool sameRow = view_->viewport()->rect().contains(local) && view_->indexAt(local).row() == hintRow_.row();
        if (!sameRow && !hint_->geometry().contains(pointer)) hint_->hide();
    });
    connect(view_->verticalScrollBar(), &QScrollBar::valueChanged, hint_, &QWidget::hide);
    connect(model_, &QAbstractItemModel::dataChanged, hint_, &QWidget::hide);
    connect(model_, &QAbstractItemModel::modelAboutToBeReset, hint_, &QWidget::hide);
    connect(model_, &QAbstractItemModel::rowsAboutToBeRemoved, hint_, &QWidget::hide);
    layout->addWidget(view_, 1);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    go_ = buttons->addButton(QStringLiteral("&Go to"), QDialogButtonBox::ActionRole);
    go_->setEnabled(false);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(go_, &QPushButton::clicked, this, [this] { activate(view_->currentIndex().row()); });
    connect(view_, &QTableView::activated, this, [this](QModelIndex i) { activate(i.row()); });
    connect(view_->selectionModel(), &QItemSelectionModel::currentChanged, this,
            [this](QModelIndex i) { go_->setEnabled(current_ && i.isValid()); });

    timer_.setSingleShot(true);
    connect(&timer_, &QTimer::timeout, this, &SynonymResults::scan);
    connect(document, &QTextDocument::contentsChange, this, &SynonymResults::edited);
    resize(QSize(760, 420).boundedTo(parent->screen()->availableGeometry().size() * 0.85));
}

void SynonymResults::invalidate()
{
    timer_.stop();
    nextLine_ = 0;
    current_ = false;
    model_->clear();
    go_->setEnabled(false);
    if (group_ >= 0 && isVisible()) {
        status_->setText(QStringLiteral("Finding occurrences…"));
        timer_.start(0);
    }
}

void SynonymResults::showGroup(int group)
{
    if (!matcher_ || group < 0 || group >= matcher_->groups().size()) return;
    const bool refresh = !current_ || group_ != group;
    group_ = group;
    shown_ = matcher_->groups().at(group);
    setWindowTitle(QStringLiteral("Occurrences — %1").arg(shown_.aliases.first()));
    show();
    raise();
    activateWindow();
    if (refresh) invalidate();
    view_->setFocus();
}

void SynonymResults::refreshGroup()
{
    if (!matcher_ || group_ < 0) return;
    const auto &groups = matcher_->groups();
    for (int row = 0; row < groups.size(); ++row) {
        if (groups[row].source == shown_.source && groups[row].aliases == shown_.aliases) {
            group_ = row;
            invalidate();
            return;
        }
    }
    reset();
}

void SynonymResults::reset()
{
    group_ = -1;
    hide();
    invalidate();
}

void SynonymResults::hideEvent(QHideEvent *event)
{
    timer_.stop();
    hint_->hide();
    QDialog::hideEvent(event);
}

void SynonymResults::scan()
{
    if (!isVisible() || !document_ || !matcher_ || group_ < 0) return;
    const int first = nextLine_;
    std::vector<Occurrence> added;
    QElapsedTimer slice;
    slice.start();
    auto block = document_->findBlockByNumber(first);
    while (block.isValid()) {
        collect(block, *matcher_, group_, added);
        ++nextLine_;
        block = block.next();
        if (slice.elapsed() >= 6) break;
    }
    // Initial indexing yields to keystrokes and paints between short slices.
    model_->replaceLines(first, first, 0, added);
    if (block.isValid()) {
        timer_.start(0);
    } else {
        current_ = true;
        showCount();
    }
}

void SynonymResults::edited(int position, int removed, int added)
{
    if (!removed && !added) return;
    const int oldCount = lineCount_;
    lineCount_ = document_->blockCount();
    if (group_ < 0) return;
    if (!current_ || !isVisible()) { invalidate(); return; }

    const int final = document_->characterCount() - 1;
    const auto firstBlock = document_->findBlock(std::clamp(position, 0, final));
    const int first = firstBlock.blockNumber();
    const int last = document_->findBlock(int(std::clamp<qint64>(qint64(position) + added, 0, final))).blockNumber();
    const int delta = lineCount_ - oldCount;
    const int oldPast = last + 1 - delta;
    if (first < 0 || last < first || oldPast < first || oldPast > oldCount || last - first > 64) {
        invalidate();
        return;
    }
    std::vector<Occurrence> matches;
    for (auto block = firstBlock; block.isValid() && block.blockNumber() <= last; block = block.next())
        collect(block, *matcher_, group_, matches);
    model_->replaceLines(first, oldPast, delta, matches);
    showCount();
}

void SynonymResults::showCount()
{
    const int n = model_->rowCount();
    status_->setText(n == 1 ? QStringLiteral("1 occurrence") : QStringLiteral("%1 occurrences").arg(n));
    if (n && !view_->currentIndex().isValid()) view_->selectRow(0);
    go_->setEnabled(view_->currentIndex().isValid());
}

void SynonymResults::activate(int row)
{
    if (!current_ || row < 0 || row >= model_->rowCount() || !jumpToMatch) return;
    const auto chosen = model_->index(row, 0);
    const int start = chosen.data(Qt::UserRole).toInt(), end = chosen.data(Qt::UserRole + 1).toInt();
    hide();
    auto *owner = parentWidget()->window();
    owner->raise();
    owner->activateWindow();
    jumpToMatch(start, end);
}

void SynonymResults::showPassageHint(const QModelIndex &index, const QPoint &pointer)
{
    if (!index.isValid()) { hint_->hide(); return; }
    const auto row = index.siblingAtColumn(0);
    if (hint_->isVisible() && hintRow_ == row) return;
    hintRow_ = row;
    leaveHint_.stop();
    auto colors = view_->palette();
    colors.setColor(QPalette::Base, colors.color(QPalette::ToolTipBase));
    colors.setColor(QPalette::Text, colors.color(QPalette::ToolTipText));
    hint_->setPalette(colors);
    hint_->setFont(QToolTip::font());
    auto *screen = QGuiApplication::screenAt(pointer);
    const QRect area = (screen ? screen : view_->screen())->availableGeometry();
    const int frame = 2 * hint_->frameWidth();
    const int width = qBound(1, hint_->fontMetrics().averageCharWidth() * 70 + frame
                               + qCeil(2 * hint_->document()->documentMargin()), qMax(1, area.width() - 8));
    // Measure against the destination width. A hidden QTextEdit otherwise
    // lays out the new text at the width of its previous (or initial) viewport.
    hint_->setLineWrapMode(QTextEdit::FixedPixelWidth);
    hint_->setLineWrapColumnOrWidth(qMax(1, width - frame));
    hint_->setHtml(row.data(Qt::ToolTipRole).toString());
    const int fitted = qMin(width, qCeil(hint_->document()->idealWidth()) + frame + 1);
    const int height = qMin(qMax(1, area.height() * 3 / 4), qCeil(hint_->document()->size().height()) + frame + 1);
    hint_->resize(fitted, height);
    hint_->setLineWrapMode(QTextEdit::WidgetWidth);
    const int y = pointer.y() + 16 + height <= area.bottom() ? pointer.y() + 16 : pointer.y() - height - 4;
    hint_->move(qBound(area.left(), pointer.x() + 4, area.right() - fitted + 1),
                qBound(area.top(), y, area.bottom() - height + 1));
    hint_->show();
    hint_->verticalScrollBar()->setValue(0);
}

bool SynonymResults::eventFilter(QObject *object, QEvent *event)
{
    if (object == view_->viewport()) {
        if (event->type() == QEvent::ToolTip) {
            const auto *help = static_cast<QHelpEvent *>(event);
            showPassageHint(view_->indexAt(help->pos()), help->globalPos());
            return true;
        }
        if (event->type() == QEvent::MouseMove && hint_->isVisible() && !leaveHint_.isActive()
            && view_->indexAt(static_cast<QMouseEvent *>(event)->position().toPoint()).row() != hintRow_.row())
            leaveHint_.start();
        if (event->type() == QEvent::MouseButtonPress) hint_->hide();
    }
    if ((object == view_->viewport() || object == hint_) && event->type() == QEvent::Leave && hint_->isVisible()) {
        // Let the pointer cross the gap to scroll a paragraph taller than the screen.
        leaveHint_.start();
    }
    if (object == view_ && event->type() == QEvent::KeyPress) {
        hint_->hide();
        const auto *key = static_cast<QKeyEvent *>(event);
        if ((key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter) &&
            (key->modifiers() & ~Qt::KeypadModifier) == Qt::NoModifier) {
            activate(view_->currentIndex().row());
            return true;
        }
    }
    return QDialog::eventFilter(object, event);
}
