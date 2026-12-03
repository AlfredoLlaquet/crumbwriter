#ifndef CRUMBWRITER_NAVIGATION_H
#define CRUMBWRITER_NAVIGATION_H

#include "titleoutline.h"
#include <QHash>
#include <QPointer>
#include <QTextCursor>
#include <QWidget>
#include <functional>

class QAction;
class CrumbTitleLabel;
class QDialog;
class QLabel;
class QSettings;
class QToolButton;
class QTreeWidget;
class QTreeWidgetItem;
class ManuscriptEditor;
class PanelSearch;
struct CrumbChange;

class JumpHistory {
public:
    void remember(QTextCursor cursor);
    QTextCursor move(const QTextCursor &from, bool forward);
    void clear();
private:
    QVector<QTextCursor> previous_;
    QVector<QTextCursor> next_;
};

class NavigationPanel final : public QWidget {
public:
    NavigationPanel(ManuscriptEditor *editor, QSettings *settings, QWidget *parent = nullptr);
    void reset();
    void updateCurrent();
    void focusHistory();
    void focusGenres();
    void toggleGenreOrder();
    void setShuffle(bool enabled);
    void showTodayCountDialog();
    std::function<void(int, bool alignTop)> jumpTo;
    std::function<bool(const QString &)> genreOccurrences;
protected:
    void changeEvent(QEvent *event) override;
private:
    void updateMode();
    void updateToday();
    void sizeInformation();
    void rememberVisit(QTextCursor caret);
    void trackInsertedLines(int position, int added);
    void updateModel(const CrumbChange &change);
    bool isVisitLine(int row) const;
    void updateVisit(QTreeWidgetItem *item);
    void updateGenres();
    void filterShuffledGenres();
    bool openVisit();
    bool openGenreOrTitle(bool occurrences);
    ManuscriptEditor *editor_;
    QSettings *settings_;
    QLabel *number_;
    CrumbTitleLabel *title_;
    QLabel *words_;
    QLabel *todayHeading_;
    QLabel *today_;
    QPointer<QDialog> todayDialog_;
    QLabel *genreHeading_;
    QToolButton *genreOrder_;
    QAction *genreMentions_;
    QTreeWidget *visits_;
    QTreeWidget *genres_ = nullptr;
    PanelSearch *historySearch_;
    PanelSearch *genresSearch_;
    QHash<int, QTreeWidgetItem *> visitedLines_;
    TitleOutline outline_;
    bool shuffle_ = false;
    QStringList shuffled_;
    int previousBlockCount_ = 1;
};

#endif
