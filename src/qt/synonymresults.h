#pragma once

#include "synonymmatch.h"
#include <QDialog>
#include <QPersistentModelIndex>
#include <QPointer>
#include <QTimer>
#include <functional>

class QLabel;
class QPushButton;
class QTableView;
class QTextDocument;
class QTextEdit;
class SynonymMatchModel;

// The result list belongs to one manuscript. Rows use UTF-16 manuscript
// offsets derived from the shared paragraph cache.
class SynonymResults final : public QDialog {
public:
    SynonymResults(QTextDocument *document, SynonymMatcher *matcher, QWidget *parent);
    void showGroup(int group);
    void reset();
    void refreshGroup();
    std::function<void(int, int)> jumpToMatch;

protected:
    bool eventFilter(QObject *object, QEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private:
    void invalidate();
    void scan();
    void edited(int position, int removed, int added);
    void showCount();
    void activate(int row);
    void showPassageHint(const QModelIndex &index, const QPoint &pointer);
    QPointer<QTextDocument> document_;
    QPointer<SynonymMatcher> matcher_;
    SynonymMatchModel *model_;
    QTableView *view_;
    QTextEdit *hint_;
    QPersistentModelIndex hintRow_;
    QTimer leaveHint_;
    QLabel *status_;
    QPushButton *go_;
    QTimer timer_;
    int group_ = -1;
    SynonymGroup shown_;
    int nextLine_ = 0;
    int lineCount_ = 0;
    bool current_ = false;
};
