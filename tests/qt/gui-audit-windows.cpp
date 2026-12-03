#include "gui-audit.h"
#include "mainwindow.h"
#include "manuscripteditor.h"

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QColorDialog>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QDebug>
#include <QDialog>
#include <QDialogButtonBox>
#include <QElapsedTimer>
#include <QFile>
#include <QFileDialog>
#include <QFontInfo>
#include <QHeaderView>
#include <QHelpEvent>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScopeGuard>
#include <QScreen>
#include <QTabWidget>
#include <QTableView>
#include <QTextEdit>
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <algorithm>
#include <functional>
#include <stdexcept>

namespace {
void settle()
{
    QApplication::processEvents(QEventLoop::AllEvents, 20);
    QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

void waitFor(const std::function<bool()> &condition, const QString &description)
{
    QElapsedTimer elapsed;
    elapsed.start();
    while (!condition()) {
        if (elapsed.elapsed() >= 6000) throw std::runtime_error(description.toStdString());
        settle();
        QThread::msleep(5);
    }
}

template<class T>
T *visible(QObject &owner, const QString &name = {})
{
    T *found = nullptr;
    waitFor([&] {
        for (auto *widget : owner.findChildren<T *>(name)) {
            if (widget->isVisible()) {
                found = widget;
                break;
            }
        }
        return found != nullptr;
    }, QStringLiteral("Expected a visible %1 (%2)").arg(T::staticMetaObject.className(), name));
    return found;
}

void key(QWidget *target, int code, Qt::KeyboardModifiers modifiers = {})
{
    QKeyEvent down(QEvent::KeyPress, code, modifiers);
    QApplication::sendEvent(target, &down);
    QKeyEvent up(QEvent::KeyRelease, code, modifiers);
    QApplication::sendEvent(target, &up);
    settle();
}

void dismiss(QDialog *dialog)
{
    // QFileDialog and QColorDialog can be delegated to the platform. reject()
    // dismisses both the native panel and its Qt owner without changing files.
    dialog->reject();
    settle();
}

QString caption(QString text)
{
    return text.section(u'\t', 0, 0).remove(u'&');
}

QAction *action(QMenu *menu, const QString &text)
{
    for (auto *item : menu->actions())
        if (caption(item->text()) == text) return item;
    throw std::runtime_error(("Missing menu action " + text).toStdString());
}

QAbstractButton *button(QObject &owner, const QString &text)
{
    for (auto *item : owner.findChildren<QAbstractButton *>())
        if (item->isVisible() && caption(item->text()) == text) return item;
    throw std::runtime_error(("Missing dialog button " + text).toStdString());
}

void inspectMenu(GuiAudit &audit, QMenu *menu, QWidget *anchor, const QString &id)
{
    if (!menu) throw std::runtime_error(("Missing popup " + id).toStdString());
    menu->popup(anchor->mapToGlobal(QPoint(0, anchor->height())));
    audit.capture(id, menu);
    menu->hide();
    settle();
}

QMenu *topMenu(MainWindow &window, const QString &name)
{
    auto *bar = window.findChild<QMenuBar *>("manuscriptMenuBar");
    if (bar) for (auto *entry : bar->actions())
        if (entry->menu() && caption(entry->text()) == name) return entry->menu();
    throw std::runtime_error(("Missing menu " + name).toStdString());
}

void editorFocus(MainWindow &window)
{
    window.activateManuscript(false);
    waitFor([&] { return window.editor()->hasFocus(); }, "Manuscript did not regain keyboard focus");
}

void useLargeManuscriptFont(ManuscriptEditor *editor)
{
    auto font = editor->font();
    font.setPointSize(96);
    editor->setFont(font);
}

void checkControlFont(GuiAudit &audit, const QFont &testedFont, const QFont &controlFont, const QString &name)
{
    const QFontInfo expected(controlFont);
    const QFontInfo actual(testedFont);
    const auto description = [](const QFontInfo &info) {
        return QString("%1, %2 pt, %3 px").arg(info.family()).arg(info.pointSizeF()).arg(info.pixelSize());
    };
    qInfo().noquote() << name << description(actual) << "(reference:" << description(expected) + ')';
    audit.require(actual.family() == expected.family() && actual.pixelSize() == expected.pixelSize(),
                  name + " with a 96-point manuscript: " + description(actual) + "; expected " + description(expected));
}

void auditMenus(GuiAudit &audit, MainWindow &window)
{
    auto *menu = topMenu(window, "File");
    key(window.editor(), Qt::Key_F10);
    waitFor([menu] { return menu->isVisible(); }, "F10 did not show the File menu");
    audit.capture("document-menu", menu);
    menu->hide();
    for (const QString &name : {QStringLiteral("Edit"), QStringLiteral("Navigate"),
                                QStringLiteral("View"), QStringLiteral("Window")})
        inspectMenu(audit, topMenu(window, name), &window, "document-menu-" + name.toLower());
#ifdef Q_OS_MACOS
    auto *bar = window.findChild<QMenuBar *>();
    bool file = false, navigation = false, about = false, settings = false, quit = false;
    if (bar && bar->isNativeMenuBar()) {
        for (const auto *top : bar->actions()) {
            const auto *sub = top->menu();
            if (!sub) continue;
            file |= caption(sub->title()) == "File";
            navigation |= caption(sub->title()) == "Navigate";
            for (const auto *item : sub->actions()) {
                about |= item->menuRole() == QAction::AboutRole;
                settings |= item->menuRole() == QAction::PreferencesRole;
                quit |= item->menuRole() == QAction::QuitRole;
            }
        }
    }
    audit.require(file && navigation && about && settings && quit,
                  "The native macOS menu bar offers File, Navigate and the standard application roles");
#endif
}

void auditSearch(GuiAudit &audit, MainWindow &window)
{
    key(window.editor(), Qt::Key_H, Qt::ControlModifier);
    auto *query = visible<QLineEdit>(window, "cw-find");
    query->setText("moon");
    auto *replacement = visible<QLineEdit>(window, "cw-replacement");
    replacement->setText("planet");
    auto *all = visible<QPushButton>(window, "cw-replace-all");
    waitFor([all] { return all->isEnabled(); }, "Replacement search did not finish");
    all->click();
    visible<QPlainTextEdit>(window, "cw-replace-preview");
    audit.capture("search-and-replace", &window);
    auto *mode = visible<QToolButton>(window, "cw-search-mode");
    inspectMenu(audit, mode->menu(), mode, "search-modes");
    auto *recent = visible<QPushButton>(window, "cw-search-recent");
    recent->click();
    auto *list = visible<QListView>(window, "cw-recent-list");
    audit.require(list->model()->index(0, 0).data().toString().contains("moon"),
                  "The recent-search popup displays the actual query");
    audit.capture("recent-searches", list->window());
    list->window()->hide();
    key(query, Qt::Key_Escape);
}

void auditSettings(GuiAudit &audit, MainWindow &window)
{
    key(window.editor(), Qt::Key_Comma, Qt::ControlModifier);
    auto *settings = visible<QDialog>(window, "preferencesDialog");
    auto *tabs = visible<QTabWidget>(*settings);
    audit.capture("settings-writing", settings);
    tabs->setCurrentIndex(1);
    auto *color = visible<QLineEdit>(*settings, "underline-color");
    audit.capture("settings-terms", settings);
    button(*settings, "Choose color…")->click();
    auto *picker = visible<QColorDialog>(*settings, "underlineColorDialog");
    visible<QDialogButtonBox>(*picker);
    visible<QLineEdit>(*picker);
    audit.capture("underline-color", picker);
    dismiss(picker);
    audit.require(color->isVisible(), "The underline color field remains available after canceling the chooser");
    tabs->setCurrentIndex(2);
    audit.require(tabs->count() == 4 && tabs->tabText(2).remove('&') == QStringLiteral("Generic mode")
                  && settings->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Apply)->isVisible(),
                  "Generic mode and its Apply button appear on the third tab");
    audit.capture("settings-generic-mode", settings);
    tabs->setCurrentIndex(3);
    audit.require(tabs->tabText(3).remove('&') == QStringLiteral("Crumb mode") &&
                  settings->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Apply)->isVisible(),
                  "Crumb mode has its own tab and Apply button");
    audit.capture("settings-crumb-mode", settings);
    dismiss(settings);
}

void auditInformation(GuiAudit &audit, MainWindow &window)
{
    key(window.editor(), Qt::Key_F1);
    auto *help = visible<QDialog>(window, "shortcutHelp");
    auto *table = visible<QTreeWidget>(*help, "shortcutTable");
    audit.require(table->topLevelItemCount() > 0, "The keyboard help contains shortcuts");
    audit.capture("keyboard-shortcuts", help);
    dismiss(help);

    action(topMenu(window, "Help"), "About Crumb Writer…")->trigger();
    auto *about = visible<QDialog>(window, "aboutDialog");
    auto *badge = visible<QPushButton>(*about, "bsdFirstBadge");
    auto *summary = visible<QLabel>(*about, "aboutLicenseSummary");
    about->resize(1, 1);
    settle();
    audit.require(badge->height() >= badge->iconSize().height() + 8
                  && badge->geometry().bottom() < summary->geometry().top(), "BSD first artwork fits above the text");
    audit.require(summary->height() >= summary->heightForWidth(summary->width())
                  && about->rect().contains(summary->geometry()), "the full license summary fits below the Qt version");
    audit.capture("about", about);
    visible<QPushButton>(*about, "viewLicense")->click();
    auto *license = visible<QDialog>(*about, "licenseDialog");
    audit.capture("license", license);
    dismiss(license);
    dismiss(about);

    auto *title = visible<QLabel>(window, "crumbTitle");
    title->setFocus();
    key(title, Qt::Key_Return);
    auto *fullTitle = visible<QDialog>(window, "fullCrumbTitle");
    visible<QPlainTextEdit>(*fullTitle);
    audit.capture("full-crumb-title", fullTitle);
    dismiss(fullTitle);

    key(window.editor(), Qt::Key_I, Qt::ControlModifier | Qt::ShiftModifier);
    auto *stats = visible<QDialog>(window, "statisticsDialog");
    audit.capture("statistics", stats);
    dismiss(stats);

    action(topMenu(window, "View"), "Arrange Panels and Columns…")->trigger();
    auto *layout = visible<QDialog>(window, "layoutEditor");
    audit.capture("arrange-panels", layout);
    dismiss(layout);
}

QDialog *openBookmarks(MainWindow &window)
{
    action(topMenu(window, "Navigate"), "Bookmarks…")->trigger();
    return visible<QDialog>(window, "bookmarkWindow");
}

void captureBookmarkList(GuiAudit &audit, QDialog *manager)
{
    visible<QComboBox>(*manager, "bookmarkViewMode")->setCurrentIndex(1);
    auto *tree = visible<QTreeWidget>(*manager, "bookmarkResults");
    auto *filter = visible<QLineEdit>(*manager, "bookmarkFilter");
    filter->setText("Scenes");
    tree->setCurrentItem(tree->topLevelItem(0));
    audit.capture("bookmarks-list", manager);
    filter->clear();
    tree->setCurrentItem(tree->topLevelItem(0));
}

void auditBookmarks(GuiAudit &audit, MainWindow &window)
{
    key(window.editor(), Qt::Key_B, Qt::ControlModifier | Qt::ShiftModifier);
    auto *form = visible<QDialog>(window, "bookmarkEditWindow");
    visible<QComboBox>(*form, "bookmarkCategory")->setEditText("Places");
    audit.capture("bookmark-add", form);
    dismiss(form);

    auto *manager = openBookmarks(window);
    auto *tree = visible<QTreeWidget>(*manager, "bookmarkResults");
    auto *view = visible<QComboBox>(*manager, "bookmarkViewMode");
    view->setCurrentIndex(0);
    auto *group = tree->topLevelItem(0);
    if (!group || !group->childCount()) throw std::runtime_error("Expected a populated bookmark category");
    tree->setCurrentItem(group);
    audit.capture("bookmarks-tree", manager);
    key(tree, Qt::Key_F2);
    form = visible<QDialog>(window, "bookmarkEditWindow");
    audit.capture("bookmark-rename-category", form);
    dismiss(form);

    captureBookmarkList(audit, manager);
    key(tree, Qt::Key_F2);
    form = visible<QDialog>(window, "bookmarkEditWindow");
    audit.capture("bookmark-edit", form);
    dismiss(form);

    key(tree, Qt::Key_Delete);
    auto *question = visible<QMessageBox>(*manager);
    audit.capture("bookmark-delete", question);
    dismiss(question);
    auto *header = tree->header();
    header->customContextMenuRequested(header->rect().center());
    auto *menu = visible<QMenu>(*header);
    audit.capture("column-menu", menu);
    menu->close();
    dismiss(manager);
}

void hoverHint(QWidget *widget, const QPoint &point)
{
    QHelpEvent hover(QEvent::ToolTip, point, widget->mapToGlobal(point));
    QApplication::sendEvent(widget, &hover);
}

void auditNavigationHint(GuiAudit &audit, MainWindow &window, const QString &field, const QString &id)
{
    if (!audit.wantsView(id)) return;
    const auto *search = visible<QLineEdit>(window, field);
    for (auto *heading : window.findChildren<QLabel *>()) {
        if (heading->buddy() != search) continue;
        hoverHint(heading, heading->rect().center());
        QLabel *hint = nullptr;
        waitFor([&] {
            for (auto *widget : QApplication::topLevelWidgets()) {
                auto *tip = qobject_cast<QLabel *>(widget);
                if (tip && tip->isVisible() && tip->windowType() == Qt::ToolTip && tip->text() == heading->toolTip()) {
                    hint = tip;
                    return true;
                }
            }
            return false;
        }, "Expected the hovered navigation heading's tooltip");
        audit.capture(id, hint);
        hint->hide();
        return;
    }
    audit.require(false, "Missing navigation heading for " + field);
}

void auditSynonyms(GuiAudit &audit, MainWindow &window, const QString &section)
{
    auto *control = visible<QToolButton>(window, section + "Menu");
    auto *search = visible<QLineEdit>(window, section + "Search");
    key(window.editor(), section == "characters" ? Qt::Key_1 : Qt::Key_2, Qt::ControlModifier | Qt::ShiftModifier);
    waitFor([search] { return search->hasFocus(); }, section + " search shortcut did not focus the field");
    key(search, Qt::Key_Backtab, Qt::ShiftModifier);
    waitFor([control] { return control->hasFocus(); }, "Shift+Tab did not focus the " + section + " menu button");
    key(control, Qt::Key_Space);
    auto *menu = control->menu();
    waitFor([menu] { return menu && menu->isVisible() && menu->activeAction(); }, section + " keyboard menu failed to open");
    audit.capture(section + "-menu", menu);
    key(menu, Qt::Key_Escape);
    auto *list = visible<QListView>(window, section + "List");
    list->setCurrentIndex(list->model()->index(0, 0));
    for (bool add : {true, false}) {
        action(control->menu(), add ? "Add…" : "Edit…")->trigger();
        auto *form = visible<QDialog>(window, section + "EditDialog");
        if (add) visible<QLineEdit>(*form, "synonymText")->setText("Stargazer, the lookout");
        audit.capture(section + (add ? "-add" : "-edit"), form);
        dismiss(form);
    }
    action(control->menu(), "Delete…")->trigger();
    auto *question = visible<QMessageBox>(*control->parentWidget());
    audit.capture(section + "-delete", question);
    dismiss(question);
    if (section == "characters") {
        action(control->menu(), "Find all occurrences")->trigger();
        auto *occurrences = visible<QDialog>(window, "synonymOccurrences");
        auto *matches = visible<QTableView>(*occurrences, "synonymMatches");
        waitFor([matches] { return matches->model()->rowCount() > 0; }, "No occurrence rows in the populated manuscript");
        audit.capture("occurrences", occurrences);
        if (audit.wantsView("occurrences-hint")) {
            const auto row = matches->model()->index(matches->model()->rowCount() > 1 ? 1 : 0, 2);
            matches->scrollTo(row);
            hoverHint(matches->viewport(), matches->visualRect(row).center());
            audit.capture("occurrences-hint", visible<QTextEdit>(*occurrences, "occurrenceHint"));
        }
        dismiss(occurrences);
    }
}

void auditSpelling(GuiAudit &audit, MainWindow &window)
{
    auto *editor = window.editor();
    const int typo = editor->manuscriptText().indexOf("mispellled");
    if (typo < 0) throw std::runtime_error("The seeded misspelling is missing");
    editor->jumpTo(typo + 1, false);
    key(editor, Qt::Key_F8);
    auto *review = visible<QDialog>(window, "spellingReview");
    auto *issue = visible<QLabel>(*review, "spellingIssue");
    waitFor([issue] { return !issue->text().isEmpty(); }, "No spelling review issue was found");
    audit.capture("spelling", review);
    visible<QPushButton>(*review, "spellingDictionary")->click();
    auto *dictionary = visible<QDialog>(window, "manuscriptDictionary");
    audit.capture("dictionary", dictionary);
    dismiss(dictionary);
    dismiss(review);

    // The production editor uses QMenu::exec(). Sample the actual stack-owned
    // popup and its spelling submenu inside that event loop, then close it.
    const auto manuscriptFont = editor->font();
    const auto restoreFont = qScopeGuard([&] { editor->setFont(manuscriptFont); });
    useLargeManuscriptFont(editor);
    editorFocus(window);
    editor->jumpTo(typo + 1, false);
    QTimer capture;
    capture.setSingleShot(true);
    bool opened = false;
    QObject::connect(&capture, &QTimer::timeout, [&] {
        auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        if (!menu) {
            for (auto *candidate : editor->findChildren<QMenu *>())
                if (candidate->isVisible()) { menu = candidate; break; }
        }
        if (!menu) return;
        opened = true;
        audit.capture("editor-context-menu", menu);
        checkControlFont(audit, menu->font(), topMenu(window, "Edit")->font(), "The manuscript context menu");
        QMenu *spelling = nullptr;
        for (auto *item : menu->actions())
            if (item->menu() && item->menu()->title() == "Spelling") spelling = item->menu();
        audit.require(spelling != nullptr, "The context menu at a misspelled word offers spelling suggestions");
        if (spelling) {
            spelling->popup(menu->mapToGlobal(QPoint(menu->width(), 0)));
            audit.capture("spelling-menu", spelling);
            checkControlFont(audit, spelling->font(), topMenu(window, "Edit")->font(), "The spelling submenu");
            spelling->hide();
        }
        menu->close();
    });
    QTimer watchdog;
    watchdog.setSingleShot(true);
    QObject::connect(&watchdog, &QTimer::timeout, [&] {
        for (auto *menu : editor->findChildren<QMenu *>()) if (menu->isVisible()) menu->close();
    });
    capture.start(150);
    watchdog.start(10000);
    const auto pos = editor->cursorRect().center();
    QContextMenuEvent menuEvent(QContextMenuEvent::Keyboard, pos, editor->viewport()->mapToGlobal(pos));
    QApplication::sendEvent(editor->viewport(), &menuEvent);
    audit.require(opened, "The manuscript context menu was visible");
}

void auditWritingAids(GuiAudit &audit, MainWindow &window)
{
    auto *editor = window.editor();
    if (audit.wantsView("startup-backup")) {
        const auto original = editor->textCursor();
        const int anchor = original.anchor(), caret = original.position();
        editor->jumpTo(0, false);
        auto passage = editor->textCursor();
        passage.movePosition(QTextCursor::EndOfBlock);
        editor->setTextCursor(passage);
        editor->insertLiteral(QStringLiteral(" The dome closes at midnight."));
        const auto restore = qScopeGuard([&] {
            editor->undo();
            editor->selectRange(anchor, caret, false);
        });
        action(topMenu(window, "Tools"), "Compare with startup backup…")->trigger();
        auto *dialog = visible<QDialog>(window, "backupComparisonDialog");
        auto *changes = visible<QListWidget>(*dialog, "backupChanges");
        audit.require(changes->count() > 0 && changes->currentRow() >= 0,
                      "The startup comparison displays an actual changed passage");
        audit.capture("startup-backup", dialog);
        dismiss(dialog);
    }
    if (audit.wantsView("offline-thesaurus")) {
        editorFocus(window);
        key(editor, Qt::Key_F7);
        auto *dialog = visible<QDialog>(window, "offlineThesaurus");
        auto *query = visible<QLineEdit>(*dialog, "thesaurusQuery");
        query->setText("doctor");
        key(query, Qt::Key_Return);
        auto *results = visible<QTreeWidget>(*dialog, "thesaurusResults");
        waitFor([results] { return results->topLevelItemCount() > 0; }, "No offline thesaurus results appeared");
        audit.capture("offline-thesaurus", dialog);
        dismiss(dialog);
    }
    if (audit.wantsView("today-count")) {
        action(topMenu(window, "Tools"), "Set Today’s Count…")->trigger();
        auto *dialog = visible<QDialog>(window, "todayCountDialog");
        visible<QLineEdit>(*dialog, "todayCountValue");
        visible<QPushButton>(*dialog, "resetTodayCount");
        audit.capture("today-count", dialog);
        dismiss(dialog);
    }
}

void auditSymbols(GuiAudit &audit, MainWindow &window)
{
    auto *editor = window.editor();
    key(editor, Qt::Key_U, Qt::ControlModifier);
    auto *picker = visible<QDialog>(window, "symbolPicker");
    visible<QLineEdit>(*picker, "symbolSearch")->setText("arrow");
    auto *grid = visible<QListView>(*picker, "symbolGrid");
    const auto arrow = grid->model()->match(grid->model()->index(0, 0), Qt::UserRole,
                                            QStringLiteral("→"), 1, Qt::MatchExactly);
    if (!arrow.isEmpty()) grid->setCurrentIndex(arrow.first());
    const bool fits = picker->width() <= picker->screen()->availableGeometry().width();
    audit.require(fits, QString("Insert Symbol fits on the desktop (dialog width %1)").arg(picker->width()));
    if (fits) audit.capture("symbols", picker);
    if (audit.wantsView("symbols-emoji")) {
        visible<QLineEdit>(*picker, "symbolSearch")->setText("colored dot");
        const auto blue = grid->model()->match(grid->model()->index(0, 0), Qt::UserRole,
                                               QStringLiteral("🔵"), 1, Qt::MatchExactly);
        audit.require(!blue.isEmpty(), "Colored dot search includes the blue circle");
        if (!blue.isEmpty()) grid->setCurrentIndex(blue.first());
        audit.capture("symbols-emoji", picker);
    }
    dismiss(picker);
}

void auditNameCompletion(GuiAudit &audit, MainWindow &window)
{
    auto *editor = window.editor();
    const auto manuscriptFont = editor->font();
    const auto restoreFont = qScopeGuard([&] { editor->setFont(manuscriptFont); });
    useLargeManuscriptFont(editor);
    editorFocus(window);
    const int ada = editor->manuscriptText().indexOf("Ada Finch");
    if (ada < 0) throw std::runtime_error("The seeded character is missing from the manuscript");
    editor->jumpTo(ada + 3, false); // After "Ada", with room to complete " Finch".
    key(editor, Qt::Key_F5);
    auto *choices = visible<QListView>(*editor, "synonymChoiceList");
    audit.capture("name-completion", choices->window());
    // Cocoa uses different native font sizes for an embedded list and a
    // popup. Compare the popup with itself after restoring the writing font.
    const QFont largeListFont = choices->font();
    const QFont largeHeadingFont = visible<QLabel>(*choices->window())->font();
    auto *referenceList = visible<QListView>(window, "charactersList");
    const auto rowHeight = [](QListView *list) {
        return list->visualRect(list->model()->index(0, 0)).height();
    };
    const int expectedRow = rowHeight(referenceList), actualRow = rowHeight(choices);
    audit.require(actualRow > 0 && expectedRow > 0 && qAbs(actualRow - expectedRow) <= 2,
                  QString("The completion row is %1 px high at a 96-point manuscript font; "
                          "the Characters list row is %2 px high").arg(actualRow).arg(expectedRow));
    key(choices, Qt::Key_Escape);
    editor->setFont(manuscriptFont);
    editorFocus(window);
    key(editor, Qt::Key_F5);
    choices = visible<QListView>(*editor, "synonymChoiceList");
    checkControlFont(audit, largeListFont, choices->font(), "The name completion list");
    checkControlFont(audit, largeHeadingFont, visible<QLabel>(*choices->window())->font(), "The name completion heading");
    audit.require(rowHeight(choices) == actualRow, "Changing the writing font preserves the completion row height");
    key(choices, Qt::Key_Escape);
}

void auditFiles(GuiAudit &audit, MainWindow &window)
{
    for (bool saving : {false, true}) {
        key(window.editor(), saving ? Qt::Key_S : Qt::Key_O,
            saving ? Qt::ControlModifier | Qt::ShiftModifier : Qt::ControlModifier);
        auto *dialog = visible<QFileDialog>(window);
        visible<QLineEdit>(*dialog, "fileNameEdit");
        visible<QDialogButtonBox>(*dialog);
        audit.capture(saving ? "file-save-as" : "file-open", dialog);
        dismiss(dialog);
        editorFocus(window);
    }
}

void auditReloadWarnings(GuiAudit &audit, MainWindow &window)
{
    // Edits to legacy companion files stay pending until the manuscript is saved.
    // Exercise all four reload confirmations while those edits are still in memory.
    QTemporaryDir temp;
    const QString original = window.path();
    const QString copy = temp.filePath("Copy.txt");
    QFile seed(copy), characters(copy + ".characters");
    if (!seed.open(QIODevice::WriteOnly) || seed.write("Book//Crumb 1: Night: Observatory") < 0
        || !characters.open(QIODevice::WriteOnly) || characters.write("Ada Finch\n") < 0)
        throw std::runtime_error("Could not write the legacy manuscript and its character list");
    seed.close();
    characters.close();
    if (!window.openDocumentInTab(copy, false, 2)) throw std::runtime_error("Could not import the legacy reload fixture");
    auto *editor = window.editor();
    editorFocus(window);
    editor->insertLiteral(" tonight");
    const int term = editor->manuscriptText().indexOf("Observatory");
    for (auto chord : {Qt::Key_C, Qt::Key_R}) {
        editor->selectRange(term, term + 11, false);
        key(editor, chord, Qt::ControlModifier | Qt::ShiftModifier);
    }
    key(editor, Qt::Key_D, Qt::ControlModifier | Qt::ShiftModifier);
    auto *words = visible<QDialog>(window, "manuscriptDictionary");
    visible<QLineEdit>(*words, "dictionaryWord")->setText("Qzvexprism");
    button(*words, "Add")->click();
    dismiss(words);
    editorFocus(window);
    key(editor, Qt::Key_B, Qt::ControlModifier | Qt::ShiftModifier);
    auto *bookmark = visible<QDialog>(window, "bookmarkEditWindow");
    visible<QLineEdit>(*bookmark, "bookmarkName")->setText("Night watch");
    button(*bookmark, "Add")->click();
    editorFocus(window);
    try {
        for (const QString &name : {QStringLiteral("characters"), QStringLiteral("recurring")}) {
            auto *tool = visible<QToolButton>(window, name + "Menu");
            action(tool->menu(), "Reload list")->trigger();
            auto *question = visible<QMessageBox>(*tool->parentWidget());
            audit.capture(name + "-reload", question);
            dismiss(question);
        }
        key(window.editor(), Qt::Key_D, Qt::ControlModifier | Qt::ShiftModifier);
        auto *dictionary = visible<QDialog>(window, "manuscriptDictionary");
        button(*dictionary, "Reload")->click();
        auto *question = visible<QMessageBox>(*dictionary);
        audit.capture("dictionary-reload", question);
        dismiss(question);
        dismiss(dictionary);

        auto *bookmarks = openBookmarks(window);
        button(*bookmarks, "Reload")->click();
        question = visible<QMessageBox>(*bookmarks);
        audit.capture("bookmark-reload", question);
        dismiss(question);
        dismiss(bookmarks);
    } catch (...) {
        window.openDocumentInTab(original);
        throw;
    }
    // Canceling the reloads deliberately leaves unsaved companions in this
    // disposable tab. Close it through the ordinary confirmation path before
    // removing its temporary directory or reopening the untouched original.
    window.closeCurrentTab();
    auto *closing = visible<QMessageBox>(window, "confirmClose");
    button(*closing, "Discard Unsaved Changes")->click();
    waitFor([&] { return window.path() != copy; }, "The disposable conflict tab did not close");
    if (!window.openDocumentInTab(original)) throw std::runtime_error("Could not reopen the original manuscript");
}

void auditTable(GuiAudit &audit, MainWindow &window)
{
    const QStringList views{"table-menu", "table-insert", "table-width", "table-column-width",
                            "table-writing", "table-pretty-text"};
    if (std::none_of(views.cbegin(), views.cend(), [&](const QString &id) { return audit.wantsView(id); })) return;
    auto *editor = window.editor();
    const auto text = editor->manuscriptText();
    editor->jumpTo(text.indexOf("Lunar eclipse"), true);
    auto *menu = topMenu(window, "Table");
    audit.require(menu->isEnabled() && editor->tableAtCaret(), "The Generic table is editable");
    if (audit.wantsView("table-menu")) inspectMenu(audit, menu, &window, "table-menu");
    audit.capture("table-writing", editor->viewport());
    if (audit.wantsView("table-writing")) {
        const auto grid = editor->tableAt(editor->textCursor().block());
        if (grid) {
            const auto source = editor->manuscriptText();
            const auto& layout = grid->parsed.layout;
            bool readable = true;
            for (int col = 0; col < grid->parsed.table.widths.size(); ++col) {
                const auto point = layout.source({0, col, 0});
                QTextCursor at(editor->document()->findBlockByNumber(grid->firstBlock + point.line));
                at.setPosition(at.position() + point.offset);
                const auto box = editor->cursorRect(at);
                readable &= editor->viewport()->rect().contains(box.center())
                    && editor->cursorForPosition(box.center()).position() == at.position();
            }
            audit.require(readable && editor->manuscriptText() == source, "The painted cells and their hit targets agree across the row");
        }
    }
    if (audit.wantsView("table-pretty-text")) {
        editor->setShowManuscriptMarkup(true);
        audit.capture("table-pretty-text", editor->viewport());
        editor->setShowManuscriptMarkup(false);
    }

    // Sample the real, blocking Insert and width dialogs inside their event loops.
    auto inspectDialog = [&](const QString &id, const QString &command) {
        if (!audit.wantsView(id)) return;
        bool captured = false;
        QTimer capture;
        capture.setSingleShot(true);
        QObject::connect(&capture, &QTimer::timeout, [&] {
            if (auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget())) {
                audit.capture(id, dialog);
                captured = true;
                dialog->reject();
            }
        });
        capture.start(100);
        action(menu, command)->trigger();
        audit.require(captured, "Open the table dialog: " + command);
    };
    inspectDialog("table-insert", "Insert Table…");
    inspectDialog("table-width", "Change Table Width…");
    inspectDialog("table-column-width", "Change Column Width…");
    audit.require(editor->manuscriptText() == text, "Canceling table dialogs preserves the manuscript");
}

void auditGeneric(GuiAudit &audit, MainWindow &window)
{
    const QString crumbFile = window.path();
    QTemporaryDir temp;
    QFile file(temp.filePath("The Observatory.txt"));
    if (!file.open(QIODevice::WriteOnly)
        || file.write("━ The Observatory\n\n— Night watch\n– – A clear night\n"
                      "Ada Finch adjusted the focus.\n– – – At the eyepiece\n"
                      "– – – – The first star\n– – – – – Vega\nShe wrote «Vega» in the log.") < 0)
        throw std::runtime_error("Could not write the generic manuscript fixture");
    auto table = PrettyTable::Table::create(3, 3, 59, PrettyTable::Border::Mixed).value();
    table.rows = {{"Station", "Time", "Observation"}, {"North", "Midnight", "Lunar eclipse"},
                  {"South", "Before dawn", "Clouds over the observatory"}};
    file.write("\n\n");
    file.write(table.render().lines.join(u'\n').toUtf8());
    file.close();
    audit.require(!window.openDocumentInTab(temp.filePath("Missing.txt")),
                  "An unreadable manuscript raises a notice");
    auto *notice = visible<QLabel>(window, "notice");
    if (!window.openDocumentInTab(file.fileName())) throw std::runtime_error("Could not open the generic manuscript");
    editorFocus(window);
    audit.require(!notice->isVisible() && notice->text().isEmpty(),
                  "Opening a different manuscript clears the preceding document's notice");
    audit.require(window.tabCount() >= 2 && visible<QTabWidget>(window, "manuscript")->currentWidget() == window.editor(),
                  "A newly opened manuscript occupies its own editor tab");
    const auto &model = window.editor()->model();
    audit.require(model.paragraphRole(0) == ParagraphRole::DocumentTitle && model.headingLevel(2) == 1
                  && model.headingLevel(3) == 2 && model.headingLevel(5) == 3 && model.headingLevel(6) == 4
                  && model.headingLevel(7) == 5, "All six Pretty Text title styles are present in the manuscript");
    audit.capture("generic-manuscript", &window);
    auditNavigationHint(audit, window, "genresSearch", "titles-hint");
    if (audit.wantsView("title-spacing-hint")) {
        window.editor()->jumpTo(window.editor()->document()->findBlockByNumber(1).position(), false);
        audit.capture("title-spacing-hint", window.editor()->viewport());
    }
    auditTable(audit, window);
    key(window.editor(), Qt::Key_I, Qt::ControlModifier | Qt::ShiftModifier);
    auto *stats = visible<QDialog>(window, "statisticsDialog");
    audit.capture("generic-statistics", stats);
    dismiss(stats);
    // Opening the same path selects the existing tab. Exercise a real open
    // on a second manuscript whose companion already contains the error.
    const QString damaged = temp.filePath("Other Observatory.txt");
    if (!file.copy(damaged)) throw std::runtime_error("Could not copy the companion-error fixture");
    QFile malformed(damaged + ".characters");
    if (!malformed.open(QIODevice::WriteOnly) || malformed.write("\"Unclosed synonym\n") < 0)
        throw std::runtime_error("Could not write the malformed companion fixture");
    malformed.close();
    if (!window.openDocumentInTab(damaged)) throw std::runtime_error("Could not load the companion-error fixture");
    editorFocus(window);
    audit.require(notice->isVisible() && notice->text().contains("closing double quote"),
                  "A warning raised by the newly opened manuscript remains visible");
    audit.capture("manuscript-notice", &window);
    if (!window.openDocumentInTab(crumbFile)) throw std::runtime_error("Could not return to the original manuscript tab");
}

void auditUnsaved(GuiAudit &audit, MainWindow &window)
{
    window.editor()->insertLiteral(" draft");
    audit.require(!window.close(), "A pending change keeps the manuscript open");
    auto *box = visible<QMessageBox>(window, "confirmClose");
    audit.capture("unsaved-changes", box);
    dismiss(box);
    window.editor()->undo();
}
}

void auditDesktopSearches(GuiAudit &audit, MainWindow &window)
{
    for (const QString &id : {QStringLiteral("bookmarks-list"), QStringLiteral("symbols")}) {
        if (!audit.wantsView(id) && !(id == "symbols" && audit.wantsView("symbols-emoji"))) continue;
        try {
            editorFocus(window);
            if (id == "bookmarks-list") {
                auto *manager = openBookmarks(window);
                captureBookmarkList(audit, manager);
                dismiss(manager);
            } else {
                auditSymbols(audit, window);
            }
        } catch (const std::exception &error) {
            audit.require(false, id + ": " + QString::fromUtf8(error.what()));
            for (auto *dialog : window.findChildren<QDialog *>())
                if (dialog->isVisible()) dialog->reject();
            settle();
        }
    }
}

void auditWindows(GuiAudit &audit, MainWindow &window)
{
    // Keep independent paths running when one view fails to open. No
    // screenshot may be credited to a stale, hidden or replacement widget.
    const auto inspect = [&](const QStringList &views, const std::function<void()> &scenario) {
        if (std::none_of(views.cbegin(), views.cend(), [&](const QString &view) {
            return audit.wantsView(view);
        })) return;
        try {
            editorFocus(window);
            scenario();
        } catch (const std::exception &e) {
            audit.require(false, views.first() + ": " + QString::fromUtf8(e.what()));
        }
        if (auto *popup = QApplication::activePopupWidget()) popup->hide();
        const auto dialogs = window.findChildren<QDialog *>();
        for (auto *dialog : dialogs) if (dialog->isVisible()) dialog->reject();
        settle();
    };
    inspect({"document-menu", "document-menu-edit", "document-menu-navigate", "document-menu-view", "document-menu-window", "macos-menu-bar"},
            [&] { auditMenus(audit, window); });
    inspect({"search-and-replace", "search-modes", "recent-searches"}, [&] { auditSearch(audit, window); });
    inspect({"history-hint", "genres-hint", "characters-hint", "recurring-hint"}, [&] {
        auditNavigationHint(audit, window, "charactersSearch", "characters-hint");
        auditNavigationHint(audit, window, "recurringSearch", "recurring-hint");
        auditNavigationHint(audit, window, "historySearch", "history-hint");
        auditNavigationHint(audit, window, "genresSearch", "genres-hint");
    });
    inspect({"settings-writing", "settings-terms", "settings-generic-mode", "settings-crumb-mode", "underline-color"}, [&] { auditSettings(audit, window); });
    inspect({"keyboard-shortcuts", "about", "license", "full-crumb-title", "statistics", "arrange-panels"},
            [&] { auditInformation(audit, window); });
    inspect({"bookmark-add", "bookmarks-tree", "bookmark-rename-category", "bookmarks-list", "bookmark-edit",
             "bookmark-delete", "column-menu"}, [&] { auditBookmarks(audit, window); });
    for (const QString &name : {QStringLiteral("characters"), QStringLiteral("recurring")})
    {
        QStringList views{name + "-menu", name + "-add", name + "-edit", name + "-delete"};
        if (name == "characters") views << "occurrences" << "occurrences-hint";
        inspect(views, [&] { auditSynonyms(audit, window, name); });
    }
    inspect({"spelling", "dictionary", "editor-context-menu", "spelling-menu"}, [&] { auditSpelling(audit, window); });
    inspect({"offline-thesaurus", "today-count", "startup-backup"}, [&] { auditWritingAids(audit, window); });
    inspect({"symbols", "symbols-emoji"}, [&] { auditSymbols(audit, window); });
    inspect({"name-completion"}, [&] { auditNameCompletion(audit, window); });
    inspect({"file-open", "file-save-as"}, [&] { auditFiles(audit, window); });
    inspect({"characters-reload", "recurring-reload", "dictionary-reload", "bookmark-reload"},
            [&] { auditReloadWarnings(audit, window); });
    inspect({"generic-manuscript", "generic-statistics", "manuscript-notice", "title-spacing-hint", "titles-hint",
             "table-menu", "table-insert", "table-width", "table-column-width", "table-writing", "table-pretty-text"},
            [&] { auditGeneric(audit, window); });
    inspect({"unsaved-changes"}, [&] { auditUnsaved(audit, window); });
}
