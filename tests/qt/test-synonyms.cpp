#include "synonymfile.h"
#include "synonymmatch.h"
#include "synonympanel.h"

#include <QApplication>
#include <QCheckBox>
#include <QContextMenuEvent>
#include <QDialog>
#include <QFile>
#include <QHBoxLayout>
#include <QHelpEvent>
#include <QKeyEvent>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QMenu>
#include <QMouseEvent>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QScreen>
#include <QTableView>
#include <QTextBlock>
#include <QTextEdit>
#include <QTemporaryDir>
#include <QThread>
#include <QToolButton>
#include <QWindow>
#include <QWheelEvent>
#include <QElapsedTimer>
#include <cstdio>

namespace {
void check(bool ok, const char *why)
{
    if (!ok) qFatal("Synonym test: %s", why);
}

QByteArray read(const QString &path)
{
    QFile file(path);
    check(file.open(QIODevice::ReadOnly), "cannot read test file");
    return file.readAll();
}

void write(const QString &path, const QByteArray &bytes)
{
    QFile file(path);
    check(file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size(), "cannot write test fixture");
}

void settle()
{
    QApplication::processEvents();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}
bool waitFor(const std::function<bool()> &ready)
{
    QElapsedTimer clock;
    clock.start();
    while (!ready() && clock.elapsed() < 5000) {
        settle();
        QThread::msleep(3);
    }
    return ready();
}

void activateWindowAndWait(QWidget &window)
{
    window.activateWindow();
    check(waitFor([&] {
        auto *handle = window.windowHandle();
        return handle && handle->isExposed() && QGuiApplication::focusWindow() == handle && window.isActiveWindow();
    }), "the test window is exposed and owns native keyboard focus");
}

void key(QWidget *target, Qt::Key key, Qt::KeyboardModifiers mods = Qt::NoModifier, const QString &text = {})
{
    QKeyEvent press(QEvent::KeyPress, key, mods, text);
    QApplication::sendEvent(target, &press);
    QKeyEvent release(QEvent::KeyRelease, key, mods, text);
    QApplication::sendEvent(target, &release);
    settle();
}

void mouse(QWidget *target, QEvent::Type type, Qt::MouseButton button, const QPoint &point)
{
    const auto buttons = type == QEvent::MouseButtonRelease ? Qt::NoButton : button;
    auto *window = target->window()->windowHandle();
    const auto global = target->mapToGlobal(point);
    QMouseEvent event(type, window->mapFromGlobal(global), global, button, buttons, {});
    QApplication::sendEvent(window, &event);
}

void nativeContext(QWidget *target, QContextMenuEvent::Reason reason, const QPoint &point)
{
    QContextMenuEvent event(reason, point, target->mapToGlobal(point));
    QApplication::sendEvent(target, &event);
}

QModelIndex uncoveredEntry(QListView *list, QMenu *menu, const QModelIndex &skip = {})
{
    auto *viewport = list->viewport();
    for (int row = 0; row < list->model()->rowCount(); ++row) {
        const auto candidate = list->model()->index(row, 0);
        const auto center = list->visualRect(candidate).center();
        if (candidate != skip && viewport->rect().contains(center)
            && !menu->frameGeometry().contains(viewport->mapToGlobal(center))) return candidate;
    }
    return {};
}

void queuedSidebarClicks(QListView *list, QMenu *menu, QListView *peer, QMenu *peerMenu, QPlainTextEdit &editor)
{
    const auto current = list->currentIndex();
    const auto global = list->viewport()->mapToGlobal(list->visualRect(current).center());
    check(!menu->isVisible() && QApplication::widgetAt(global) == list->viewport(),
          "after Escape the visible row lies underneath the dismissed menu");
    int openings = 0;
    QObject scope;
    QObject::connect(menu, &QMenu::aboutToShow, &scope, [&] { ++openings; });
    auto queuedMouse = [&](QEvent::Type type, const QPoint &at) {
        const auto buttons = type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::RightButton;
        QMouseEvent event(type, menu->mapFromGlobal(at), at, Qt::RightButton, buttons, {});
        QApplication::sendEvent(menu, &event);
    };
    // X11 may already have queued the second gesture for the old popup's native window.
    mouse(menu, QEvent::MouseButtonDblClick, Qt::RightButton, menu->mapFromGlobal(global));
    check(QApplication::activePopupWidget() == menu && list->currentIndex() == current && openings == 1,
          "a double-click queued for the hidden popup window reopens the row even without a release");
    queuedMouse(QEvent::MouseButtonRelease, global);
    check(QApplication::activePopupWidget() == menu && openings == 1, "the release leaves the reopened menu in place");
    key(menu, Qt::Key_Escape);
    queuedMouse(QEvent::MouseButtonRelease, global);
    check(QApplication::activePopupWidget() == menu && openings == 2,
          "a release delivered directly to the dismissed menu can also open the row beneath it");
    key(menu, Qt::Key_Escape);

    const auto peerPoint = peer->viewport()->rect().center();
    const auto row = peer->indexAt(peerPoint);
    const auto peerGlobal = peer->viewport()->mapToGlobal(peerPoint);
    check(row.isValid() && QApplication::widgetAt(peerGlobal) == peer->viewport(), "the other sidebar has an exposed row");
    mouse(menu, QEvent::MouseButtonDblClick, Qt::RightButton, menu->mapFromGlobal(peerGlobal));
    queuedMouse(QEvent::MouseButtonRelease, peerGlobal);
    check(QApplication::activePopupWidget() == peerMenu && peer->currentIndex() == row && openings == 2,
          "a queued click on the other sidebar opens that row's own menu");
    key(peerMenu, Qt::Key_Escape);

    const auto editorGlobal = editor.viewport()->mapToGlobal(editor.viewport()->rect().center());
    queuedMouse(QEvent::MouseButtonRelease, editorGlobal);
    check(!QApplication::activePopupWidget() && openings == 2, "a dismissed menu cannot intercept clicks on the editor");
    QMenu unrelated(&editor);
    unrelated.addAction("Unrelated action");
    unrelated.popup(editorGlobal);
    queuedMouse(QEvent::MouseButtonDblClick, global);
    queuedMouse(QEvent::MouseButtonRelease, global);
    check(QApplication::activePopupWidget() == &unrelated && openings == 2,
          "the dismissed menu cannot replace another active popup");
    key(&unrelated, Qt::Key_Escape);

    QListWidget otherList(editor.viewport());
    otherList.setContextMenuPolicy(Qt::CustomContextMenu);
    otherList.addItem("Other row");
    otherList.show();
    const auto otherGlobal = otherList.viewport()->mapToGlobal(otherList.visualItemRect(otherList.item(0)).center());
    int outsideRequests = 0;
    QObject::connect(&otherList, &QWidget::customContextMenuRequested, &scope, [&] { ++outsideRequests; });
    check(QApplication::widgetAt(otherGlobal) == otherList.viewport(), "the unrelated list has an exposed row");
    queuedMouse(QEvent::MouseButtonRelease, otherGlobal);
    check(!QApplication::activePopupWidget() && !outsideRequests, "a queued click cannot redirect into an unrelated list");
}

void sidebarMenus(const QString &dir)
{
    QWidget window;
    QHBoxLayout layout(&window);
    QPlainTextEdit editor;
    SynonymPanel panel(editor.document());
    QLineEdit otherWindow;
    layout.addWidget(&panel);
    layout.addWidget(&editor);
    window.resize(520, 430);
    QByteArray names;
    for (int i = 0; i < 36; ++i)
        names += "Name " + QByteArray::number(i).rightJustified(2, '0') + '\n';
    names += "Zeta, Zed\n";
    const auto path = dir + "/menus.txt";
    write(path + ".characters", names);
    write(path + ".recurring", names);
    check(panel.openManuscript(path), "open scrollable term lists");
    QStringList insertions;
    panel.insertSynonym = [&](const QString &name) { insertions.append(name); };
    int restores = 0;
    panel.returnToEditor = [&] { ++restores; window.activateWindow(); editor.setFocus(); };
    window.show();
    activateWindowAndWait(window);
    auto *characters = panel.findChild<QListView *>("charactersList");
    auto *recurring = panel.findChild<QListView *>("recurringList");
    const auto recurringRow = recurring->model()->index(2, 0);
    const auto global = recurring->viewport()->mapToGlobal(recurring->visualRect(recurringRow).center());
    const auto outside = characters->viewport()->mapFromGlobal(global);
    const auto initialCharacter = characters->currentIndex();
    check(!characters->viewport()->rect().contains(outside), "the pointer is outside the previous term list");
    nativeContext(characters->viewport(), QContextMenuEvent::Mouse, outside);
    check(!QApplication::activePopupWidget() && characters->currentIndex() == initialCharacter,
          "a native request delivered to the previous panel cannot open an offscreen term");
    for (const QString &id : {QStringLiteral("characters"), QStringLiteral("recurring")}) {
        auto *list = panel.findChild<QListView *>(id + "List");
        auto *search = panel.findChild<QLineEdit *>(id + "Search");
        auto *menu = panel.findChild<QToolButton *>(id + "Menu")->menu();
        int openings = 0;
        const auto connection = QObject::connect(menu, &QMenu::aboutToShow, &window, [&] { ++openings; });
        auto *viewport = list->viewport();
        for (int timing = 0; timing < 4; ++timing) {
            const int rows[] = {2, 2, 31, 15};
            const auto target = list->model()->index(rows[timing], 0);
            if (timing == 0) {
                editor.setFocus();
                list->setCurrentIndex(list->model()->index(0, 0));
            } else if (timing == 1) {
                list->setFocus();
            } else if (timing == 2) {
                search->setFocus();
                search->setText("Name 04");
                check(list->currentIndex().row() == 4, "search sets a different active target before the click");
            } else {
                otherWindow.show();
                activateWindowAndWait(otherWindow);
                otherWindow.setFocus();
                check(waitFor([&] { return otherWindow.hasFocus(); }), "another window owns keyboard focus before the first right-click");
            }
            list->scrollTo(target, QAbstractItemView::PositionAtCenter);
            settle();
            const QPoint point = list->visualRect(target).center();
            check(viewport->rect().contains(point) && list->indexAt(point) == target, "target is under the pointer");
            if (timing == 2) check(list->verticalScrollBar()->value() > 0, "test right-clicks a scrolled row");
            mouse(viewport, QEvent::MouseButtonPress, Qt::RightButton, point);
            if (timing == 3) {
                activateWindowAndWait(window);
            }
            if (timing == 1) nativeContext(viewport, QContextMenuEvent::Mouse, point);
            mouse(viewport, QEvent::MouseButtonRelease, Qt::RightButton, point);
            if (timing == 2) nativeContext(viewport, QContextMenuEvent::Mouse, point);
            settle();
            check(QApplication::activePopupWidget() == menu && list->currentIndex() == target
                  && openings == timing + 1 && insertions.isEmpty(),
                  "first right-click opens one operations menu for the target without inserting it");
            if (timing == 2) {
                check(search->text() == "Name 04", "opening the menu preserves the search text");
                QAction *edit = nullptr;
                for (auto *action : menu->actions())
                    if (action->text().startsWith("&Edit")) edit = action;
                check(edit && edit->isEnabled(), "the clicked entry can be edited directly");
                menu->setActiveAction(edit);
                key(menu, Qt::Key_Return);
                auto *dialog = panel.findChild<QDialog *>(id + "EditDialog");
                check(dialog && dialog->isVisible()
                      && dialog->findChild<QLineEdit *>("synonymText")->text() == "Name 31",
                      "Edit acts on the scrolled entry rather than the search match");
                dialog->reject();
            } else {
                key(menu, Qt::Key_Escape);
            }
            settle();
        }
        search->clear();
        list->setFocus();
        const auto current = list->currentIndex();
        nativeContext(viewport, QContextMenuEvent::Keyboard, QPoint(-1, -1));
        check(QApplication::activePopupWidget() == menu && list->currentIndex() == current && openings == 5,
              "a keyboard context request uses the current item independently of the pointer");
        key(menu, Qt::Key_Escape);
        const auto point = list->visualRect(current).center();
        nativeContext(viewport, QContextMenuEvent::Mouse, point);
        check(QApplication::activePopupWidget() == menu && openings == 6,
              "a standalone system context request still opens the menu after a previous physical click");
        const auto popupPoint = menu->mapFromGlobal(viewport->mapToGlobal(point));
        mouse(menu, QEvent::MouseButtonDblClick, Qt::RightButton, popupPoint);
        mouse(menu, QEvent::MouseButtonRelease, Qt::RightButton, popupPoint);
        settle();
        check(QApplication::activePopupWidget() == menu && list->currentIndex() == current && openings == 6,
              "the right double-click arriving after an X11 context request leaves the requested menu open");
        const auto neighbor = uncoveredEntry(list, menu, current);
        check(neighbor.isValid(), "another entry is visible outside the open menu");
        const auto neighborPoint = list->visualRect(neighbor).center();
        mouse(viewport, QEvent::MouseButtonPress, Qt::RightButton, neighborPoint);
        mouse(viewport, QEvent::MouseButtonRelease, Qt::RightButton, neighborPoint);
        settle();
        check(QApplication::activePopupWidget() == menu && list->currentIndex() == neighbor && openings == 7,
              "right-clicking an uncovered neighbor moves the open menu to that entry on the first click");
        key(menu, Qt::Key_Escape);
        auto *peer = list == characters ? recurring : characters;
        auto *peerMenu = panel.findChild<QToolButton *>(list == characters ? "recurringMenu" : "charactersMenu")->menu();
        queuedSidebarClicks(list, menu, peer, peerMenu, editor);
        mouse(viewport, QEvent::MouseButtonPress, Qt::LeftButton, point);
        mouse(viewport, QEvent::MouseButtonRelease, Qt::LeftButton, point);
        check(QApplication::activePopupWidget() == nullptr && insertions == QStringList{current.data().toString()},
              "a subsequent left-click inserts the clicked term once");
        insertions.clear();
        QObject::disconnect(connection);
    }
    {
        SynonymPanel otherManuscript(editor.document());
        check(otherManuscript.openManuscript(path), "open a second window with its own term panels");
        otherManuscript.resize(400, 460);
        otherManuscript.show();
        activateWindowAndWait(otherManuscript);
        auto *otherList = otherManuscript.findChild<QListView *>("charactersList");
        const auto row = otherList->model()->index(1, 0);
        const auto at = otherList->viewport()->mapToGlobal(otherList->visualRect(row).center());
        check(QApplication::widgetAt(at) == otherList->viewport(), "the second window's row is under the pointer");
        auto *old = panel.findChild<QToolButton *>("charactersMenu")->menu();
        QMouseEvent release(QEvent::MouseButtonRelease, old->mapFromGlobal(at), at, Qt::RightButton, Qt::NoButton, {});
        QApplication::sendEvent(old, &release);
        check(!QApplication::activePopupWidget(), "an old popup cannot forward an event into a different manuscript");
    }
    activateWindowAndWait(window);
    const auto synonyms = characters->model()->index(characters->model()->rowCount() - 1, 0);
    characters->scrollTo(synonyms);
    settle();
    const auto aliasPoint = characters->visualRect(synonyms).center();
    mouse(characters->viewport(), QEvent::MouseButtonPress, Qt::LeftButton, aliasPoint);
    mouse(characters->viewport(), QEvent::MouseButtonRelease, Qt::LeftButton, aliasPoint);
    settle();
    auto *choices = qobject_cast<QMenu *>(QApplication::activePopupWidget());
    check(choices && choices->objectName() == "charactersInsertionChoices", "a left-click on a group offers its aliases");
    const int beforeSwitch = restores;
    const auto target = uncoveredEntry(recurring, choices);
    check(target.isValid(), "a recurring entry is visible outside the Characters chooser");
    const auto recurringPoint = recurring->visualRect(target).center();
    mouse(recurring->viewport(), QEvent::MouseButtonPress, Qt::RightButton, recurringPoint);
    mouse(recurring->viewport(), QEvent::MouseButtonRelease, Qt::RightButton, recurringPoint);
    settle();
    auto *operations = panel.findChild<QToolButton *>("recurringMenu")->menu();
    check(QApplication::activePopupWidget() == operations && recurring->currentIndex() == target
          && insertions.isEmpty() && restores == beforeSwitch,
          "right-click transfers the chooser to the other panel's entry menu without inserting or refocusing the editor");
    key(operations, Qt::Key_Escape);
    check(panel.openManuscript(dir + "/empty-lists.txt"), "open empty term lists");
    for (auto *list : panel.findChildren<QListView *>()) {
        auto *viewport = list->viewport();
        const auto point = viewport->rect().center();
        mouse(viewport, QEvent::MouseButtonPress, Qt::RightButton, point);
        mouse(viewport, QEvent::MouseButtonRelease, Qt::RightButton, point);
        check(!QApplication::activePopupWidget() && !list->currentIndex().isValid() && insertions.isEmpty(),
              "right-clicking an empty list cannot act on a previous entry");
    }
}

void directTerms(const QString &dir)
{
    QPlainTextEdit editor;
    SynonymPanel panel(editor.document());
    const auto path = dir + "/direct.txt";
    const QByteArray existing = "Harbor, Port\n";
    write(path + ".recurring", existing);
    check(panel.openManuscript(path), "load saved recurring aliases");
    check(panel.addTerm("pOrT", true).contains("already") && read(path + ".recurring") == existing
          && !QFile::exists(path + ".characters"), "duplicate checks include all aliases in the destination list");
    check(panel.addTerm("Port", false).contains("Characters") && read(path + ".characters") == "Port\n",
          "the same term in the other list is independent");
    const auto quoted = QStringLiteral("Élise, \"the Elder\"");
    check(panel.addTerm(quoted, true).contains("Recurring")
          && read(path + ".recurring").contains(QStringLiteral("\"Élise, \"\"the Elder\"\"\"\n").toUtf8())
          && read(path + ".characters") == "Port\n", "punctuation and quotes remain one recurring alias");
    check(panel.openManuscript(path) && panel.allAliases().contains(quoted), "reopening recovers the saved alias");
    check(panel.openManuscript({}) && panel.addTerm("Untitled term", true).contains("Recurring")
          && panel.hasPending(), "unnamed manuscripts retain recurring additions in memory");
    const auto named = dir + "/named-draft.txt";
    check(panel.saveAs(named) && read(named + ".recurring") == "Untitled term\n"
          && !QFile::exists(named + ".characters"), "naming a draft writes only its populated companion");
}

void grammar()
{
    QStringList aliases;
    QString error;
    const QString line = QStringLiteral(" \"Dr. Ada, DDS\" , L’étincelle , \"She said \"\"yes\"\"\" , 怪奇文学 ");
    check(SynonymFile::parse(line, aliases, &error), "valid quoted aliases");
    check(aliases == QStringList({"Dr. Ada, DDS", "L’étincelle", "She said \"yes\"", "怪奇文学"}), "decoded aliases");
    check(SynonymFile::parse(SynonymFile::format(aliases), aliases) && aliases.at(2) == "She said \"yes\"",
          "escaped quotes round trip");
    const QStringList previous = aliases;
    for (const auto &bad : QStringList{"", " , ", "alpha,", "alpha,,beta", "\"unfinished", "\"one\"beta",
                                       "tw\"o", "a\nb", "a\rb", QString(QChar::Null)})
        check(!SynonymFile::parse(bad, aliases, &error) && aliases == previous, "invalid edits cannot replace data");
}

void persistence(const QString &directory)
{
    const QString first = directory + "/first.txt", second = directory + "/second.txt";
    const QString suffix = ".characters";
    SynonymFile chars(suffix);
    check(chars.openManuscript(first) && !QFile::exists(first + suffix) && !chars.hasPending(), "open has no side effects");
    check(chars.add("Zebra, Zed") && chars.add("Ada, \"Ada, DDS\""), "adding names");
    check(chars.groups().first().aliases.first() == "Ada" && read(first + suffix) == "Ada, \"Ada, DDS\"\nZebra, Zed\n",
          "UTF-8 ordered lines");
    SynonymFile restored(suffix);
    check(restored.openManuscript(first) && restored.groups() == chars.groups(), "companion reopened");
    check(restored.edit(0, "Åda, Dr. Ada") && restored.groups().size() == 2, "Unicode rename");
    check(!chars.remove(1) && chars.groups().size() == 2, "external edits protected");
    const QByteArray source = read(first + suffix);
    check(!source.startsWith("\xEF\xBB\xBF") && source.contains(QStringLiteral("Åda").toUtf8()), "UTF-8 without BOM");
    check(restored.saveAs(second) && source == read(second + suffix), "Save As copies bytes");
    check(restored.remove(0) && source == read(first + suffix) && source != read(second + suffix), "Save As isolation");

    SynonymFile untitled(suffix);
    check(untitled.add("New, Latest") && untitled.hasPending(), "untitled list retained in memory");
    check(!untitled.flush(), "untitled file requires a name");
    const QString occupied = directory + "/occupied.txt";
    write(occupied + suffix, "someone else's companion\n");
    check(!untitled.saveAs(occupied) && untitled.hasPending() && read(occupied + suffix) == "someone else's companion\n",
          "colliding companion preserved");
    const QString next = directory + "/elsewhere.txt";
    check(untitled.saveAs(next) && !untitled.hasPending() && read(next + suffix) == "New, Latest\n",
          "pending Save As recovers under a different name");
    const QString emptySource = directory + "/empty.txt";
    check(untitled.openManuscript(emptySource) && untitled.saveAs(occupied) &&
          untitled.groups().first().aliases.first() == "someone else's companion", "empty source adopts existing destination");

    const QString broken = directory + "/broken.txt", copy = directory + "/copy.txt";
    write(broken + suffix, "\"unclosed\n");
    check(!untitled.openManuscript(broken) && !untitled.add("Replacement") && read(broken + suffix) == "\"unclosed\n",
          "a malformed sidecar remains intact");
    check(!untitled.saveAs(copy) && read(copy + suffix) == read(broken + suffix), "malformed original bytes survive Save As");
    write(broken + suffix, QByteArray("x\xff", 2));
    check(!untitled.openManuscript(broken), "invalid UTF-8 detected");
    write(broken + suffix, QByteArray("\xEF\xBB\xBF") + "Zebra,Zed\r\n\r\nAda, \"Dr. Ada, DDS\"\r\n");
    check(untitled.openManuscript(broken) && untitled.groups().first().aliases.first() == "Ada", "manual UTF-8 CSV edits reload");
    check(untitled.remove(1) && read(broken + suffix) == "Ada, \"Dr. Ada, DDS\"\n", "successful edit emits UTF-8 LF");
    check(untitled.add("Z, \",no-complete, quoted alias\"", true) &&
          untitled.edit(0, "Ada, Dr. Ada", true) && untitled.openManuscript(broken) &&
          untitled.groups().first().excludeFromAutocomplete && untitled.groups().last().excludeFromAutocomplete &&
          untitled.groups().last().aliases.last() == ",no-complete, quoted alias",
          "exclusion is portable and cannot collide with a quoted legacy alias");
    check(untitled.edit(0, "Ada, Addie") && untitled.groups().first().excludeFromAutocomplete &&
          untitled.edit(0, "Ada, Addie", false) && !untitled.groups().first().excludeFromAutocomplete &&
          read(broken + suffix).startsWith("Ada, Addie\n"), "renaming preserves exclusion; unchecking restores plain CSV");
}

void pane(const QString &dir)
{
    QWidget window;
    QHBoxLayout layout(&window);
    QPlainTextEdit editor;
    SynonymPanel panel(editor.document());
    layout.addWidget(&panel);
    layout.addWidget(&editor);
    const auto path = dir + "/writing.txt";
    write(path + ".characters", "Zorbo Marmalade, Zed, \"Dr. Ada, DDS\", A.A., O'Neil, Violet Flame\n"
                                "Other Name, Alias, Violet Lamp\n");
    write(path + ".recurring", "Winter, Wintertime\n");
    check(panel.openManuscript(path) && panel.allAliases().contains("Zorbo Marmalade") &&
          !panel.allAliases().contains("Zorbo") && panel.allAliases().contains("Wintertime"), "complete cross-list spelling vocabulary");
    editor.setPlainText("Crumb 1: One: Zed szed ZEDDISH. Zorbo Marmalade, O’Neil and O'Neil.\n"
                        "Crumb 2: Two: 🦋 DR. ADA, DDS then A.A..");
    auto cursor = editor.textCursor();
    cursor.setPosition(editor.toPlainText().indexOf("then"));
    editor.setTextCursor(cursor);
    panel.insertSynonym = [&](const QString &s) { editor.insertPlainText(s); editor.setFocus(); };
    panel.returnToEditor = [&] { window.activateWindow(); editor.setFocus(); };
    int jumped = -1;
    QString selected;
    panel.jumpToMatch = [&](int start, int end) {
        auto c = editor.textCursor();
        c.setPosition(start);
        c.setPosition(end, QTextCursor::KeepAnchor);
        editor.setTextCursor(c);
        selected = c.selectedText();
        jumped = start;
        editor.setFocus();
    };
    int changes = 0;
    panel.onChanged = [&] { ++changes; };
    window.show();
    activateWindowAndWait(window);
    auto *search = panel.findChild<QLineEdit *>("charactersSearch");
    auto *list = panel.findChild<QListView *>("charactersList");
    auto *things = panel.findChild<QListView *>("recurringList");
    auto *thingSearch = panel.findChild<QLineEdit *>("recurringSearch");
    panel.focusCharacters();
    check(waitFor([&] { return search->hasFocus(); }) && search->placeholderText() == "Search characters",
          "shortcut focuses character search");
    search->setText("vIOleT");
    check(list->model()->rowCount() == 2 && list->currentIndex().row() == 0, "first alternate name matches in place");
    key(search, Qt::Key_Up);
    check(search->hasFocus() && list->currentIndex().row() == 1, "previous match wraps without leaving the field");
    key(search, Qt::Key_Down);
    check(list->currentIndex().row() == 0, "next match wraps");
    search->setText("absent");
    key(search, Qt::Key_Return, Qt::ControlModifier);
    check(!list->currentIndex().isValid() && search->text() == "absent" && list->model()->rowCount() == 2 &&
          !editor.toPlainText().contains("Other Name"), "a missing match leaves the search and manuscript intact");
    search->setText("ada, dd");
    check(list->currentIndex().row() == 1, "search handles punctuation within a quoted alias");
    key(search, Qt::Key_Return);
    auto *view = panel.findChild<QTableView *>("synonymMatches");
    check(search->text().isEmpty() && view && waitFor([&] { return view->model()->rowCount() == 6; }),
          "Enter clears the search and finds all literal occurrences, whole names and curly apostrophes");
    auto row = view->model()->index(4, 1);
    check(row.data().toString() == "DR. ADA, DDS" && row.siblingAtColumn(0).data().toInt() == 2,
          "ordered, case-preserving results with physical line number");
    view->setCurrentIndex(row);
    key(view, Qt::Key_Return);
    check(jumped == editor.toPlainText().indexOf("DR. ADA, DDS") && selected == "DR. ADA, DDS",
          "activated occurrence uses exact UTF-16 offsets");
    panel.focusCharacters();
    search->setText("zed");
    key(search, Qt::Key_Return, Qt::ControlModifier);
    auto *choices = qobject_cast<QMenu *>(QApplication::activePopupWidget());
    check(choices && choices->actions().size() == 6 && choices->actions()[0]->text() == "Zorbo Marmalade" &&
          choices->actions()[1]->text() == "Zed" && choices->actions()[2]->text() == "Dr. Ada, DDS",
          "Ctrl+Enter lists each saved spelling in original order");
    key(choices, Qt::Key_Down);
    key(choices, Qt::Key_Return);
    check(search->text().isEmpty() && editor.toPlainText().contains("🦋 Zed then"),
          "an alternate spelling replaces the saved selection");
    check(waitFor([&] { return editor.hasFocus(); }), "confirming a synonym returns keyboard focus");

    panel.focusRecurring();
    check(thingSearch->hasFocus() && thingSearch->placeholderText() == "Search recurring", "shortcut focuses recurring search");
    key(thingSearch, Qt::Key_Insert);
    auto *form = panel.findChild<QDialog *>("recurringEditDialog");
    check(form && form->isVisible(), "keyboard add opens nonmodal editor");
    auto *field = form->findChild<QLineEdit *>("synonymText");
    auto *excluded = form->findChild<QCheckBox *>("excludeFromAutocomplete");
    check(excluded && !excluded->isChecked(), "new groups default to offering completions");
    field->setText("Beetle, \"The Beetle, Esquire\"");
    key(field, Qt::Key_Return);
    check(panel.allAliases().contains("The Beetle, Esquire") && read(path + ".recurring").startsWith("Beetle,"),
          "keyboard add saves sorted groups");
    key(things, Qt::Key_F2);
    form = panel.findChild<QDialog *>("recurringEditDialog");
    field = form->findChild<QLineEdit *>("synonymText");
    excluded = form->findChild<QCheckBox *>("excludeFromAutocomplete");
    key(excluded, Qt::Key_Space);
    field->setText("Bug, Beetle");
    key(field, Qt::Key_Return);
    check(panel.allAliases().contains("Bug") && !panel.allAliases().contains("The Beetle, Esquire") &&
          read(path + ".recurring").startsWith(",no-complete, Bug, Beetle\n"),
          "keyboard exclusion and rename keep both names in the spelling vocabulary");
    key(things, Qt::Key_Delete);
    auto *question = panel.findChild<QMessageBox *>();
    check(question && question->isVisible(), "deleting asks before removing a group");
    auto *yes = question->button(QMessageBox::Cancel);
    key(yes, Qt::Key_Escape);
    check(panel.allAliases().contains("Bug"), "Escape keeps the group");
    key(things, Qt::Key_Delete);
    question = panel.findChild<QMessageBox *>();
    for (auto *button : question->buttons())
        if (question->buttonRole(button) == QMessageBox::DestructiveRole) { button->click(); break; }
    settle();
    check(!panel.allAliases().contains("Bug") && changes == 3, "confirmed delete updates files and vocabulary");
    write(path + ".recurring", "Lightning, Flash\n");
    key(things, Qt::Key_F5);
    check(panel.allAliases().contains("Flash") && !panel.allAliases().contains("Winter"), "F5 refreshes manually edited file");

    search->setText("zed");
    panel.focusCharacters();
    key(search, Qt::Key_Return);
    check(waitFor([&] { return view->model()->rowCount() == 6; }), "search reopened after document edit");
    editor.setPlainText("Crumb 1: Fresh: Zed");
    check(waitFor([&] { return view->model()->rowCount() == 1; }) &&
          view->model()->index(0, 1).data() == QStringLiteral("Zed"), "live result offsets refresh after document edit");
    key(view, Qt::Key_Escape);
}

void overlaps(const QString &dir)
{
    QPlainTextEdit editor;
    SynonymPanel panel(editor.document());
    const auto path = dir + "/overlaps";
    write(path + ".characters", "A A, A, a, Goose\n");
    write(path + ".recurring", "Inspector Goose\n");
    editor.setPlainText("A A A. Inspector Goose fined that goose.");
    panel.openManuscript(path);
    panel.show();
    auto *search = panel.findChild<QLineEdit *>("charactersSearch");
    key(search, Qt::Key_Return);
    auto *view = panel.findChild<QTableView *>("synonymMatches");
    check(waitFor([&] { return view->model()->rowCount() == 3; }), "nested hits are suppressed across lists");
    check(view->model()->index(0, 1).data() == "A A" && view->model()->index(1, 1).data() == "A A" &&
          view->model()->index(2, 1).data() == "goose", "crossing spans and a separate short mention are retained");
    const auto passageA = view->model()->index(0, 2);
    const auto passageB = view->model()->index(1, 2);
    check(passageA.data() == passageB.data() && passageA.data(Qt::UserRole + 2).toPoint() == QPoint(0, 3) &&
          passageB.data(Qt::UserRole + 2).toPoint() == QPoint(2, 3) && view->itemDelegateForColumn(2),
          "two identical passages identify different exact spans for bold type");
    QTextDocument combined;
    combined.setHtml(passageB.data(Qt::ToolTipRole).toString());
    check(combined.toPlainText() == editor.toPlainText(), "overlapping tooltip matches never duplicate characters");
    auto boldAt = [](QTextDocument *document, int pos) {
        QTextCursor caret(document);
        caret.setPosition(pos + 1);
        return caret.charFormat().fontWeight() == QFont::Bold;
    };
    for (int i = 0; i < 5; ++i) check(boldAt(&combined, i), "both overlapping matches are fully bold");
    check(!boldAt(&combined, editor.toPlainText().indexOf("Inspector")), "other term groups are not highlighted");
    // A split above an existing result updates its line and UTF-16 positions.
    auto c = editor.textCursor();
    c.setPosition(0);
    c.insertText("Goose\n");
    check(waitFor([&] { return view->model()->rowCount() == 4; }) && view->model()->index(3, 0).data() == 2 &&
          view->model()->index(3, 1).data(Qt::UserRole) == editor.toPlainText().lastIndexOf("goose"),
          "live occurrence table relocates existing rows");
    c.setPosition(0);
    c.setPosition(6, QTextCursor::KeepAnchor);
    c.removeSelectedText();
    check(waitFor([&] { return view->model()->rowCount() == 3; }) && view->model()->index(2, 0).data() == 1,
          "merging away the inserted line updates the open table");

    const auto full = QStringLiteral("Crumb 2: 🪶 <title> & notes:  ") + QStringLiteral("beginning ").repeated(65)
        + QStringLiteral("goose in the middle ") + QStringLiteral("long passage ").repeated(500)
        + QStringLiteral("GOOSE at the very end.");
    editor.setPlainText(QStringLiteral("Crumbs//Crumb 1: Other: Goose.\n") + full);
    check(waitFor([&] { return view->model()->rowCount() == 3; }), "two matches in a long crumb");
    view->selectRow(0);
    auto *hint = view->window()->findChild<QTextEdit *>("occurrenceHint");
    check(hint != nullptr, "full occurrence hint exists");
    for (int column : {0, 1, 2}) {
        const auto index = view->model()->index(1, column);
        const QPoint pos = view->visualRect(index).center();
        QHelpEvent hover(QEvent::ToolTip, pos, view->viewport()->mapToGlobal(pos));
        QApplication::sendEvent(view->viewport(), &hover);
        check(waitFor([&] { return hint->isVisible(); }) && view->currentIndex().row() == 0,
              "hovering any column uses the pointed row without selecting it");
        check(hint->toPlainText() == full, "hint includes header, whole paragraph, original spaces and literal HTML");
        check(boldAt(hint->document(), full.indexOf("goose")) && boldAt(hint->document(), full.indexOf("GOOSE") + 4)
              && !boldAt(hint->document(), full.indexOf("middle")), "every actual match is bold and surrounding words are regular");
        check(hint->width() <= hint->fontMetrics().averageCharWidth() * 70 + 20
              && hint->width() >= qMin(hint->fontMetrics().averageCharWidth() * 65, hint->screen()->availableGeometry().width() - 12)
              && hint->height() <= hint->screen()->availableGeometry().height()
              && hint->horizontalScrollBar()->maximum() == 0 && hint->verticalScrollBar()->maximum() > 0,
              "oversized paragraphs wrap to a reading width and can scroll to the final word");
        const auto center = hint->viewport()->rect().center();
        QWheelEvent wheel(center, hint->viewport()->mapToGlobal(center), {}, QPoint(0, -120),
                          Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QApplication::sendEvent(hint->viewport(), &wheel);
        check(hint->verticalScrollBar()->value() > 0 && view->currentIndex().row() == 0,
              "wheel reads further into a long hover without moving the selected result");
        hint->hide();
    }
    const QPoint first = view->visualRect(view->model()->index(0, 0)).center();
    QHelpEvent shortHover(QEvent::ToolTip, first, view->viewport()->mapToGlobal(first));
    QApplication::sendEvent(view->viewport(), &shortHover);
    check(waitFor([&] { return hint->isVisible() && hint->verticalScrollBar()->maximum() == 0; })
          && hint->toPlainText() == editor.document()->firstBlock().text(), "short next paragraph fits in full");
}

void matcher()
{
    QPlainTextEdit editor;
    SynonymMatcher matches(editor.document());
    matches.setGroups({{{"Inspector Goose", "Goose", "O'Neil"}}, {{"Shared", "Alias"}}},
                      {{{"Understudy", "Alias"}}, {{"His Feathered Excellency", "O’Neil"}}});
    editor.setPlainText("🪶 Inspector Goose saw a goose.\nO’NEIL met an alias, and Aliasing left.");
    const auto first = matches.mentions(editor.document()->begin());
    const auto second = matches.mentions(editor.document()->lastBlock());
    check(first.size() == 2 && first.first().start == 3 && first.first().end == 18 &&
          first.last().groups == QList<int>{0}, "nested alias is suppressed and supplementary offsets survive");
    check(second.size() == 2 && second.first().groups == QList<int>({0, 3}) &&
          second.last().groups == QList<int>({1, 2}), "whole words, apostrophes, and ambiguous groups");
    check(matches.mentionAt(first.first().end)->start == first.first().start &&
          matches.mentionAt(first.first().end + 1) == std::nullopt, "at and immediately after mentions");
    const auto previous = matches.neighbor(second.first(), 0, true);
    check(previous && previous->start == first.last().start && !matches.neighbor(first.first(), 0, true) &&
          matches.neighbor(first.last(), 0, false)->start == second.first().start, "strict document-order navigation");

    auto c = editor.textCursor();
    c.setPosition(first.last().start);
    c.setPosition(first.last().end, QTextCursor::KeepAnchor);
    c.insertText("duck");
    check(matches.mentions(editor.document()->begin()).size() == 1 &&
          matches.mentions(editor.document()->lastBlock()).first().start == second.first().start - 1,
          "only the edited block changes; later offsets follow the text");
    editor.undo();
    check(matches.mentions(editor.document()->begin()).size() == 2, "cached matches refresh on undo");

    matches.setGroups({{{"X", "the lunar auditor", "O'Neil"}}}, {{{"O’Neil", "lunar audience"}}});
    editor.setPlainText("the lunar aud");
    auto candidates = matches.completions(13, true, true, 3);
    check(candidates.size() == 1 && candidates.first().alias == "the lunar auditor" &&
          candidates.first().start == 0 && candidates.first().suffix == "itor", "longest multiword prefix wins");
    candidates = matches.completions(13, false, true, 3);
    check(candidates.size() == 1 && candidates.first().start == 4 &&
          candidates.first().suffix == "ience", "list filters apply before choosing the longest prefix");
    editor.setPlainText("O’N");
    candidates = matches.completions(3, true, true, 3);
    check(candidates.size() == 1 && candidates.first().suffix == "eil", "equivalent spellings complete once");
    check(matches.completions(3, true, true, 4).isEmpty() && matches.completions(2, true, true, 1).isEmpty(),
          "minimum prefix and inside-word safeguards");
    matches.setGroups({{{"Greenfinch", "Greengage", "Green goose"}}, {{"Green room"}}}, {});
    editor.setPlainText("gre");
    check(matches.completions(3, true, false, 3, 2).size() == 2 &&
          matches.completions(3, true, false, 3).size() == 4,
          "the quiet hint detects ambiguity early while the chooser lists every candidate");
    matches.setGroups({{{"Rocket", "Comet"}, true}}, {{{"Rocket", "Copernicus"}}}, {"Comet", "Rockslide"});
    editor.setPlainText("Comet flew by a Rockslide. Another comet.\nCo");
    const auto mentions = matches.mentions(editor.document()->begin());
    check(mentions.size() == 3 && mentions.first().groups == QList<int>({0, 2}) &&
          matches.neighbor(mentions.first(), 2, false)->start == editor.toPlainText().lastIndexOf("comet") &&
          matches.groups().at(mentions.at(1).groups.first()).source == NameSource::Genre,
          "genre and excluded names keep distinct identities for marking and navigation");
    candidates = matches.completions(editor.toPlainText().size(), true, true);
    check(candidates.size() == 1 && candidates.first().alias == "Copernicus",
          "neither excluded groups nor manuscript genres supply completions");
    editor.setPlainText("Roc");
    candidates = matches.completions(3, true, true);
    check(candidates.size() == 1 && candidates.first().alias == "Rocket" &&
          matches.completions(3, true, false).isEmpty(), "an eligible duplicate alias can still complete");
}
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QTemporaryDir dir;
    check(dir.isValid(), "temporary directory");
    grammar();
    persistence(dir.path());
    directTerms(dir.path());
    sidebarMenus(dir.path());
    pane(dir.path());
    overlaps(dir.path());
    matcher();
    std::puts("Synonym groups, companion files, keyboard operations and occurrence search passed.");
}
