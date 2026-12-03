#include "prettytext.h"
#include "manuscripteditor.h"
#include <QApplication>
#include <QClipboard>
#include <QFontInfo>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <cstdio>
#include <cstdlib>

namespace {
void require(bool ok, const char* message)
{
    if (!ok) {
        std::fprintf(stderr, "Table editor failed: %s\n", message);
        std::exit(1);
    }
}
void key(ManuscriptEditor& editor, int key, Qt::KeyboardModifiers mods = {})
{
    QKeyEvent event(QEvent::KeyPress, key, mods);
    QApplication::sendEvent(&editor, &event);
}
void type(ManuscriptEditor& editor, const QString& text)
{
    QInputMethodEvent event;
    event.setCommitString(text);
    QApplication::sendEvent(&editor, &event);
}
ManuscriptEditor::LocatedTable grid(ManuscriptEditor& editor)
{
    auto found = editor.tableAt(editor.document()->findBlockByNumber(1));
    require(bool(found), "document contains a recognized table");
    return *found;
}
void place(ManuscriptEditor& editor, int row, int column, int offset)
{
    const auto table = grid(editor);
    const auto source = table.parsed.layout.source({row, column, offset});
    auto cursor = QTextCursor(editor.document()->findBlockByNumber(table.firstBlock + source.line));
    cursor.setPosition(cursor.position() + source.offset);
    editor.setTextCursor(cursor);
}
PrettyTable::Position position(ManuscriptEditor& editor)
{
    const auto table = grid(editor);
    const auto cursor = editor.textCursor();
    return table.parsed.layout.position(cursor.blockNumber() - table.firstBlock, cursor.positionInBlock());
}
void at(ManuscriptEditor& editor, int row, int col, int offset)
{
    const auto where = position(editor);
    require(where.row == row && where.column == col && where.offset == offset, "caret in the expected cell and offset");
}
void oneVisualLine(ManuscriptEditor& editor, const QTextBlock& block, const char* message)
{
    editor.document()->documentLayout()->blockBoundingRect(block);
    auto* layout = block.layout();
    if (layout->lineCount() == 1 && layout->lineAt(0).horizontalAdvance() <= layout->lineAt(0).width() + 1.) return;
    std::fprintf(stderr, "block=%d font=%s viewport=%d margin=%.1f text=%s\n", block.blockNumber(),
                 qPrintable(QFontInfo(editor.font()).family()), editor.viewport()->width(),
                 editor.document()->documentMargin(), qPrintable(block.text()));
    for (int i = 0; i < layout->lineCount(); ++i) {
        const auto line = layout->lineAt(i);
        std::fprintf(stderr, "visual line %d: start=%d length=%d advance=%.2f available=%.2f\n", i,
                     line.textStart(), line.textLength(), line.horizontalAdvance(), line.width());
    }
    QTextLayout measured(block.text(), editor.font(), editor.viewport());
    measured.setFormats(layout->formats());
    auto options = layout->textOption();
    options.setWrapMode(QTextOption::NoWrap);
    measured.setTextOption(options);
    measured.beginLayout();
    auto whole = measured.createLine();
    whole.setLineWidth(layout->lineAt(0).width());
    measured.endLayout();
    std::fprintf(stderr, "complete line advance=%.2f\n", whole.horizontalAdvance());
    for (const auto& range : measured.formats()) {
        const auto font = range.format.font();
        const auto measuredAdvance = QFontMetricsF(font, editor.viewport()).horizontalAdvance(block.text().mid(range.start, range.length));
        std::fprintf(stderr, "range %d+%d stretch=%d spacing=%.3f x=%.2f..%.2f measured=%.2f\n",
                     range.start, range.length, font.stretch(), font.letterSpacing(), whole.cursorToX(range.start),
                     whole.cursorToX(range.start + range.length), measuredAdvance);
    }
    require(false, message);
}
void select(ManuscriptEditor& editor, PrettyTable::Position a, PrettyTable::Position b)
{
    place(editor, a.row, a.column, a.offset);
    const auto table = grid(editor);
    const auto dest = table.parsed.layout.source(b);
    auto cursor = editor.textCursor();
    cursor.setPosition(editor.document()->findBlockByNumber(table.firstBlock + dest.line).position() + dest.offset,
                       QTextCursor::KeepAnchor);
    editor.setTextCursor(cursor);
}
}
int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    ManuscriptEditor editor;
    editor.resize(720, 460);
    editor.show();
    editor.activateWindow();
    editor.setFocus();
    QApplication::processEvents();
    editor.setSmartPunctuation(false);
    auto settings = editor.writingSpacing();
    settings.autoBlank = false;
    editor.setWritingSpacing(settings);
    const auto blank = PrettyTable::Table::create(2, 2, 29, PrettyTable::Border::Mixed).value();
    editor.loadText(QStringLiteral("Before\n\nAfter"));
    editor.writeTable(7, 7, blank, {0, 0, 0});
    at(editor, 0, 0, 0);
    const QString emptySource = editor.manuscriptText();
    type(editor, "1. Ada");
    at(editor, 0, 0, 6);
    key(editor, Qt::Key_Return);
    require(editor.suggestion() == "2. ", "Enter proposes the next item within a cell");
    type(editor, "Two");
    require(grid(editor).parsed.table.rows[0][0] == "1. Ada\n2. Two", "next item persisted in this cell");
    key(editor, Qt::Key_Tab);
    at(editor, 0, 1, 0);
    type(editor, "red");
    require(grid(editor).parsed.table.rows[0][1] == "red", "horizontal neighbors have independent lists");
    key(editor, Qt::Key_Tab);
    at(editor, 1, 0, 0);
    type(editor, "Three");
    require(grid(editor).parsed.table.rows[1][0] == "3. Three", "lists continue from the last item in the cell above");
    key(editor, Qt::Key_Backtab, Qt::ShiftModifier);
    at(editor, 0, 1, 0);
    key(editor, Qt::Key_Left);
    at(editor, 0, 0, 13);
    key(editor, Qt::Key_Right);
    at(editor, 0, 1, 0);
    key(editor, Qt::Key_Down);
    at(editor, 1, 1, 0);
    type(editor, "long sentence with wrapped words");
    const auto wrapped = grid(editor).parsed.table.rows[1][1];
    require(wrapped == "long sentence with wrapped words", "a wrapped cell retains all words");
    select(editor, {1,1,0}, {1,1,int(wrapped.size())});
    editor.copy();
    require(QApplication::clipboard()->text() == wrapped, "copied wrapped cell has no neighboring text or borders");
    editor.cut();
    require(grid(editor).parsed.table.rows[1][1].isEmpty(), "cut preserves an empty cell");
    editor.undo();
    require(grid(editor).parsed.table.rows[1][1] == wrapped, "undo restores cut table contents");
    editor.redo();
    require(grid(editor).parsed.table.rows[1][1].isEmpty(), "redo restores the edited grid");
    editor.paste();
    require(grid(editor).parsed.table.rows[1][1] == wrapped, "clipboard paste into cell is one replacement");

    place(editor, 0, 1, 0);
    editor.applyHeading(2);
    editor.changeRule(true);
    require(grid(editor).parsed.table.rows[0][1] == "red" && editor.model().headingLevel(editor.textCursor().blockNumber()) == 0,
            "title and rule commands preserve the table");
    select(editor, {0,1,0}, {0,1,3});
    editor.insertLiteral(QStringLiteral("— Title marker"));
    require(grid(editor).parsed.table.rows[0][1] == QStringLiteral("— Title marker"), "title markers in cells are ordinary words");

    settings.autoBlank = true;
    editor.setWritingSpacing(settings);
    place(editor, 0, 1, 14);
    key(editor, Qt::Key_Return);
    type(editor, "Next");
    require(grid(editor).parsed.table.rows[0][1].contains("\n\nNext"), "automatic blank line belongs to the cell");

    const auto source = editor.manuscriptText();
    editor.setShowManuscriptMarkup(true);
    require(editor.manuscriptText() == source, "showing Pretty Text preserves the literal grid");
    editor.setShowManuscriptMarkup(false);
    require(editor.manuscriptText() == source, "returning to writing preserves canonical bytes");
    auto pressText = [&](QChar letter) {
        QKeyEvent event(QEvent::KeyPress, letter.toUpper().unicode(), Qt::NoModifier, QString(letter));
        QApplication::sendEvent(&editor, &event);
        QApplication::processEvents();
    };
    editor.loadText(emptySource);
    place(editor, 0, 0, 0);
    for (auto ch : QStringLiteral("two ")) pressText(ch);
    editor.loadText(editor.manuscriptText());
    place(editor, 0, 0, 4);
    for (auto ch : QStringLiteral("words")) pressText(ch);
    require(grid(editor).parsed.table.rows[0][0] == "two words", "a saved space remains part of the word boundary after reopening");

    for (int mask : {int(PrettyText::Bold), int(PrettyText::Italic), int(PrettyText::Bold | PrettyText::Italic)}) {
        editor.loadText(emptySource);
        place(editor, 0, 0, 0);
        if (mask & PrettyText::Bold) editor.toggleEmphasis(PrettyText::Bold);
        if (mask & PrettyText::Italic) editor.toggleEmphasis(PrettyText::Italic);
        pressText(u'x');
        const auto marked = grid(editor).parsed.table.rows[0][0];
        require(PrettyText::analyze(marked, false).styles == QVector<quint8>{quint8(mask)}, "typed letter has exactly the selected styles");
        key(editor, Qt::Key_Backspace);
        require(grid(editor).parsed.table.rows[0][0].isEmpty(), "erasing the last styled character also erases its delimiters");
        editor.undo();
        require(grid(editor).parsed.table.rows[0][0] == marked, "undo restores the balanced styled text");
        editor.redo();
        require(grid(editor).parsed.table.rows[0][0].isEmpty(), "redo leaves a genuinely empty cell");
    }
    auto styled = blank;
    styled.rows[0] = {QStringLiteral("«abcdefghijklmno»"), QStringLiteral("‹okay›")};
    editor.loadText(QStringLiteral("Before\n") + styled.render().lines.join(u'\n'));
    const auto middle = grid(editor).parsed.table.rows[0][0];
    place(editor, 0, 0, 14);
    require(editor.emphasisState(PrettyText::Bold).checkState(PrettyText::Bold) == Qt::Checked,
            "toolbar reads the whole styled cell across a physical wrap");
    select(editor, {0,0,2}, {0,1,3});
    key(editor, Qt::Key_Backspace);
    require(grid(editor).parsed.table.rows[0] == QStringList{QStringLiteral("«a»"), QStringLiteral("‹ay›")},
            "a selection across two styled cells preserves both surviving styles and their borders");
    editor.undo();
    require(grid(editor).parsed.table.rows[0][0] == middle, "undo restores the cross-cell selection edit");
    editor.loadText(emptySource);
    place(editor, 0, 0, 0);
    type(editor, "ab");
    type(editor, " ");
    type(editor, "cd");
    require(grid(editor).parsed.table.rows[0][0] == "ab cd", "typing a space among cell padding retains the word separator");
    editor.undo();
    at(editor, 0, 0, 3);
    require(grid(editor).parsed.table.rows[0][0] == "ab ", "undo preserves the unfinished word separator");
    editor.undo();
    at(editor, 0, 0, 2);
    editor.redo();
    at(editor, 0, 0, 3);
    type(editor, "cd");
    require(grid(editor).parsed.table.rows[0][0] == "ab cd", "typing after undo and redo keeps the separator");
    place(editor, 0, 0, 1);
    key(editor, Qt::Key_Backspace);
    require(grid(editor).parsed.table.rows[0][0] == "b cd", "Backspace edits only the chosen cell");
    key(editor, Qt::Key_Backspace);
    require(grid(editor).parsed.table.rows[0][0] == "b cd", "Backspace at the start protects the border");
    const auto initial = grid(editor);
    const auto start = editor.document()->findBlockByNumber(initial.firstBlock);
    const auto bottom = editor.document()->findBlockByNumber(initial.firstBlock + initial.parsed.layout.lines.size() - 1);
    QTextCursor whole(start);
    whole.setPosition(bottom.position() + bottom.length() - 1, QTextCursor::KeepAnchor);
    editor.setTextCursor(whole);
    editor.copy();
    const auto copiedGrid = initial.parsed.layout.lines.join(u'\n');
    require(QApplication::clipboard()->text() == copiedGrid, "copying the whole grid preserves its literal Pretty Text");
    editor.loadText(QStringLiteral("Before\n\nAfter"));
    editor.setTextCursor(QTextCursor(editor.document()->findBlockByNumber(1)));
    editor.paste();
    require(grid(editor).parsed.layout.lines.join(u'\n') == copiedGrid, "pasting the whole grid preserves alignment and contents");
    editor.loadText({});
    QApplication::clipboard()->setText(QStringLiteral("Before    here\n") + copiedGrid + QStringLiteral("\nAfter    here"));
    editor.paste();
    require(editor.manuscriptText() == QStringLiteral("Before here\n") + copiedGrid + QStringLiteral("\nAfter here"),
            "pasting a manuscript excerpt normalizes prose but preserves table padding");
    const auto protectedSource = editor.manuscriptText();
    editor.setTextCursor(QTextCursor(editor.document()->lastBlock()));
    key(editor, Qt::Key_Backspace);
    at(editor, 1, 1, 0);
    auto proseEnd = QTextCursor(editor.document()->firstBlock());
    proseEnd.movePosition(QTextCursor::EndOfBlock);
    editor.setTextCursor(proseEnd);
    key(editor, Qt::Key_Delete);
    at(editor, 0, 0, 0);
    require(editor.manuscriptText() == protectedSource, "deleting across a table edge keeps the outer border and prose intact");
    auto numbered = PrettyTable::Table::create(3, 2, 33, PrettyTable::Border::Fine).value();
    numbered.rows = {{"1. A", "1. Side"}, {"2. B", "2. Side"}, {"3. C", "3. Side"}};
    editor.loadText(QStringLiteral("Before\n\nAfter"));
    editor.writeTable(7, 7, numbered, {0, 0, 4});
    key(editor, Qt::Key_Return);
    type(editor, "New");
    const auto renumbered = grid(editor).parsed.table.rows;
    require(renumbered[0][0] == "1. A\n\n2. New" && renumbered[1][0] == "3. B" && renumbered[2][0] == "4. C",
            "inserting an item in a cell renumbers its followers through blank lines down that column");
    require(renumbered[1][1] == "2. Side" && renumbered[2][1] == "3. Side", "renumbering keeps adjacent column numbers unchanged");
    const auto visual = PrettyTable::Table::create(2, 2, 120, PrettyTable::Border::Mixed).value();
    editor.setViewFonts(QFont("DejaVu Serif", 14), editor.writingFont());
    editor.loadText(QStringLiteral("Before\n\nAfter"));
    editor.writeTable(7, 7, visual, {0,0,0});
    type(editor, QString(44, 'W'));
    place(editor, 1, 0, 0);
    type(editor, QString(44, 'i'));
    for (int width : {1000, 500, 300}) {
        editor.resize(width, 460);
        QApplication::processEvents();
        const auto image = editor.grab();
        require(!image.isNull(), "normal table is painted at each size");
        const auto laidOut = grid(editor);
        auto block = editor.document()->findBlockByNumber(laidOut.firstBlock);
        for (int line = 0; line < laidOut.parsed.layout.lines.size(); ++line, block = block.next()) {
            oneVisualLine(editor, block, "wide and narrow viewports display each physical table line once");
        }
        place(editor, 0, 1, 0);
        const auto wide = editor.cursorRect();
        place(editor, 1, 1, 0);
        const auto thin = editor.cursorRect();
        if (qAbs(wide.x() - thin.x()) > 6 || thin.x() > editor.viewport()->width()) {
            std::fprintf(stderr, "width=%d second column x=%d/%d viewport=%d\n", width, wide.x(), thin.x(), editor.viewport()->width());
            require(false, "proportional geometry keeps the second column aligned and on screen");
        }
    }
    // The scrollbar can narrow the viewport while the editor widget keeps the
    // same outer size. Hidden source characters must fit the new line width.
    editor.setViewFonts(QFont("Noto Serif", 14), editor.writingFont());
    editor.resize(644, 330);
    editor.setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto sample = PrettyTable::Table::create(3, 3, 59, PrettyTable::Border::Mixed).value();
    sample.rows = {{"Station", "Time", "Observation"}, {"North", "Midnight", "Lunar eclipse"},
                   {"South", "Before dawn", "Clouds over the observatory"}};
    editor.loadText(QStringLiteral("Before\n") + sample.render().lines.join(u'\n'));
    QApplication::processEvents();
    editor.grab();
    const auto outer = editor.size();
    const int originalViewport = editor.viewport()->width();
    editor.setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    QApplication::processEvents();
    QApplication::processEvents();
    editor.grab();
    require(editor.size() == outer && editor.viewport()->width() < originalViewport,
            "scrollbar narrows only the writing viewport");
    for (auto block = editor.document()->firstBlock().next(); block.isValid(); block = block.next())
        oneVisualLine(editor, block, "each physical table line, including its right border, fits the narrower viewport");
    std::puts("Table editing, caret movement, column lists, raw view and undo passed.");
}
