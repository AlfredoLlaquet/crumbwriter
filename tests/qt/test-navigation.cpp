#include "prettytext.h"
#include "manuscripteditor.h"
#include "navigation.h"

#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QElapsedTimer>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMenu>
#include <QMouseEvent>
#include <QPersistentModelIndex>
#include <QPlainTextEdit>
#include <QScrollBar>
#include <QTreeWidgetItemIterator>
#include <QPushButton>
#include <QSettings>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QThread>
#include <QToolButton>
#include <QTreeWidget>

namespace {
void check(bool passed, const char *message)
{
    if (!passed) qFatal("%s", message);
}

// A closed native menu or modeless dialog can leave this standalone test
// window inactive. Activate only the window and check its actual focus target.
bool receivesFocus(QWidget *target)
{
    if (!target->hasFocus())
        target->window()->activateWindow();
    QElapsedTimer timer;
    timer.start();
    while (!target->hasFocus() && timer.elapsed() < 5000) {
        QApplication::processEvents();
        QThread::msleep(5);
    }
    return target->hasFocus();
}

QStringList displayedNames(QTreeWidget *list)
{
    QStringList names;
    for (int i = 0; i < list->topLevelItemCount(); ++i)
        names.append(list->topLevelItem(i)->text(0));
    return names;
}

QStringList outlineNames(QTreeWidget *list)
{
    QStringList names;
    for (QTreeWidgetItemIterator it(list); *it; ++it)
        names.append((*it)->text(0).section(QStringLiteral("  ·  "), 0, 0));
    return names;
}

void checkHint(NavigationPanel &panel, QLineEdit *search, const QStringList &shortcuts)
{
    QLabel *heading = nullptr;
    for (auto *label : panel.findChildren<QLabel *>())
        if (label->buddy() == search) heading = label;
    check(heading && heading->toolTip() == search->toolTip(), "heading and search field show the same shortcuts");
    QTextDocument tip;
    tip.setHtml(heading->toolTip());
    const auto lines = tip.toPlainText().split(u'\n');
    check(lines.size() == shortcuts.size(), "one action per visible tooltip line");
    int start = 0;
    for (int i = 0; i < lines.size(); ++i) {
        check(lines[i].startsWith(shortcuts[i] + QStringLiteral(" — ")), "shortcut precedes its action");
        QTextCursor at(&tip);
        at.setPosition(start + int(shortcuts[i].size()));
        check(at.charFormat().fontWeight() == QFont::Bold, "shortcut is bold");
        start += int(lines[i].size()) + 1;
    }
}

void key(QWidget *target, Qt::Key code, Qt::KeyboardModifiers mods = {}, const QString &text = {})
{
    QKeyEvent down(QEvent::KeyPress, code, mods, text);
    QKeyEvent up(QEvent::KeyRelease, code, mods, text);
    QApplication::sendEvent(target, &down);
    QApplication::sendEvent(target, &up);
}

QMenu *rightClick(QTreeWidget *tree, QTreeWidgetItem *item, int column = 0)
{
    tree->scrollToItem(item);
    QApplication::processEvents();
    auto *viewport = tree->viewport();
    const auto cell = tree->visualRect(tree->indexFromItem(item, column)).intersected(viewport->rect());
    const auto point = cell.center();
    check(!cell.isEmpty() && tree->itemAt(point) == item, "the pointer targets the visible navigation entry");
    for (auto type : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease}) {
        const auto buttons = type == QEvent::MouseButtonPress ? Qt::RightButton : Qt::NoButton;
        QMouseEvent mouse(type, point, viewport->mapToGlobal(point), Qt::RightButton, buttons, {});
        QApplication::sendEvent(viewport, &mouse);
    }
    QApplication::processEvents();
    auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
    check(menu && tree->currentItem() == item, "first right-click selects the entry and opens its menu");
    return menu;
}
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QTemporaryDir directory;
    check(directory.isValid(), "temporary preference directory");
    const QString path = directory.filePath("settings.ini");
    QSettings settings(path, QSettings::IniFormat);
    QWidget window;
    QHBoxLayout layout(&window);
    ManuscriptEditor editor;
    NavigationPanel panel(&editor, &settings);
    layout.addWidget(&editor);
    layout.addWidget(&panel);
    window.resize(760, 640);
    window.show();
    window.activateWindow();
    app.processEvents();
    panel.jumpTo = [&](int position, bool alignTop) {
        editor.jumpTo(position, !alignTop);
        if (alignTop) editor.topCurrentCrumb();
        editor.setFocus();
    };
    editor.loadText("A Book//Crumb 1: Dream #12: a\nCrumb 2: Scene #2: b\nCrumb 3: Haiku #3: c\n"
                    "Crumb 4: Portrait #2: d");
    auto *list = panel.findChild<QTreeWidget *>("genreList");
    auto *order = panel.findChild<QToolButton *>("genreOrder");
    const QStringList alphabetical{"Dream", "Haiku", "Portrait", "Scene"};
    const QStringList byNumber{"Portrait", "Scene", "Haiku", "Dream"};
    check(!order->isChecked() && displayedNames(list) == alphabetical, "fresh genre order is alphabetical");
    list->setCurrentItem(list->topLevelItem(1));
    order->setFocus();
    key(order, Qt::Key_Space, {}, " ");
    check(order->isChecked() && displayedNames(list) == byNumber &&
          list->currentItem()->text(0) == "Haiku", "Space sorts numeric ordinals and retains the selected genre");

    const QPersistentModelIndex retained(list->currentIndex());
    auto caret = editor.textCursor();
    caret.insertText(" more writing");
    check(retained.isValid() && retained == list->currentIndex(), "a body edit does not rebuild the genre list");
    QSettings reopened(path, QSettings::IniFormat);
    ManuscriptEditor otherEditor;
    NavigationPanel other(&otherEditor, &reopened);
    otherEditor.loadText(editor.manuscriptText());
    check(displayedNames(other.findChild<QTreeWidget *>("genreList")) == byNumber,
          "new panel restores number-then-name order");
    panel.toggleGenreOrder();
    check(displayedNames(list) == alphabetical && list->currentItem()->text(0) == "Haiku",
          "second toggle restores name order and the selection");
    auto *today = panel.findChild<QLabel *>("todayCount");
    app.processEvents();
    const int crumbInformationHeight = today->parentWidget()->height();
    const QString daily = today->text();
    panel.updateCurrent();
    check(daily.startsWith("New today") && today->text() == daily, "ordinary navigation preserves the daily count");
    auto *genreSearch = panel.findChild<QLineEdit *>("genresSearch");
    checkHint(panel, genreSearch, {"Ctrl+Shift+4", "↑ / ↓", "Enter", "Ctrl+Enter", "F6", "Shift+F6", "Shift+F7", "Esc", "F9"});
    panel.focusGenres();
    genreSearch->setText("#2");
    check(receivesFocus(genreSearch) && displayedNames(list) == alphabetical &&
          list->currentItem()->text(0) == "Portrait", "genre number search keeps all genres visible");
    key(genreSearch, Qt::Key_Up);
    check(list->currentItem()->text(0) == "Scene", "previous genre match wraps");
    QString genreRequested;
    panel.genreOccurrences = [&](const QString &genre) { genreRequested = genre; return true; };
    const int beforeSearch = editor.model().crumbCount();
    key(genreSearch, Qt::Key_Return, Qt::ControlModifier);
    check(genreRequested == "Scene" && genreSearch->text().isEmpty() && editor.model().crumbCount() == beforeSearch,
          "Ctrl+Enter finds the selected genre without appending a crumb");
    genreSearch->setText("Portrait");
    auto *genreMenu = rightClick(list, list->topLevelItem(1), 1);
    check(genreMenu->actions().size() == 2 && genreMenu->actions().last()->text().contains("Find all")
          && genreRequested == "Scene" && editor.model().crumbCount() == beforeSearch,
          "right-clicking the number column offers genre operations without invoking either one");
    genreMenu->setActiveAction(genreMenu->actions().last());
    key(genreMenu, Qt::Key_Return);
    check(genreRequested == "Haiku" && editor.model().crumbCount() == beforeSearch,
          "the context menu finds the clicked genre independently of the search match");
    genreSearch->setText("Scene");
    key(genreSearch, Qt::Key_Return);
    check(genreSearch->text().isEmpty() && editor.model().record(4).title == "Scene #3",
          "activation from genre search creates the next crumb and clears the field");
    editor.loadText("A Book//Crumb 1: Owl: first\nCrumb 2: : second\nCrumb 3: Owl: third");
    panel.reset();
    editor.jumpTo(0, false);
    editor.jumpTo(editor.manuscriptText().indexOf("second"), false);
    auto *history = panel.findChild<QTreeWidget *>("visitHistory");
    check(history->columnCount() == 1 && displayedNames(history) == QStringList{"Untitled", "Owl", "Owl"},
          "title-only history keeps duplicate titles at separate destinations and labels an empty title");
    auto *historySearch = panel.findChild<QLineEdit *>("historySearch");
    checkHint(panel, historySearch, {"Ctrl+Shift+3", "↑ / ↓", "Enter or Ctrl+Enter", "Esc", "F9"});
    panel.focusHistory();
    historySearch->setText("oW");
    check(receivesFocus(historySearch) && history->currentItem() == history->topLevelItem(1),
          "history search selects the first case-insensitive substring");
    key(historySearch, Qt::Key_Down);
    key(historySearch, Qt::Key_Return);
    check(editor.textCursor().blockNumber() == 2 && historySearch->text().isEmpty(),
          "second identically titled visit navigates to its own position");
    const int historyPosition = editor.textCursor().position();
    auto *visitMenu = rightClick(history, history->topLevelItem(1));
    check(visitMenu->actions().size() == 1 && visitMenu->actions().first()->text() == "Go to passage"
          && editor.textCursor().position() == historyPosition, "opening a visit menu preserves the manuscript position");
    key(visitMenu, Qt::Key_Escape);

    // A cursor anchored at the previous crumb's end must not travel across
    // the inserted newline, which used to turn two different visits into one.
    editor.loadText("Book//Crumb 1: First: prose.");
    panel.reset();
    editor.appendCrumb();
    check(displayedNames(history) == QStringList{"Untitled", "First"}, "a new untitled crumb joins the previous visit");
    const QPersistentModelIndex newVisit(history->model()->index(0, 0));
    editor.jumpTo(editor.document()->lastBlock().position() + editor.model().record(1).titleStart, false);
    editor.insertLiteral("Second");
    check(displayedNames(history) == QStringList{"Second", "First"} && newVisit.isValid(),
          "the new crumb title updates the same history row");
    auto *titleLabel = panel.findChild<QLabel *>("crumbTitle");
    const int fixedTitleHeight = titleLabel->height();
    const QString longTitle = QStringLiteral("A very long title ").repeated(24).trimmed();
    editor.loadText("Book//Crumb 1: " + longTitle + ": prose.");
    titleLabel->setFocus();
    key(titleLabel, Qt::Key_Return);
    auto *details = panel.findChild<QDialog *>("fullCrumbTitle");
    check(details && !details->isModal() && details->findChild<QPlainTextEdit *>()->toPlainText() == longTitle &&
          titleLabel->accessibleDescription().contains(longTitle) && titleLabel->height() == fixedTitleHeight,
          "a long crumb title occupies two fixed lines and opens in full from the keyboard");
    key(details->findChild<QPlainTextEdit *>(), Qt::Key_Escape);
    check(!details->isVisible(), "Escape closes the expanded crumb title");
    editor.setFocus();
    editor.loadText("A first paragraph.");
    panel.reset();
    editor.appendCrumb();
    editor.insertLiteral("A second paragraph.");
    editor.insertLiteral("\nA third paragraph.\nA fourth paragraph.");
    check(displayedNames(history) == QStringList{"A fourth paragraph.", "A third paragraph.",
                                                "A second paragraph.", "A first paragraph."},
          "newly typed and pasted paragraphs retain their own visits");
    editor.undo();
    check(displayedNames(history) == QStringList{"A second paragraph.", "A first paragraph."},
          "undo removes only the pasted visits");
    editor.redo();
    check(history->topLevelItemCount() == 4, "redo brings back the new visits");

    const QString longParagraph = QString(95, u'x') + QStringLiteral("🦋 the hidden word.");
    const QString novel = "━ Night Inventory\n\nA crow passed.\n– – Wind\n\n" + longParagraph
        + "\nThe seat was empty.\n\n– – Dawn\n\nA visitor knocked.\nNo one answered.\n\n– – Wind\n\nThe bell rang.";
    editor.loadText(novel);
    panel.reset();
    const auto block = [&](int line) { return editor.document()->findBlockByNumber(line); };
    auto *todayHeading = panel.findChild<QLabel *>("todayHeading");
    checkHint(panel, genreSearch, {"Ctrl+Shift+4", "↑ / ↓", "Enter or Ctrl+Enter", "Shift+F7", "Esc", "F9"});
    check(panel.findChild<QLabel *>("genreHeading")->text() == "Titles" &&
          panel.findChild<QLabel *>("currentCrumb")->isHidden() && panel.findChild<QLabel *>("wordCount")->isHidden() &&
          panel.findChild<QLabel *>("crumbTitle")->isHidden() &&
          todayHeading->isVisible() && todayHeading->text() == "New words written today" &&
          today->text() == "0" && today->font().bold(), "generic daily words have their own figure and heading");
    const QStringList documentOrder{"Night Inventory", "Wind", "Dawn", "Wind", "End of document"};
    check(order->isChecked() && outlineNames(list) == documentOrder && list->topLevelItem(0)->childCount() == 3 && list->isColumnHidden(1),
          "title list starts in document order with repeated titles retained");
    panel.focusGenres();
    genreSearch->setText("in");
    check(list->currentItem()->text(0) == "Night Inventory", "typing focuses the first matching heading");
    key(genreSearch, Qt::Key_Up);
    check(list->currentItem() == list->topLevelItem(0)->child(2), "up wraps through heading matches");
    key(genreSearch, Qt::Key_Return, Qt::ControlModifier);
    check(editor.textCursor().blockNumber() == 13 && genreSearch->text().isEmpty() && editor.manuscriptText() == novel,
          "activating the later Wind moves to the heading");
    panel.toggleGenreOrder();
    check(outlineNames(list) == QStringList{"Dawn", "Night Inventory", "Wind", "Wind", "End of document"} &&
          list->currentItem()->text(0).contains("Night Inventory") &&
          list->currentItem() == list->topLevelItem(3), "alphabetical sorting keeps the selected duplicate heading");
    const QPersistentModelIndex heading(list->currentIndex());
    QTextCursor body(block(11));
    body.movePosition(QTextCursor::EndOfBlock);
    body.insertText(" Again.");
    check(heading.isValid() && list->currentIndex() == heading, "a prose edit preserves the title model and selection");
    panel.focusGenres();
    genreSearch->setText("missing heading");
    key(genreSearch, Qt::Key_Return);
    check(receivesFocus(genreSearch), "a missing result keeps keyboard focus in the search field");
    check(!list->currentIndex().isValid() && genreSearch->text() == "missing heading",
          "a missing result cannot navigate to a stale heading");
    const int beforeMissing = editor.textCursor().position();
    list->setCurrentItem(list->topLevelItem(0));
    key(list, Qt::Key_Return);
    check(editor.textCursor().position() == beforeMissing && genreSearch->text() == "missing heading",
          "moving keyboard focus into the list does not turn a missing search into an unrelated jump");
    key(genreSearch, Qt::Key_Escape);
    check(receivesFocus(&editor) && genreSearch->text().isEmpty(), "Escape clears panel search and returns to writing");

    panel.focusGenres();
    genreSearch->setText("end of document");
    key(genreSearch, Qt::Key_Return);
    check(editor.textCursor().position() == editor.document()->characterCount() - 1 && receivesFocus(&editor),
          "the pinned title jumps to the last paragraph's end from the keyboard");

    editor.jumpTo(block(5).position() + 3, false);
    editor.jumpTo(block(6).position(), false);
    editor.jumpTo(block(7).position(), false);
    panel.focusHistory();
    historySearch->setText("hidden word");
    check(history->currentItem() && history->currentItem()->text(0) == QString(95, u'x') + QChar(0x2026) &&
          history->currentItem()->toolTip(0) == longParagraph && !displayedNames(history).contains(QString()),
          "search covers the complete visited paragraph while the list shows its opening without splitting a surrogate");
    key(historySearch, Qt::Key_Return);
    check(editor.textCursor().position() == block(5).position() + 3, "paragraph history restores the exact caret");
    QTextCursor earlier(block(1));
    earlier.insertText("Another passerby.\n");
    editor.jumpTo(block(0).position(), false);
    panel.focusHistory();
    historySearch->setText("hidden word");
    key(historySearch, Qt::Key_Return);
    check(editor.textCursor().position() == block(6).position() + 3,
          "an earlier paragraph insertion carries a saved visit to the same passage");
    earlier.setPosition(block(1).position(), QTextCursor::KeepAnchor);
    earlier.removeSelectedText();

    editor.jumpTo(block(0).position(), false);
    panel.reset();
    editor.startViSelection();
    key(&editor, Qt::Key_J, {}, "j");
    key(&editor, Qt::Key_2, {}, "2");
    check(editor.textCursor().blockNumber() == 2 && displayedNames(history) == QStringList { "Night Inventory" },
        "live movement previews leave visit history intact");
    key(&editor, Qt::Key_Escape);
    check(editor.textCursor().blockNumber() == 0 && history->topLevelItemCount() == 1,
          "canceling a movement creates no visit");
    editor.startViSelection();
    key(&editor, Qt::Key_J, {}, "j");
    key(&editor, Qt::Key_2, {}, "2");
    key(&editor, Qt::Key_Return);
    check(displayedNames(history) == QStringList { "A crow passed.", "Night Inventory" },
        "accepting a movement records only the committed destination");

    QTextCursor prefix(block(0));
    prefix.insertText("Book//");
    check(!panel.findChild<QLabel *>("currentCrumb")->isHidden() && !order->isChecked() &&
          genreSearch->placeholderText() == "Search genres", "a live mode switch restores the independent genre order");
    prefix.setPosition(0, QTextCursor::KeepAnchor);
    prefix.removeSelectedText();
    check(!order->isChecked() && outlineNames(list).first() == "Dawn" &&
          genreSearch->placeholderText() == "Search titles", "returning to generic mode restores the title order");

    QElapsedTimer layoutTime;
    layoutTime.start();
    while (today->parentWidget()->height() >= crumbInformationHeight && layoutTime.elapsed() < 5000) {
        app.processEvents();
        QThread::msleep(3);
    }
    check(today->parentWidget()->height() < crumbInformationHeight,
          "Generic mode gives the freed information-panel space to its navigation lists");

    editor.loadText("━ The book\n\n— Part A\n\n– – Chapter A\n\n– – – Section A\n\n"
                    "– – – – Detail A\n\nSome text.\n— Part B\n\n– – Chapter A\n\nLast.");
    if (!order->isChecked()) panel.toggleGenreOrder();
    auto *book = list->topLevelItem(0);
    auto *part = list->topLevelItem(1);
    auto *chapter = part->child(0);
    auto *section = chapter->child(0);
    auto *detail = section->child(0);
    check(book->childCount() == 0 && detail->text(0) == "Detail A" && list->topLevelItemCount() == 4,
          "the main title and other level-one headings are peers with subheadings at their own levels");
    window.activateWindow();
    app.processEvents();
    editor.setFocus();
    editor.jumpTo(block(9).position(), false);
    check(receivesFocus(&editor) && list->currentItem() == detail, "a marker line selects its section without taking focus");
    editor.jumpTo(block(10).position(), false);
    check(receivesFocus(&editor) && list->currentItem() == detail, "body paragraphs follow their nearest heading");
    part->setExpanded(false);
    panel.focusGenres();
    genreSearch->setText("Detail");
    check(part->isExpanded() && list->currentItem() == detail && editor.textCursor().blockNumber() == 10,
          "a title search reveals a match inside a closed branch without moving the manuscript caret");
    key(genreSearch, Qt::Key_Escape);
    const int titlePosition = editor.textCursor().position();
    auto *titleMenu = rightClick(list, detail);
    check(titleMenu->actions().size() == 1 && titleMenu->actions().first()->text() == "Go to passage"
          && editor.textCursor().position() == titlePosition, "a nested Generic title offers its own navigation menu");
    key(titleMenu, Qt::Key_Escape);
    panel.toggleGenreOrder();
    check(list->currentItem()->text(0).contains("Detail A  ·  Part A › Chapter A › Section A"),
          "alphabetical view supplies visible parent context");
    panel.focusGenres();
    genreSearch->setText("The book");
    check(list->currentItem()->text(0) == "The book", "a parent context does not mask a title match");
    key(genreSearch, Qt::Key_Return);
    check(editor.textCursor().positionInBlock() == 2 && receivesFocus(&editor),
          "the main title lands at its first visible character");

    editor.loadText(QStringLiteral("A paragraph.\n").repeated(75) + QStringLiteral("— Final section\nThe end."));
    panel.focusGenres();
    genreSearch->setText("Final section");
    key(genreSearch, Qt::Key_Return);
    check(editor.textCursor().blockNumber() == 75 &&
          editor.cursorForPosition(QPoint(2, 1)).blockNumber() == 75,
          "choosing a title near the end puts it at the top of the writing view");

    editor.loadText("━ The «Moon»\n\n— The «sound» of snow\n\nA final «line».");
    check(list->findItems("The Moon", Qt::MatchExactly).size() == 1 &&
          history->topLevelItem(0)->text(0) == "A final line.",
          "paired emphasis marks disappear from the title index and paragraph visits");
    editor.loadText(QStringLiteral("Before\n") + PrettyText::rule() + "\nAfter");
    editor.jumpTo(0, false);
    editor.jumpTo(editor.document()->findBlockByNumber(1).position(), false);
    check(history->findItems(PrettyText::rule(), Qt::MatchExactly).isEmpty()
          && history->findItems(QString(), Qt::MatchExactly).isEmpty(), "a divider is never a visit");

    auto table = PrettyTable::Table::create(2, 2, 25, PrettyTable::Border::Fine).value();
    table.rows = {{"One long passage with several words and a break\nSecond paragraph", "Other cell"}, {"Next row", ""}};
    editor.loadText(QStringLiteral("Before\n") + table.render().lines.join(u'\n') + "\nAfter");
    panel.reset();
    auto visitCell = [&](PrettyTable::Position cell) {
        const auto grid = editor.tableAt(editor.document()->findBlockByNumber(1)).value();
        const auto point = grid.parsed.layout.source(cell);
        const int position = editor.document()->findBlockByNumber(1 + point.line).position() + point.offset;
        editor.jumpTo(position, false);
        return position;
    };
    visitCell({0,0,3});
    visitCell({0,0,45});
    int lastCell = visitCell({0,1,4});
    visitCell({1,0,2});
    const QString rowPreview = "One long passage with several words and a break Second paragraph Other cell";
    check(displayedNames(history) == QStringList{"Next row", rowPreview, "After"}, "visited table rows have one text-only entry each, across cells, wraps and paragraph breaks");
    editor.resize(310, 460);
    panel.focusHistory();
    historySearch->setText("Other cell");
    key(historySearch, Qt::Key_Return);
    check(editor.textCursor().position() == lastCell, "a row visit restores the last cell and exact caret after rewrapping");
    visitCell({0,0,1});
    QKeyEvent word(QEvent::KeyPress, Qt::Key_A, Qt::NoModifier, " added words ");
    QApplication::sendEvent(&editor, &word);
    check(history->topLevelItemCount() == 3 && history->topLevelItem(0)->text(0).contains("added words"),
          "inserting physical lines updates the row preview without adding history entries");
    editor.loadText("An opening sentence.\n— Only section\n\nEnd.");
    editor.jumpTo(0, false);
    check(!list->currentItem() && editor.textCursor().position() == 0,
          "prose before the first real heading does not select an unrelated title or the end command");

    QLocale::setDefault(QLocale(QLocale::Spanish, QLocale::Spain));
    editor.loadText(QStringLiteral("Book\n") + QStringLiteral("word ").repeated(1233) + "word");
    QTextCursor remove(block(1));
    remove.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
    remove.removeSelectedText();
    check(today->text() == QStringLiteral("-1.234") &&
          today->toolTip().contains(today->text()) && !today->accessibleDescription().isEmpty(),
          "signed daily word totals include the desktop thousands separator even at four digits");
    panel.showTodayCountDialog();
    auto *dialog = panel.findChild<QDialog *>("todayCountDialog");
    auto *value = dialog->findChild<QLineEdit *>("todayCountValue");
    auto *resetCount = dialog->findChild<QPushButton *>("resetTodayCount");
    check(!dialog->isModal() && value->selectedText() == today->text(), "daily count is preselected in a modeless form");
    const auto *buttons = dialog->findChild<QDialogButtonBox *>();
    for (auto *button : buttons->buttons())
        if (buttons->buttonRole(button) == QDialogButtonBox::AcceptRole)
            check(button->isEnabled(), "the field accepts the localized, grouped count it displays");
    resetCount->click();
    check(value->text() == "0" && today->text() == "-1.234", "zero can be reviewed before accepting");
    value->setText("-42");
    key(value, Qt::Key_Return);
    check(today->text() == "-42" && !dialog->isVisible(), "Enter applies a signed generic count");
    QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    editor.loadText("Novel\n– – End title\n\n");
    panel.focusGenres();
    genreSearch->setText("end of document");
    key(genreSearch, Qt::Key_Return);
    check(editor.textCursor().blockNumber() == 1 && editor.textCursor().positionInBlock() == 13,
        "end destination excludes trailing blanks and the closing title marker");
    editor.loadText("Manuscript//Crumb 1: Title: Words.");
    panel.showTodayCountDialog();
    dialog = panel.findChild<QDialog *>("todayCountDialog");
    value = dialog->findChild<QLineEdit *>("todayCountValue");
    value->setText("-1");
    key(value, Qt::Key_Return);
    check(dialog->isVisible() && editor.model().todayCount() == 0, "a negative crumb count cannot be accepted");
    key(value, Qt::Key_Escape);
    check(!dialog->isVisible(), "Escape cancels a count adjustment");
    return 0;
}
