#include "genericparagraph.h"
#include "mainwindow.h"
#include "manuscripteditor.h"
#include "preferences.h"
#include "prettytext.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QComboBox>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QFontMetricsF>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTextLayout>
#include <QThread>
#include <array>
#include <cstdio>
#include <cstdlib>

namespace {
QString scenario;
void check(bool okay, const char *expression, int line)
{
    if (!okay) {
        std::fprintf(stderr, "Title workflow, %s, line %d: %s\n", qPrintable(scenario), line, expression);
        std::exit(1);
    }
}
#define CHECK(expression) check(bool(expression), #expression, __LINE__)

void key(QWidget *widget, int code, const QString &text = {}, Qt::KeyboardModifiers mods = {})
{
    QKeyEvent press(QEvent::KeyPress, code, mods, text);
    QApplication::sendEvent(widget, &press);
    QKeyEvent release(QEvent::KeyRelease, code, mods, text);
    QApplication::sendEvent(widget, &release);
}

void styleChord(ManuscriptEditor *editor, int style)
{
    key(editor, Qt::Key_K, {}, Qt::ControlModifier | Qt::ShiftModifier);
    if (style == -1) key(editor, Qt::Key_M, "m");
    else key(editor, Qt::Key_0 + style, QString::number(style));
}

QTextBlock block(ManuscriptEditor &editor, int row)
{
    const auto value = editor.document()->findBlockByNumber(row);
    CHECK(value.isValid());
    return value;
}

QRect caretOn(ManuscriptEditor &editor, int row)
{
    auto cursor = QTextCursor(block(editor, row));
    cursor.movePosition(QTextCursor::EndOfBlock);
    return editor.cursorRect(cursor);
}

void clickCaret(ManuscriptEditor &editor, const QRect &caret)
{
    const QPoint point = caret.center();
    QWidget *target = editor.viewport();
    for (auto type : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease}) {
        QMouseEvent event(type, point, target->mapToGlobal(point), Qt::LeftButton,
                          type == QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton, {});
        QApplication::sendEvent(target, &event);
    }
}

void enterText(ManuscriptEditor &editor, const QString &text)
{
    for (auto ch : text)
        key(&editor, ch.toUpper().unicode(), QString(ch));
}

constexpr std::array<int, 6> styles {-1, 1, 2, 3, 4, 5};

void styleAndSpacingMatrix(ManuscriptEditor &editor)
{
    editor.setSmartLists(false, false);
    auto font = editor.writingFont();
    font.setPointSize(14);
    editor.setViewFonts(font, QFont("monospace", 12));
    // Give each configurable size a distinct value to catch swapped before/after fields.
    for (int mask = 0; mask < 4; ++mask) {
        TitleSpacing spacing;
        for (int side = 0; side < 2; ++side) spacing.enabled[side] = (mask & (1 << side)) != 0;
        spacing.height = {75, 35};
        editor.setTitleSpacing(spacing);
        const int before = spacing.enabled[TitleSpacing::BlankBefore] ? 1 : 0;
        const int after = spacing.enabled[TitleSpacing::BlankAfter] ? 1 : 0;
        for (int style : styles) {
            for (const QString &initial : {QString(), QStringLiteral("Été")}) {
                scenario = QString("style %1, spacing mask %2, text '%3'").arg(style).arg(mask).arg(initial);
                editor.loadText(initial);
                editor.jumpTo(initial.size(), false);
                editor.applyHeading(style);
                QApplication::processEvents();
                const QString top(before, u'\n'), bottom(after, u'\n');
                const QString styled = top + PrettyText::prefix(style) + initial + bottom;
                CHECK(editor.manuscriptText() == styled);
                CHECK(editor.textCursor().blockNumber() == before);
                CHECK(editor.textCursor().atBlockEnd());
                const auto titleCaret = editor.cursorRect();
                const int start = block(editor, before).position() + PrettyText::prefixSize(style);
                const auto titleFor = style == -1 ? GenericParagraph::mainTitleScale : GenericParagraph::titleScales[style - 1];
                auto titleFont = font;
                titleFont.setPointSizeF(font.pointSizeF() * titleFor);
                CHECK(qAbs(titleCaret.height() - QFontMetricsF(titleFont, &editor).height()) <= 3);
                CHECK(editor.cursorForPosition(titleCaret.center()).blockNumber() == before);
                if (before) CHECK(caretOn(editor, 0).bottom() < titleCaret.top());
                if (after) CHECK(caretOn(editor, before + 1).top() > titleCaret.bottom());
                editor.setShowManuscriptMarkup(true);
                CHECK(editor.manuscriptText() == styled);
                editor.setShowManuscriptMarkup(false);
                CHECK(editor.textCursor().position() == start + initial.size());
                editor.undo();
                CHECK(editor.manuscriptText() == initial);
                editor.redo();
                CHECK(editor.manuscriptText() == styled);
                editor.jumpTo(start, false);
                editor.applyHeading(style == 2 ? 3 : 2);
                CHECK(editor.blockCount() == 1 + before + after);
                editor.applyHeading(0);
                CHECK(editor.manuscriptText() == top + initial + bottom);
                for (auto b = editor.document()->begin(); b.isValid(); b = b.next())
                    CHECK(editor.titleSpacingSide(b) == -1);
                editor.applyHeading(style);
                CHECK(editor.manuscriptText() == top + styled + bottom);
                CHECK(editor.textCursor().blockNumber() == before * 2);
            }
        }
    }
}

void sharedTitleLine(ManuscriptEditor &editor)
{
    for (bool before : {false, true}) for (bool after : {false, true}) {
        TitleSpacing spacing;
        spacing.enabled = {before, after};
        editor.setTitleSpacing(spacing);
        for (const auto& between : QStringList{"", "intervening prose", "\n"}) {
            const QString original = "━ Upper\n" + between + "\nLower";
            editor.loadText(original);
            editor.jumpTo(editor.document()->lastBlock().position(), false);
            editor.applyHeading(2);
            const bool insert = before && !between.isEmpty();
            CHECK(editor.manuscriptText() == "━ Upper\n" + between + (insert ? "\n\n" : "\n") + "– – Lower" + (after ? "\n" : ""));
            const auto upperNeighbor = editor.document()->findBlockByNumber(1);
            editor.jumpTo(upperNeighbor.position(), false);
            const bool sized = editor.titleSpacingSide(upperNeighbor) >= 0;
            const auto styled = editor.manuscriptText();
            editor.changeRule(true);
            CHECK(sized ? editor.manuscriptText() == styled : editor.onRule());
        }
    }
}

void neighboringTitles(ManuscriptEditor &editor)
{
    for (int sides = 0; sides < 4; ++sides) {
        TitleSpacing setting;
        setting.enabled = {bool(sides & 1), bool(sides & 2)};
        setting.height = {70, 30};
        editor.setTitleSpacing(setting);
        for (int count : {0, 1, 2, 3, 5}) {
            for (bool fill : {false, true}) {
                scenario = QString("neighboring titles, sides %1, %2 intervening lines, filled %3")
                    .arg(sides).arg(count).arg(fill);
                QStringList lines {QStringLiteral("– – – Upper")};
                for (int i = 0; i < count; ++i)
                    lines << (fill ? QStringLiteral("Prose") : QString());
                lines << QStringLiteral("━ Lower");
                editor.loadText(lines.join(u'\n'));
                QApplication::processEvents();
                for (int row = 0; row < lines.size(); ++row) {
                    const bool upperNeighbor = row == 1 && row <= count;
                    const bool lowerNeighbor = row == count && row > 0;
                    const int expected = lowerNeighbor && (sides & 1) ? TitleSpacing::BlankBefore
                        : upperNeighbor && (sides & 2) ? TitleSpacing::BlankAfter : -1;
                    CHECK(editor.titleSpacingSide(block(editor, row)) == expected);
                    const auto caret = caretOn(editor, row);
                    if (expected >= 0) {
                        auto f = editor.writingFont();
                        f.setPointSizeF(f.pointSizeF() * setting.height[expected] / 100.);
                        CHECK(qAbs(caret.height() - QFontMetricsF(f, &editor).height()) <= 2);
                    }
                    if (row) CHECK(caret.top() > caretOn(editor, row - 1).bottom());
                    clickCaret(editor, caret);
                    CHECK(editor.textCursor().blockNumber() == row);
                }
                CHECK(editor.manuscriptText() == lines.join(u'\n'));
            }
        }
    }
}

void writingInWindow(MainWindow &window)
{
    scenario = "Main Title through the toolbar in a blank tab";
    auto &editor = *window.editor();
    auto *combo = window.findChild<QComboBox *>("lineStyle");
    CHECK(combo && combo->isEnabled());
    TitleSpacing spacing;
    spacing.height[TitleSpacing::BlankAfter] = 30;
    editor.setTitleSpacing(spacing);
    editor.setFocus();
    combo->showPopup();
    auto *list = combo->view();
    key(list, Qt::Key_Home);
    key(list, Qt::Key_Return);
    QApplication::processEvents();
    CHECK(combo->currentData().toInt() == -1);
    CHECK(editor.manuscriptText() == QStringLiteral("\n━ \n"));
    CHECK(editor.textCursor().blockNumber() == 1);
    const int big = editor.cursorRect().height();
    enterText(editor, "This is the main title");
    CHECK(editor.cursorRect().height() == big);
    key(&editor, Qt::Key_Up);
    CHECK(editor.textCursor().blockNumber() == 0);
    const int upperHeight = editor.cursorRect().height();
    CHECK(upperHeight < big);
    enterText(editor, "Hello");
    CHECK(editor.cursorRect().height() == upperHeight);
    key(&editor, Qt::Key_Down);
    key(&editor, Qt::Key_End);
    key(&editor, Qt::Key_Return, "\r");
    CHECK(editor.textCursor().blockNumber() == 2);
    CHECK(editor.blockCount() == 3);
    const int lowerHeight = editor.cursorRect().height();
    CHECK(lowerHeight < upperHeight);
    key(&editor, Qt::Key_Up);
    CHECK(editor.textCursor().blockNumber() == 1 && editor.cursorRect().height() == big);
    key(&editor, Qt::Key_End);
    enterText(editor, "G");
    CHECK(editor.manuscriptText() == QStringLiteral("Hello\n━ This is the main titleG\n"));
    clickCaret(editor, caretOn(editor, 2));
    enterText(editor, "Below");
    CHECK(editor.cursorRect().height() == lowerHeight);
    CHECK(editor.manuscriptText().endsWith("\nBelow"));
    key(&editor, Qt::Key_Up);
    key(&editor, Qt::Key_End);
    key(&editor, Qt::Key_Return, "\r");
    CHECK(editor.textCursor().blockNumber() == 2 && editor.textCursor().atBlockStart());
    CHECK(editor.blockCount() == 3 && block(editor, 2).text() == "Below");

    scenario = "window resize with a wrapped title, paragraphs and selection";
    const QString words = QStringLiteral("The long title wraps across several visual lines. ").repeated(5).trimmed();
    editor.loadText("Above\n━ " + words + "\nBelow");
    for (int width : {560, 980}) {
        window.resize(width, 700);
        QApplication::processEvents();
        CHECK(block(editor, 1).layout()->lineCount() > 1);
        editor.jumpTo(block(editor, 1).position() + block(editor, 1).length() - 1, false);
        key(&editor, Qt::Key_Return, "\r");
        CHECK(editor.textCursor().blockNumber() == 2 && editor.cursorRect().height() == lowerHeight);
        const auto start = block(editor, 0).position(), end = block(editor, 2).position() + 5;
        editor.selectRange(start, end, false);
        CHECK(editor.selectionText() == "Above\n" + words + "\nBelow");
        editor.setShowManuscriptMarkup(true);
        CHECK(editor.selectionText() == "Above\n━ " + words + "\nBelow");
        editor.setShowManuscriptMarkup(false);
    }
}

QByteArray read(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

class StatusPaints final : public QObject {
public:
    explicit StatusPaints(MainWindow &window)
        : label(window.findChild<QLabel *>("documentStatus"))
    {
        CHECK(label);
        label->installEventFilter(this);
    }

    QStringList messages;
    QLabel *label;

protected:
    bool eventFilter(QObject *, QEvent *event) override
    {
        if (event->type() == QEvent::Paint) messages << label->text();
        return false;
    }
};

void saveAndRestore(Preferences &prefs, const QTemporaryDir &directory)
{
    scenario = "saving empty titles at both file edges and restoring open tabs";
    QJsonObject workspace;
    const auto first = directory.filePath("First.txt"), last = directory.filePath("Last.txt");
    const auto expectedFirst = QStringLiteral("\n– – – – – \n\nBody"), expectedLast = QStringLiteral("Other\n\n━ \n");
    int lastCaret = 0;
    {
        MainWindow window(prefs);
        window.activateManuscript(false);
        QApplication::processEvents();
        StatusPaints status(window);
        for (const QString &path : {first, last}) {
            QFile file(path);
            CHECK(file.open(QIODevice::WriteOnly));
            const QByteArray initial = path == first ? "\nBody" : "Other\n";
            CHECK(file.write(initial) == initial.size());
            file.close();
            CHECK(window.openDocumentInTab(path));
            CHECK(status.messages.contains(QStringLiteral("Opening %1…").arg(QFileInfo(path).fileName())));
            CHECK(!status.label->text().startsWith("Opening "));
            auto *editor = window.editor();
            editor->jumpTo(path == first ? 0 : initial.size(), false);
            styleChord(editor, path == first ? 5 : -1);
            const auto expected = path == first ? expectedFirst : expectedLast;
            CHECK(editor->manuscriptText() == expected);
            key(editor, Qt::Key_S, {}, Qt::ControlModifier);
            QElapsedTimer wait;
            wait.start();
            while ((read(path) != expected.toUtf8() || QFile::exists(path + ".companions-pending")) && wait.elapsed() < 10000) {
                QApplication::processEvents();
                QThread::msleep(3);
            }
            CHECK(read(path) == expected.toUtf8());
            CHECK(!QFile::exists(path + ".fmt") && !QFile::exists(path + ".companions-pending"));
            lastCaret = editor->textCursor().position();
        }
        CHECK(window.tabCount() == 2 && window.path() == last);
        workspace = window.workspaceState();
    }
    MainWindow reopened(prefs);
    reopened.activateManuscript(false);
    QApplication::processEvents();
    StatusPaints status(reopened);
    CHECK(reopened.restoreWorkspace(workspace).isEmpty());
    CHECK(status.messages.contains(QStringLiteral("Reopening tab 1 of 2 — First.txt")));
    CHECK(status.messages.contains(QStringLiteral("Reopening tab 2 of 2 — Last.txt")));
    CHECK(!status.label->text().startsWith("Reopening"));
    CHECK(reopened.tabCount() == 2 && reopened.path() == last);
    CHECK(reopened.editor()->textCursor().position() == lastCaret);
    CHECK(reopened.editor()->manuscriptText() == expectedLast);
    CHECK(PrettyText::heading(reopened.editor()->textCursor().block().text()) == -1);
    auto *tabs = reopened.findChild<QTabWidget *>();
    CHECK(tabs);
    tabs->setCurrentIndex(0);
    CHECK(reopened.path() == first && reopened.editor()->manuscriptText() == expectedFirst);
    CHECK(PrettyText::heading(reopened.editor()->textCursor().block().text()) == 5);
}
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QTemporaryDir directory;
    CHECK(directory.isValid());
    qputenv("XDG_STATE_HOME", directory.path().toUtf8());
    Preferences prefs(directory.filePath("prefs.ini"));
    prefs.settings().setValue("editor/live-save", false);
    prefs.settings().setValue("editor/auto-blank-after-paragraph", false);
    auto font = prefs.manuscriptFont();
    font.setPointSize(14);
    prefs.setWritingFont(font);
    {
        MainWindow window(prefs);
        window.resize(980, 700);
        window.activateManuscript(false);
        QApplication::processEvents();
        writingInWindow(window);
    }
    ManuscriptEditor editor;
    editor.resize(720, 700);
    editor.show();
    editor.setFocus();
    styleAndSpacingMatrix(editor);
    sharedTitleLine(editor);
    neighboringTitles(editor);
    saveAndRestore(prefs, directory);
    std::puts("Title workflows passed (48 style and spacing cases, 40 neighboring-title cases, window input and file round trips).");
    return 0;
}
