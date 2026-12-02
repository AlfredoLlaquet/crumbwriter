#include "panelsearch.h"
#include "commandicons.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QContextMenuEvent>
#include <QKeyEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QTreeView>

namespace {
constexpr char sidebarEntryMenu[] = "crumbwriterSidebarEntryMenu";

bool handleMenuClick(QMenu *menu, QMouseEvent *mouse, QWidget *sourceViewport)
{
    if (mouse->button() != Qt::RightButton) return false;
    // X11 may open the menu from a context request, then send the same right double-click to the popup.
    const bool visible = menu->isVisible();
    if (visible && menu->rect().contains(mouse->position().toPoint())) return mouse->type() == QEvent::MouseButtonDblClick;
    const QPoint global = mouse->globalPosition().toPoint();
    auto *viewport = QApplication::widgetAt(global);
    auto *view = viewport ? qobject_cast<QAbstractItemView *>(viewport->parentWidget()) : nullptr;
    if (!view || viewport != view->viewport() || view->contextMenuPolicy() != Qt::CustomContextMenu) return false;
    // X11 may deliver a new click to a dismissed popup. Recover only over a sidebar in the same manuscript.
    if (!visible && (QApplication::activePopupWidget() || view->window() != sourceViewport->window()
                     || !view->property(sidebarEntryMenu).toBool())) return false;
    const QPoint point = viewport->mapFromGlobal(global);
    if (!view->indexAt(point).isValid()) return false;
    // A popup normally dismisses itself on an outside press and absorbs the whole click.
    // Keep its grab through release. A hidden popup may receive just the press or double-click.
    if (!visible || mouse->type() == QEvent::MouseButtonRelease) {
        if (visible) menu->close();
        QContextMenuEvent request(QContextMenuEvent::Other, point, global);
        QApplication::sendEvent(viewport, &request);
    }
    return true;
}

QModelIndex lastDescendant(QModelIndex index)
{
    while (index.isValid()) {
        const int children = index.model()->rowCount(index);
        if (!children) break;
        index = index.model()->index(children - 1, 0, index);
    }
    return index;
}

// Traverse the model in displayed order. Closed branches remain searchable.
QModelIndex adjacent(const QAbstractItemModel *model, QModelIndex current, bool forward)
{
    if (forward) {
        if (!current.isValid() || model->rowCount(current)) return model->index(0, 0, current);
        while (current.isValid()) {
            const auto sibling = current.siblingAtRow(current.row() + 1);
            if (sibling.isValid()) return sibling;
            current = current.parent();
        }
        return model->index(0, 0);
    }
    if (current.isValid()) {
        if (current.row() > 0) return lastDescendant(current.siblingAtRow(current.row() - 1));
        if (current.parent().isValid()) return current.parent();
    }
    return lastDescendant(model->index(model->rowCount() - 1, 0));
}
}

PanelSearch::PanelSearch(QAbstractItemView *view, QWidget *parent, int role)
    : PromptLineEdit(parent), view_(view), role_(role)
{
    CommandIcons::addSearchClearButton(this);
    view_->installEventFilter(this);
    view_->viewport()->installEventFilter(this);
    view_->setContextMenuPolicy(Qt::CustomContextMenu);
    view_->setProperty(sidebarEntryMenu, true);
    connect(view_, &QWidget::customContextMenuRequested, this, &PanelSearch::openEntryMenu);
    connect(this, &QLineEdit::textChanged, this, [this](const QString &query) {
        if (query.isEmpty()) refresh();
        else seek(1, false);
    });
}

QString PanelSearch::shortcutHint(const QStringList &actions)
{
    return QStringLiteral("<qt><p style=\"white-space: pre\">%1</p></qt>").arg(actions.join(QStringLiteral("<br>")));
}

void PanelSearch::focusSearch()
{
    setFocus(Qt::ShortcutFocusReason);
    selectAll();
    refresh();
}

bool PanelSearch::matches(const QModelIndex &index) const
{
    if (!index.isValid() || !(index.flags() & Qt::ItemIsEnabled)) return false;
    if (text().isEmpty()) return true;
    const auto *model = index.model();
    for (int column = 0; column < model->columnCount(); ++column) {
        if (index.siblingAtColumn(column).data(role_).toString().contains(text(), Qt::CaseInsensitive))
            return true;
    }
    return false;
}

void PanelSearch::seek(int step, bool fromCurrent)
{
    const auto *model = view_->model();
    if (!model) return;
    const auto first = adjacent(model, fromCurrent ? view_->currentIndex().siblingAtColumn(0)
                                                   : QModelIndex(), step > 0);
    auto index = first;
    while (index.isValid()) {
        if (matches(index)) {
            if (auto *tree = qobject_cast<QTreeView *>(view_)) {
                for (auto parent = index.parent(); parent.isValid(); parent = parent.parent())
                    tree->expand(parent);
            }
            view_->setCurrentIndex(index);
            view_->scrollTo(index);
            setAccessibleDescription({});
            return;
        }
        index = adjacent(model, index, step > 0);
        if (index == first) break;
    }
    view_->selectionModel()->clear();
    setAccessibleDescription(text().isEmpty() ? QString() : tr("No matching item."));
}

void PanelSearch::refresh()
{
    if (!matches(view_->currentIndex())) seek(1, false);
}

void PanelSearch::activateCurrent(bool alternate)
{
    const auto current = view_->currentIndex();
    if (current.isValid() && (current.flags() & Qt::ItemIsEnabled) && activateRow && activateRow(alternate))
        clear();
}

bool PanelSearch::handleKey(QKeyEvent *key, bool inField)
{
    const auto mods = key->modifiers() & ~Qt::KeypadModifier;
    if ((key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter) &&
        (mods == Qt::NoModifier || mods == Qt::ControlModifier)) {
        if (matches(view_->currentIndex())) activateCurrent(mods == Qt::ControlModifier);
        return true;
    }
    if (mods != Qt::NoModifier) return false;
    if ((inField || !text().isEmpty()) && (key->key() == Qt::Key_Up || key->key() == Qt::Key_Down)) {
        seek(key->key() == Qt::Key_Up ? -1 : 1, true);
        return true;
    }
    if (key->key() == Qt::Key_Escape && returnToEditor) {
        clear();
        returnToEditor();
        return true;
    }
    return false;
}

void PanelSearch::keyPressEvent(QKeyEvent *key)
{
    if (handleKey(key, true)) key->accept();
    else QLineEdit::keyPressEvent(key);
}

void PanelSearch::openEntryMenu(const QPoint &position)
{
    // A native context request can reach the previously hovered view. indexAt also resolves offscreen rows.
    if (!view_->viewport()->rect().contains(position)) return;
    const auto index = view_->indexAt(position);
    if (!showEntryMenu || !index.isValid() || !(index.flags() & Qt::ItemIsEnabled)) return;
    view_->setCurrentIndex(index);
    showEntryMenu(view_->viewport()->mapToGlobal(position));
}

bool PanelSearch::eventFilter(QObject *object, QEvent *event)
{
    if (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::MouseButtonRelease
        || event->type() == QEvent::MouseButtonDblClick) {
        if (auto *menu = qobject_cast<QMenu *>(object)) return handleMenuClick(menu, static_cast<QMouseEvent *>(event), view_->viewport());
    }
    if (object == view_->viewport()) {
        switch (event->type()) {
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonDblClick:
            rightButtonDown_ = static_cast<QMouseEvent *>(event)->button() == Qt::RightButton;
            if (rightButtonDown_) return true;
            break;
        case QEvent::MouseButtonRelease: {
            const auto *mouse = static_cast<QMouseEvent *>(event);
            if (mouse->button() != Qt::RightButton) break;
            rightButtonDown_ = false;
            openEntryMenu(mouse->position().toPoint());
            return true;
        }
        default: break;
        }
    }
    if ((object == view_ || object == view_->viewport()) && event->type() == QEvent::ContextMenu) {
        const auto *request = static_cast<QContextMenuEvent *>(event);
        // Desktop backends may deliver this before or after a physical right-button release.
        if (request->reason() == QContextMenuEvent::Mouse && (rightButtonDown_ || QApplication::activePopupWidget()))
            return true;
        if (request->reason() == QContextMenuEvent::Keyboard) {
            const auto index = view_->currentIndex();
            if (index.isValid()) {
                view_->scrollTo(index);
                const auto visible = view_->visualRect(index).intersected(view_->viewport()->rect());
                if (!visible.isEmpty()) openEntryMenu(visible.center());
            }
            return true;
        }
    }
    if (object == view_ && event->type() == QEvent::KeyPress &&
        handleKey(static_cast<QKeyEvent *>(event), false)) return true;
    return PromptLineEdit::eventFilter(object, event);
}
