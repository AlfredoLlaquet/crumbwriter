#include "mainwindow.h"
#include "manuscripteditor.h"
#include "preferences.h"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QElapsedTimer>
#include <QFile>
#include <QInputDialog>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QPushButton>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>
#include <cstdio>
#include <cstdlib>

namespace {
void require(bool ok, const char *description)
{
    if (!ok) {
        std::fprintf(stderr, "Table command failed: %s\n", description);
        std::exit(1);
    }
}

void equalText(const QString &actual, const QString &expected, const char *description)
{
    if (actual != expected) {
        std::fprintf(stderr, "%s\nExpected [%s]\nActual [%s]\n", description, qPrintable(expected), qPrintable(actual));
        std::exit(1);
    }
}

QAction *command(QMenu *menu, const QString &caption)
{
    for (auto *action : menu->actions())
        if (action->text().section(u'\t', 0, 0).remove(u'&') == caption) return action;
    require(false, qPrintable(caption));
    return nullptr;
}

void move(ManuscriptEditor *editor, int block, int offset)
{
    QTextCursor cursor(editor->document()->findBlockByNumber(block));
    cursor.setPosition(cursor.position() + offset);
    editor->setTextCursor(cursor);
}

void chooseWidth(QMenu *menu, const QString &caption, int width)
{
    QTimer::singleShot(0, [width] {
        auto *input = qobject_cast<QInputDialog *>(QApplication::activeModalWidget());
        require(input != nullptr, "width command opens an integer dialog");
        input->setIntValue(width);
        input->accept();
    });
    command(menu, caption)->trigger();
}

void insertSmall(QMenu *menu)
{
    QTimer::singleShot(0, [] {
        auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        require(dialog != nullptr, "small-table insertion dialog");
        dialog->findChild<QSpinBox *>("tableRows")->setValue(1);
        dialog->findChild<QSpinBox *>("tableColumns")->setValue(1);
        dialog->findChild<QSpinBox *>("tableWidth")->setValue(5);
        dialog->accept();
    });
    command(menu, "Insert Table…")->trigger();
}

void checkSaved(MainWindow &window, QAction *save, const QString &path, const QByteArray &expected)
{
    auto *status = window.findChild<QLabel *>("documentStatus");
    require(status, "visible save status");
    save->trigger();
    QElapsedTimer wait;
    wait.start();
    // A QFile opened for reading can prevent Windows from replacing the target.
    // Wait for the same completion notice the writer sees, then inspect the bytes.
    while (status->text() != "Saved" && wait.elapsed() < 5000) {
        QApplication::processEvents();
        QThread::msleep(5);
    }
    require(status->text() == "Saved", qPrintable("save status: " + status->text()));
    QFile source(path);
    require(source.open(QIODevice::ReadOnly), "open saved table");
    require(source.readAll() == expected, "saving writes the repaired Pretty Text grid and cell padding");
}

void diskRepair(Preferences &prefs, const QTemporaryDir &directory)
{
    const QString valid = QStringLiteral("┌──────┬──────┐\n│ Ada  │ Tea  │\n└──────┴──────┘");
    QString damaged = valid;
    damaged.replace("Ada  ", "Ada ");
    const QString path = directory.filePath("Tables.txt");
    QFile source(path);
    require(source.open(QIODevice::WriteOnly) && source.write(damaged.toUtf8()) == damaged.toUtf8().size(), "external Pretty Text table");
    source.close();
    MainWindow window(prefs);
    require(window.loadDocument(path), "open table manuscript");
    window.show();
    auto *editor = window.editor();
    require(editor->manuscriptText() == valid, "safely repair an external table when opening in writing view");
    auto *file = window.findChild<QMenuBar *>("manuscriptMenuBar")->actions().first()->menu();
    auto *save = command(file, "Save");
    checkSaved(window, save, path, valid.toUtf8());
    editor->setShowManuscriptMarkup(true);
    auto altered = damaged;
    altered.replace("Ada", "Eve");
    auto all = editor->textCursor();
    all.select(QTextCursor::Document);
    all.insertText(altered);
    require(editor->manuscriptText() == altered, "raw source can be edited directly");
    editor->setShowManuscriptMarkup(false);
    auto corrected = valid;
    corrected.replace("Ada", "Eve");
    require(editor->manuscriptText() == corrected, "returning to writing view repairs spacing around the changed text");
    checkSaved(window, save, path, corrected.toUtf8());
}

void run(Preferences &prefs)
{
    MainWindow window(prefs);
    window.show();
    auto *menu = window.findChild<QMenu *>("tableMenu");
    auto *editor = window.editor();
    auto *style = window.findChild<QComboBox *>("lineStyle");
    require(menu && style, "Table menu and paragraph style are available");
    editor->loadText("Book//Crumb 1: Title: Words");
    require(!menu->isEnabled(), "Table disabled in Crumb mode");
    editor->loadText("Alphaomega\nAfter");
    move(editor, 0, 5);
    require(menu->isEnabled() && !command(menu, "Delete Table")->isEnabled(),
            "prose enables insertion only");
    QTimer::singleShot(0, [&] {
        auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        require(dialog && dialog->objectName() == "insertTableDialog", "insert dialog");
        auto *rows = dialog->findChild<QSpinBox *>("tableRows");
        auto *cols = dialog->findChild<QSpinBox *>("tableColumns");
        auto *width = dialog->findChild<QSpinBox *>("tableWidth");
        auto *border = dialog->findChild<QComboBox *>("tableBorders");
        auto *buttons = dialog->findChild<QDialogButtonBox *>();
        auto *message = dialog->findChild<QLabel *>("tableSizeMessage");
        require(rows && cols && width && border && buttons && message, "complete insert controls");
        require(width->value() == 120 && border->count() == 4, "120 characters and four border styles");
        rows->setValue(2); cols->setValue(2);
        width->setValue(8);
        require(!buttons->button(QDialogButtonBox::Ok)->isEnabled() && !message->text().isEmpty(),
                "infeasible dimensions explain the problem before insertion");
        width->setValue(15);
        border->setCurrentText("Mixed");
        buttons->button(QDialogButtonBox::Ok)->click();
    });
    command(menu, "Insert Table…")->trigger();
    const QString empty = QStringLiteral("┏━━━━━━┯━━━━━━┓\n┃      │      ┃\n┠──────┼──────┨\n┃      │      ┃\n┗━━━━━━┷━━━━━━┛");
    equalText(editor->manuscriptText(), "Alpha\n" + empty + "\nomega\nAfter", "empty saved grid splits the paragraph at the caret");
    require(editor->tableAtCaret() && !style->isEnabled() && command(menu, "Add Row")->isEnabled(), "cursor in first cell with table commands enabled and titles disabled");
    editor->undo();
    require(editor->manuscriptText() == "Alphaomega\nAfter" && editor->textCursor().position() == 5,
            "one undo restores original text and caret");
    editor->redo();
    require(editor->tableAtCaret(), "redo restores the cell position");

    const QString grid = QStringLiteral("┌──────┬──────┐\n│ Ada  │ Tea  │\n├──────┼──────┤\n│ Bob  │ Soup │\n└──────┴──────┘");
    const QString document = "Before\n" + grid + "\nAfter";
    editor->loadText(document);
    move(editor, 2, 3);
    command(menu, "Add Row")->trigger();
    auto located = editor->tableAt(editor->textCursor().block());
    require(located && located->parsed.table.rows.size() == 3 && located->parsed.table.rows[1][0].isEmpty(),
            "add an empty row below the current row");
    command(menu, "Delete Row")->trigger();
    require(editor->manuscriptText() == document, "delete acts on the newly selected row");
    move(editor, 2, 3);
    command(menu, "Add Column")->trigger();
    located = editor->tableAt(editor->textCursor().block());
    require(located && located->parsed.table.widths.size() == 3 && located->parsed.table.width() == 15 &&
            located->parsed.table.rows[0][1].isEmpty() && located->parsed.table.rows[0][2] == "Tea",
            "add an empty column to the right without losing text or increasing total width");
    command(menu, "Delete Column")->trigger();
    located = editor->tableAt(editor->textCursor().block());
    require(located && located->parsed.table.widths.size() == 2 && located->parsed.table.rows[1][1] == "Soup", "delete acts on the new column");
    move(editor, 2, 2);
    auto selection = editor->textCursor();
    selection.setPosition(selection.position() + 2, QTextCursor::KeepAnchor);
    editor->setTextCursor(selection);
    chooseWidth(menu, "Change Table Width…", 25);
    located = editor->tableAt(editor->textCursor().block());
    require(located && located->parsed.table.width() == 25 && editor->textCursor().selectedText() == "Ad",
            "resizing table keeps the selected cell text");
    chooseWidth(menu, "Change Column Width…", 8);
    located = editor->tableAt(editor->textCursor().block());
    require(located && located->parsed.table.widths[0] == 8 && located->parsed.table.width() == 25 &&
            editor->textCursor().selectedText() == "Ad", "column width excludes padding and keeps the overall width");
    command(menu, "Convert Table to Normal Text")->trigger();
    require(editor->manuscriptText() == "Before\nAda Tea\nBob Soup\nAfter", "convert preserves cell text in reading order");
    editor->undo();
    require(editor->tableAtCaret(), "conversion is a single undoable operation");

    const QString small = QStringLiteral("┌───┐\n│ A │\n└───┘");
    editor->loadText("Before\n" + small + "\nAfter");
    move(editor, 2, 2);
    chooseWidth(menu, "Change Column Width…", 5);
    located = editor->tableAt(editor->textCursor().block());
    require(located && located->parsed.table.widths == QList<int>{5} && located->parsed.table.width() == 9 &&
            located->parsed.table.rows[0][0] == "A", "resizing the only column adjusts the full table width");
    chooseWidth(menu, "Change Column Width…", 1);
    require(editor->manuscriptText() == "Before\n" + small + "\nAfter",
            "one writable character occupies five positions with padding and borders");
    command(menu, "Add Column")->trigger();
    require(editor->manuscriptText() == "Before\n" + small + "\nAfter" &&
            !window.findChild<QLabel *>("notice")->text().isEmpty(), "adding an impossible column explains why and preserves source");
    editor->setShowManuscriptMarkup(true);
    command(menu, "Delete Table")->trigger();
    require(editor->manuscriptText() == "Before\nAfter", "raw-view delete removes the entire grid and joins surrounding paragraphs cleanly");
    editor->undo();
    require(editor->manuscriptText() == "Before\n" + small + "\nAfter", "undo restores deleted table including contents");
    editor->loadText(small + "\n\nAfter");
    move(editor, 0, 0);
    command(menu, "Delete Table")->trigger();
    require(editor->manuscriptText() == "\nAfter", "delete at beginning preserves neighboring blank line");
    editor->loadText("Before\n\n" + small);
    move(editor, 4, 0);
    command(menu, "Delete Table")->trigger();
    require(editor->manuscriptText() == "Before\n", "delete at end preserves neighboring blank line");

    editor->setShowManuscriptMarkup(false);
    const QString blank = QStringLiteral("┌───┐\n│   │\n└───┘");
    editor->loadText("Prose");
    move(editor, 0, 0);
    insertSmall(menu);
    require(editor->manuscriptText() == blank + "\nProse", "insert at document start preserves the first paragraph");
    move(editor, 3, 5);
    insertSmall(menu);
    require(editor->manuscriptText() == blank + "\nProse\n" + blank, "insert at document end keeps the last paragraph");
    insertSmall(menu);
    const QString separate = blank + "\nProse\n" + blank + "\n" + blank;
    require(editor->manuscriptText() == separate && editor->tableAtCaret(), "insert from a cell creates a separate neighboring table");
    QTimer::singleShot(0, [&] {
        auto *input = qobject_cast<QInputDialog *>(QApplication::activeModalWidget());
        require(input != nullptr, "active width dialog");
        window.newTab();
        input->setIntValue(27);
        input->accept();
    });
    command(menu, "Change Table Width…")->trigger();
    require(editor->manuscriptText() == separate && window.editor() != editor && window.editor()->manuscriptText().isEmpty(),
            "a stale dialog cannot change the former table or a different manuscript");
}
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QTemporaryDir directory;
    require(directory.isValid(), "temporary directory");
    qputenv("XDG_STATE_HOME", directory.path().toUtf8());
    Preferences prefs(directory.filePath("settings.ini"));
    prefs.settings().setValue("editor/backup", false);
    run(prefs);
    diskRepair(prefs, directory);
    return 0;
}
