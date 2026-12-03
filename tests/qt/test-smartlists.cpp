#include "genericlist.h"
#include "manuscripteditor.h"
#include "prettytext.h"

#include <QApplication>
#include <QClipboard>
#include <QKeyEvent>
#include <QTemporaryDir>
#include <QFile>
#include <iostream>

namespace {
int failures = 0;
void equal(const QString &actual, const QString &expected, const char *description)
{
    if (actual == expected) return;
    std::cerr << description << "\n  expected: [" << expected.toStdString()
              << "]\n  received: [" << actual.toStdString() << "]\n";
    ++failures;
}
void key(ManuscriptEditor &editor, int code, const QString &text = {}, Qt::KeyboardModifiers modifiers = {})
{
    QKeyEvent press(QEvent::KeyPress, code, modifiers, text);
    QApplication::sendEvent(&editor, &press);
}
void type(ManuscriptEditor &editor, const QString &text)
{
    for (QChar ch : text) key(editor, ch.toUpper().unicode(), QString(ch));
}
void paste(ManuscriptEditor &editor, const QString &text)
{
    QGuiApplication::clipboard()->setText(text);
    editor.paste();
}
void caret(ManuscriptEditor &editor, int line, int column = -1)
{
    const auto block = editor.document()->findBlockByNumber(line);
    editor.jumpTo(block.position() + (column < 0 ? block.length() - 1 : column), false);
}
void select(ManuscriptEditor &e, int firstLine, int firstColumn, int lastLine, int lastColumn)
{
    e.selectRange(e.document()->findBlockByNumber(firstLine).position() + firstColumn,
                  e.document()->findBlockByNumber(lastLine).position() + lastColumn, false);
}
void fixture(ManuscriptEditor &e, const QString &source, int line, int column = -1)
{
    e.setShowManuscriptMarkup(false);
    e.setSmartLists(true, true);
    e.loadText(source);
    caret(e, line, column);
}
void roundTripUndo(ManuscriptEditor &e, const QString &before, const QString &after, const char *name)
{
    e.undo(); equal(e.manuscriptText(), before, name);
    e.redo(); equal(e.manuscriptText(), after, name);
}
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    ManuscriptEditor e;
    fixture(e, "A paragraph", 0, 1);
    key(e, Qt::Key_Return);
    equal(e.manuscriptText(), "A\n\n paragraph", "Generic Enter inserts two real line breaks");
    equal(QString::number(e.textCursor().blockNumber()), "2", "caret lands on the paragraph after the blank");
    roundTripUndo(e, "A paragraph", "A\n\n paragraph", "both line breaks share one undo");
    fixture(e, "— Title", 0);
    key(e, Qt::Key_Return);
    equal(e.manuscriptText(), "— Title\n\n", "Enter after a title also inserts two breaks");
    fixture(e, "1. A\n\n\n2. B\n\n3. C", 0);
    key(e, Qt::Key_Return);
    equal(e.suggestion(), "2. ", "default Enter offers a list continuation across the automatic blank");
    type(e, "New");
    equal(e.manuscriptText(), "1. A\n\n2. New\n\n\n3. B\n\n4. C", "renumbering skips any number of interposed blank lines");
    fixture(e, "First", 0);
    paste(e, " Second\nThird");
    equal(e.manuscriptText(), "First Second\nThird", "pasted line breaks remain literal");
    fixture(e, "One", 0);
    e.setShowManuscriptMarkup(true);
    key(e, Qt::Key_Return);
    equal(e.manuscriptText(), "One\n", "Pretty Text Enter writes one literal break");
    fixture(e, "Pieces // Crumb 1: Sea: Blue.", 0);
    key(e, Qt::Key_Return);
    equal(e.manuscriptText(), "Pieces // Crumb 1: Sea: Blue.\n", "Crumb mode Enter writes one break");
    auto single = e.writingSpacing();
    single.autoBlank = false;
    e.setWritingSpacing(single);
    fixture(e, "1. A\n\n\n2. B", 0);
    key(e, Qt::Key_Return);
    type(e, "New");
    equal(e.manuscriptText(), "1. A\n2. New\n\n\n3. B", "single Enter also renumbers through existing blank lines");

    TitleSpacing compact;
    compact.enabled.fill(false);
    e.setTitleSpacing(compact);
    e.setSmartPunctuation(false);
    e.resize(400, 240);
    e.show();
    e.setFocus();

    const QString body = "1. A\n2. B\n3. C\n4. D";
    fixture(e, body, 1);
    key(e, Qt::Key_Return);
    equal(e.suggestion(), "3. ", "middle Enter proposes a sibling");
    equal(e.manuscriptText(), "1. A\n2. B\n\n3. C\n4. D", "pending number stays outside manuscript");
    type(e, "New");
    equal(e.manuscriptText(), "1. A\n2. B\n3. New\n4. C\n5. D", "insertion renumbers established followers");
    select(e, 2, 0, 3, 0); key(e, Qt::Key_Delete);
    equal(e.manuscriptText(), body, "deleting an item closes its gap");
    roundTripUndo(e, "1. A\n2. B\n3. New\n4. C\n5. D", body, "deletion and recalculation share one undo");

    fixture(e, "1. A\n2. B\n3. C\n1. D\n2. E", 1, 3);
    key(e, Qt::Key_Return); type(e, "Inserted");
    equal(e.manuscriptText(), "1. A\n2. Inserted\n3. B\n4. C\n1. D\n2. E", "restart survives earlier insertion");
    select(e, 4, 0, 5, 0); key(e, Qt::Key_Delete);
    equal(e.manuscriptText(), "1. A\n2. Inserted\n3. B\n4. C\n1. E", "deleting second list start transfers its value");
    fixture(e, body, 0);
    select(e, 0, 0, 1, 0); key(e, Qt::Key_Delete);
    equal(e.manuscriptText(), "1. B\n2. C\n3. D", "deleting first item transfers start");
    fixture(e, body, 0, 3);
    key(e, Qt::Key_Return); type(e, "New");
    equal(e.manuscriptText(), "1. New\n1. A\n2. B\n3. C\n4. D", "inserting before start creates independent list");

    fixture(e, "1. A\n2. B\n3. C", 2);
    key(e, Qt::Key_Return); type(e, "1. Restart"); key(e, Qt::Key_Return); type(e, "Next");
    equal(e.manuscriptText(), "1. A\n2. B\n3. C\n1. Restart\n2. Next", "manually replacing proposal starts fresh");
    fixture(e, "1. A\n2. B\n3. C", 0); key(e, Qt::Key_Return); type(e, "1. Reset");
    equal(e.manuscriptText(), "1. A\n1. Reset\n2. B\n3. C", "typed restart updates established followers in middle");
    fixture(e, "1. A\n2. B\n3. C", 1);
    select(e, 1, 0, 1, 1); type(e, "8");
    equal(e.manuscriptText(), "1. A\n8. B\n9. C", "replacing digits preserves period and updates followers");
    fixture(e, "1. First half\n2. Last", 0, 8);
    key(e, Qt::Key_Return);
    equal(e.manuscriptText(), "1. First\n2. half\n3. Last", "splitting words into new sibling");
    caret(e, 0); key(e, Qt::Key_Delete);
    equal(e.manuscriptText(), "1. First half\n2. Last", "joining siblings strips second marker");
    fixture(e, "* Wind\n* Clock", 0);
    key(e, Qt::Key_Return); paste(e, "* Wind it.");
    equal(e.manuscriptText(), "* Wind\n* Wind it.\n* Clock", "pasted bullet appears once");
    fixture(e, "1. A\n2. B\n3. C", 0);
    key(e, Qt::Key_Return); paste(e, "* Separate family");
    equal(e.manuscriptText(), "1. A\n* Separate family\n2. B\n3. C", "foreign pasted family preserves starts across the boundary");
    fixture(e, body, 1); e.deleteCrumb();
    equal(e.manuscriptText(), "1. A\n2. C\n3. D", "delete paragraph command recalculates through normal editor action");
    fixture(e, "(*) First", 0);
    key(e, Qt::Key_Return); type(e, "(*) Next");
    equal(e.manuscriptText(), "(*) First\n(*) Next", "typing a proposed marker by hand keeps it once");
    fixture(e, "I write.\nHe reads.", 0);
    key(e, Qt::Key_Delete);
    equal(e.manuscriptText(), "I write.He reads.", "joining ordinary prose keeps the first word of the following line");
    fixture(e, "I First\nII Second\nIII Third", 0);
    select(e, 0, 0, 1, 0); key(e, Qt::Key_Delete);
    equal(e.manuscriptText(), "I Second\nII Third", "bare Roman sequence recovers its start from neighboring labels");
    fixture(e, "* A\n* B", 0);
    key(e, Qt::Key_Delete);
    equal(e.manuscriptText(), "* A B", "joining bullet items keeps one bullet");

    fixture(e, "1. A\n2. B\n3. C", 0);
    key(e, Qt::Key_Return); paste(e, "2. P\n3. Q\n9. New\n10. Entry");
    equal(e.manuscriptText(), "1. A\n2. P\n3. Q\n9. New\n10. Entry\n11. B\n12. C",
          "multi-item paste preserves intentional internal start");
    fixture(e, "1. A\n2. B\n3. C", 0);
    select(e, 1, 0, 2, 0); e.cut();
    equal(e.manuscriptText(), "1. A\n2. C", "cut recalculates source list");
    caret(e, 0); key(e, Qt::Key_Return); paste(e, "2. B");
    equal(e.manuscriptText(), "1. A\n2. B\n3. C", "inserting cut item recalculates destination");
    fixture(e, "1. A\n2. B\n3. C\n4. D\n5. E", 1);
    select(e, 1, 0, 3, 0); e.cut();
    equal(e.manuscriptText(), "1. A\n2. D\n3. E", "moving a two-item range closes both source gaps");
    caret(e, 2); key(e, Qt::Key_Return); e.paste();
    equal(e.manuscriptText(), "1. A\n2. D\n3. E\n4. B\n5. C", "cut continuations adopt destination numbering without an extra blank");
    fixture(e, "1.9. A\n1.10. B", 0);
    key(e, Qt::Key_Return); type(e, "New");
    equal(e.manuscriptText(), "1.9. A\n1.10. New\n1.11. B", "dotted carry through ten");
    fixture(e, "1. A\n1.1. A1\n1.2. A2\n2. B\n2.1. B1", 3, 3);
    key(e, Qt::Key_Return); type(e, "New");
    equal(e.manuscriptText(), "1. A\n1.1. A1\n1.2. A2\n2. New\n3. B\n3.1. B1", "body outline inherits parent changes");

    const QList<QPair<QString,QString>> markers = {
        {"* A", "* "}, {"- A", "- "}, {"(*) A", "(*) "}, {"9. A", "10. "}, {"(09) A", "(10) "},
        {"1.9. A", "1.10. "}, {"a) A", "b) "}, {"Z. A", "AA. "}, {"iii. A", "iv. "},
        {"IX) A", "X) "}, {"h. A\ni. B","j. "}, {"ZZ. A\nAAA. B", "AAB. "}, {"i. A\nii. B","iii. "}
    };
    for (const auto &example : markers) {
        fixture(e, example.first, int(example.first.count(u'\n')));
        key(e, Qt::Key_Return);
        equal(e.suggestion(), example.second, "continuation family and enclosure");
        key(e, Qt::Key_Backspace);
        equal(e.suggestion(), {}, "Backspace discards only the proposal");
        type(e, "plain");
        equal(e.manuscriptText(), example.first + "\nplain", "declined suggestion stays declined");
    }
    fixture(e, "I saw a fox", 0); key(e, Qt::Key_Return);
    equal(e.suggestion(), {}, "bare I in a sentence stays prose");
    fixture(e, "I saw a fox", 0); e.setSmartLists(false, false);
    key(e, Qt::Key_Return, {}, Qt::ControlModifier | Qt::ShiftModifier);
    equal(e.suggestion(), "II ", "manual continuation resolves ambiguous bare Roman with automation off");
    type(e, "Wait"); key(e, Qt::Key_Return); type(e, "Ordinary");
    equal(e.manuscriptText(), "I saw a fox\nII Wait\nOrdinary", "manual command only requests one item");
    fixture(e, "1. A\n2. B", 0); key(e, Qt::Key_Return); key(e, Qt::Key_Return);
    type(e, "ordinary");
    equal(e.manuscriptText(), "1. A\nordinary\n2. B", "Enter on empty proposal leaves ordinary paragraph");

    fixture(e, "– – – 3.1. Prior\n\nOther", 1);
    e.applyHeading(3);
    equal(e.suggestion(), "3.2. ", "blank heading gets provisional sibling label");
    equal(e.manuscriptText(), "– – – 3.1. Prior\n– – – \nOther", "empty title is real while its provisional number stays out of source");
    paste(e, "   ");
    equal(e.manuscriptText(), "– – – 3.1. Prior\n– – – \nOther", "pasting only spaces cannot commit the title number");
    type(e, "Next");
    equal(e.manuscriptText(), "– – – 3.1. Prior\n– – – 3.2. Next\nOther", "typed heading commits label");
    fixture(e, "– – – 3.1. Prior\n\nOther", 1);
    e.applyHeading(3); paste(e, "8.0. Other");
    equal(e.manuscriptText(), "– – – 3.1. Prior\n– – – 8.0. Other\nOther", "explicitly pasted heading number wins");
    fixture(e, "– – – 3.1. Prior\n\nOther", 1);
    e.applyHeading(3); type(e, "9. First");
    equal(e.manuscriptText(), "– – – 3.1. Prior\n– – – 9. First\nOther", "explicitly typed heading number wins");
    fixture(e, "– – 2. Clocks\nSprings\nBells", 1, 3);
    e.applyHeading(3); e.applyHeading(3);
    equal(e.manuscriptText(), "– – 2. Clocks\n– – – 2.1. Springs\nBells", "numbered parent seeds its first child once");
    caret(e, 2, 0); e.applyHeading(2);
    equal(e.manuscriptText(), "– – 2. Clocks\n– – – 2.1. Springs\n– – 3. Bells", "sibling skips deeper title");
    fixture(e, "– – 1. Doors\nInsert\n– – 2. Clocks\n– – – 2.1. New\n– – – – 2.1.1. Deep\n– – – 2.7. Reset\n– – – 9.4. Independent", 1);
    e.applyHeading(2);
    equal(e.manuscriptText(), "– – 1. Doors\n– – 2. Insert\n– – 3. Clocks\n– – – 3.1. New\n– – – – 3.1.1. Deep\n– – – 3.7. Reset\n– – – 9.4. Independent", "parent renumber propagates to descendants and deliberate final-component resets");
    fixture(e, "– – 1. Parent\n– – – 1.1. First\n– – 2. Gone\n– – – 2.1. Attach\n– – – 2.2. More", 2);
    select(e, 2, 0, 3, 0); key(e, Qt::Key_Delete);
    equal(e.manuscriptText(), "– – 1. Parent\n– – – 1.1. First\n– – – 1.2. Attach\n– – – 1.3. More", "deleting parent reattaches child sequence");
    fixture(e, "– – 1. A\n– – 2. B\n– – 3. C", 1);
    e.applyHeading(3);
    equal(e.manuscriptText(), "– – 1. A\n– – – 1.1. B\n– – 2. C", "demoting title closes original sequence");
    e.applyHeading(2);
    equal(e.manuscriptText(), "– – 1. A\n– – 2. B\n– – 3. C", "promoting title updates destination siblings");
    fixture(e, "━ 1. A\n— Untitled\nWords", 2);
    e.applyHeading(2);
    equal(e.manuscriptText(), "━ 1. A\n— Untitled\n– – Words", "unnumbered heading opens independent scope");
    fixture(e, "– – – 3.1. Prior\n", 1);
    e.applyHeading(3); key(e, Qt::Key_Escape); type(e, "No number");
    equal(e.manuscriptText(), "– – – 3.1. Prior\n– – – No number", "Escape dismisses the number and keeps the existing title");
    fixture(e, "– – – 3.1. Prior\n", 1);
    e.applyHeading(3); key(e, Qt::Key_Return); type(e, "Prose");
    equal(e.manuscriptText(), "– – – 3.1. Prior\n– – – \nProse", "Enter leaves the unnumbered empty title and opens regular prose");
    fixture(e, "– – 2. Parent\nLine\n", 1);
    e.setSmartLists(true,false); e.applyHeading(3); caret(e, 2); e.applyHeading(3); type(e, "Last");
    equal(e.manuscriptText(), "– – 2. Parent\n– – – Line\n– – – Last", "heading numbering disabled on text and empty paragraphs");

    fixture(e, body, 0); e.setShowManuscriptMarkup(true);
    select(e, 1, 0, 2, 0); key(e, Qt::Key_Delete); e.setShowManuscriptMarkup(false);
    equal(e.manuscriptText(), "1. A\n3. C\n4. D", "raw edits never trigger automatic renumbering");
    e.recalculateLists(true);
    equal(e.manuscriptText(), "1. A\n2. C\n3. D", "explicit document recalculation can use pre-raw membership");
    roundTripUndo(e, "1. A\n3. C\n4. D", "1. A\n2. C\n3. D", "explicit recalculation undoes in one step");
    fixture(e, "1. A\n2. B\n3. C\nInterlude.\n1. X\n2. Y\n3. Z", 0);
    e.setSmartLists(false,true);
    select(e, 1, 0, 2, 0); key(e, Qt::Key_Delete);
    select(e, 4, 0, 5, 0); key(e, Qt::Key_Delete);
    e.setSmartLists(true,true); caret(e, 0); e.recalculateLists(false);
    equal(e.manuscriptText(), "1. A\n2. C\nInterlude.\n1. X\n3. Z", "branch recalculation restricts itself to the active list");
    e.recalculateLists(true);
    equal(e.manuscriptText(), "1. A\n2. C\nInterlude.\n1. X\n2. Z", "whole document recalculation includes the other list");
    fixture(e, "– – 1. First\n– – 2. Second", 1);
    select(e, 1, 4, 1, 7); key(e, Qt::Key_Delete);
    equal(e.manuscriptText(), "– – 1. First\n– – Second", "removing just the heading number keeps its style and words");
    fixture(e, "1. A\n1. B\n2. C\n3. D", 3);
    QTemporaryDir tmp;
    QFile file(tmp.filePath("manuscript.txt"));
    if (!file.open(QIODevice::WriteOnly) || file.write(e.manuscriptText().toUtf8()) < 0) return 1;
    file.close();
    if (!file.open(QIODevice::ReadOnly)) return 1;
    e.loadText(QString::fromUtf8(file.readAll())); caret(e, 3);
    key(e, Qt::Key_Return); type(e, "Last");
    equal(e.manuscriptText(), "1. A\n1. B\n2. C\n3. D\n4. Last", "reopen recovers both list starts from plain text");

    e.undo(); equal(e.manuscriptText(), "1. A\n1. B\n2. C\n3. D", "undo appended item removes its structural edit and keeps both starts");
    fixture(e, "Paragraph here.\n1. Wording.\nOther paragraph.", 1, 5);
    if (!GenericList::beforeEdit(e.textCursor(), "x", true).lines.isEmpty()) {
        std::cerr << "Ordinary typing inside wording examined list membership\n"; ++failures;
    }
    const auto local = GenericList::beforeEdit(e.textCursor(), "\n", true);
    if (local.lines != QStringList{"1. Wording."}) {
        std::cerr << "Structural body-list edit visited unrelated prose\n"; ++failures;
    }
    fixture(e, "— 1. Part\n– – 1.1. A\n– – 1.2. B\n– – 9. New start\n— 2. Next", 2);
    const auto section = GenericList::beforeEdit(e.textCursor(), {}, true, 2);
    if (section.lines != QStringList{"– – 1.1. A","– – 1.2. B"}) {
        std::cerr << "Heading edit scanned an independent number or enclosing section\n"; ++failures;
    }
    fixture(e, "1. A", 0); key(e, Qt::Key_Return);
    const auto caretInWidget = e.viewport()->mapTo(&e, e.cursorRect().topLeft());
    if (e.inputMethodQuery(Qt::ImCursorRectangle).toRect().left() <= caretInWidget.x()) {
        std::cerr << "The suggestion leaves its input caret before the number\n"; ++failures;
    }
    return failures ? 1 : 0;
}
