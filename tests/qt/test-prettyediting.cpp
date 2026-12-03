#include "manuscripteditor.h"
#include "prettytext.h"
#include "wordselection.h"
#include "manuscripttext.h"

#include <QApplication>
#include <QClipboard>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QTextBlock>
#include <QTextLayout>
#include <iostream>

namespace {
int failures = 0;
void check(bool passes, const char* message)
{
    if (!passes) {
        ++failures;
        std::cerr << "FAIL " << message << '\n';
    }
}
void source(const ManuscriptEditor& editor, const QString& expected, const char* message)
{
    if (editor.manuscriptText() != expected) {
        check(false, message);
        std::cerr << "Expected [" << expected.toStdString() << "], got [" << editor.manuscriptText().toStdString() << "]\n";
    }
}
void key(ManuscriptEditor& editor, int code, const QString& text = {}, Qt::KeyboardModifiers modifiers = {})
{
    QKeyEvent event(QEvent::KeyPress, code, modifiers, text);
    QApplication::sendEvent(&editor, &event);
}
void ime(ManuscriptEditor& editor, const QString& text, int start = 0, int length = 0)
{
    QInputMethodEvent event;
    event.setCommitString(text, start, length);
    QApplication::sendEvent(&editor, &event);
}
void syntaxAndEmphasis(ManuscriptEditor& editor)
{
    const QString line = QStringLiteral("— «‹gate›» and ‹«tower»› with ‹{a note}›");
    editor.loadText(line);
    QApplication::processEvents();
    auto block = editor.document()->firstBlock();
    editor.cursorRect(QTextCursor(block));
    const auto row = block.layout()->lineForTextPosition(0);
    check(row.isValid() && qAbs(row.cursorToX(4) - row.cursorToX(0)) < 0.1,
        "prefix and nested emphasis use zero horizontal space");
    auto at = line.indexOf("gate");
    editor.selectRange(at + 1, at + 3, false);
    key(editor, Qt::Key_B, {}, Qt::ControlModifier);
    const auto restyled = PrettyText::analyze(editor.manuscriptText());
    check(restyled.words.startsWith("gate and") && restyled.styles.mid(0, 4) == QVector<quint8>({3, 2, 2, 3})
        && editor.manuscriptText().endsWith(" and ‹«tower»› with ‹{a note}›"),
        "remove partial bold, preserve independent nesting and footnote");
    check(editor.selectionText() == "at", "restyling preserves the selected visible letters");
    editor.undo();
    source(editor, line, "partial emphasis has one undo step");
    editor.loadText("«north» gate");
    editor.jumpTo(7, false);
    key(editor, Qt::Key_Backspace);
    source(editor, "«nort» gate", "backspace across closing delimiter removes one visible letter");
    editor.loadText("a «gate»");
    editor.jumpTo(2, false);
    key(editor, Qt::Key_Delete);
    source(editor, "a «ate»", "delete across opening delimiter removes one visible letter");
    editor.loadText("— «abcd»");
    editor.jumpTo(5, false);
    key(editor, Qt::Key_Return, "\n");
    source(editor, "— «ab»\n\n«cd»", "splitting formatted paragraphs balances each pair");
    editor.undo();
    source(editor, "— «abcd»", "undo restores the heading and emphasis exactly");
    editor.loadText("— Title");
    editor.jumpTo(2, false);
    key(editor, Qt::Key_Return, "\n");
    source(editor, "\n\n— Title", "splitting at the beginning preserves the heading on its text");
    editor.loadText("Plain\n— ‹North›\nSouth");
    editor.selectRange(0, int(editor.manuscriptText().size()), false);
    key(editor, Qt::Key_B, {}, Qt::ControlModifier);
    const auto lines = editor.manuscriptText().split(u'\n');
    check(lines.size() == 3 && PrettyText::heading(lines[1]) == 1, "multiline emphasis keeps heading syntax outside pairs");
    for (const auto& text : lines) {
        const auto p = PrettyText::analyze(text);
        check(!p.styles.isEmpty() && (p.styles.front() & PrettyText::Bold), "multiline selection styles each paragraph");
    }
    editor.loadText("Book // Crumb 1: Genre #1: body");
    editor.selectAll();
    key(editor, Qt::Key_B, {}, Qt::ControlModifier);
    source(editor, "Book // Crumb 1: Genre #1: «body»", "formatting a crumb preserves collection and genre fields");
    editor.loadText("‹{a note}›");
    editor.selectRange(2, 8, false);
    key(editor, Qt::Key_K, {}, Qt::ControlModifier);
    source(editor, "‹{a note}›", "italic command leaves literal inline-footnote contents readable");
}
void unicodeAndClipboard(ManuscriptEditor& editor)
{
    const QString cluster = QString::fromUtf8("👩‍🚀");
    editor.loadText("— «" + cluster + "á»!");
    editor.jumpTo(0, false);
    key(editor, Qt::Key_Right);
    check(editor.textCursor().position() == 3 + cluster.size(), "one arrow passes the entire Unicode grapheme");
    key(editor, Qt::Key_Right, {}, Qt::ShiftModifier);
    check(editor.selectionText() == QStringLiteral("á"), "shift-arrow selects the base and combining accent together");
    key(editor, Qt::Key_Backspace);
    source(editor, "— «" + cluster + "»!", "delete selection leaves neighboring grapheme intact");

    editor.loadText("— north—mid«word»—élève");
    auto wordAt = [&](int pos) {
        auto cursor = QTextCursor(editor.document());
        cursor.setPosition(pos);
        return ManuscriptText::selectedText(WordSelection::atCaret(cursor));
    };
    check(wordAt(13) == "midword" && wordAt(21) == "élève", "word tools follow visible spelling through emphasis and stop at em dashes");
    editor.loadText("Book // Crumb 1: Genre #1: mid«word»");
    check(wordAt(10) == "Crumb" && wordAt(33) == "midword", "word lookup preserves Crumb fields and joins the emphasized part of a word");

    const QString text("— ‹North›\nProse «gate»");
    editor.loadText(text);
    editor.selectAll();
    editor.copy();
    check(QApplication::clipboard()->text() == "North\nProse gate", "external clipboard contains only the visible writing");
    editor.loadText("");
    editor.paste();
    source(editor, "North\nProse gate", "the writing view pastes the visible text without introducing markup");
    editor.setShowManuscriptMarkup(true);
    editor.selectAll();
    editor.paste();
    source(editor, "North\nProse gate", "raw paste follows the ordinary text clipboard");
    editor.setShowManuscriptMarkup(false);
}
void reservedInput(ManuscriptEditor& editor)
{
    editor.loadText("Before\nSeveral words");
    const auto selected = editor.document()->lastBlock().position();
    editor.selectRange(selected, selected + 7, false);
    QString notice;
    editor.onPasteRefused = [&](const QString &message) { notice = message; };
    for (const QString &input : QStringList{"«", "»", "‹", "›", "«word»", "First\n— Title",
                                              "━ ", "– – heading", PrettyText::rule(), PrettyText::oldDivider() + "\n"}) {
        const auto text = input == PrettyText::rule() ? input + "\n" : input;
        ime(editor, text);
        editor.insertLiteral(text); // Insert Symbol and term insertion share this entry point.
        QApplication::clipboard()->setText(text);
        notice.clear();
        editor.paste();
        const auto purpose = input.contains(u'⸺') ? "divider" : input.contains(u'«') || input.contains(u'»') ? "bold text" :
                             input.contains(u'‹') || input.contains(u'›') ? "italic text" : "title";
        check(notice.contains(purpose) && notice.contains("View → Show pretty text") && !notice.contains("markup"),
              "a refused clipboard paste names its reason and gives a plain-language way to paste it");
        source(editor, "Before\nSeveral words", "a rejected edit preserves both text and selection");
        check(editor.textCursor().selectedText() == "Several", "reserved input preserves its replacement selection");
    }
    editor.loadText("Before");
    editor.jumpTo(6, false);
    ime(editor, " and—after");
    source(editor, "Before and—after", "an em dash inside prose remains available");
    editor.loadText("");
    key(editor, Qt::Key_unknown, QStringLiteral("—"));
    source(editor, "", "the symbol key cannot start a marker on an empty line");
    editor.insertLiteral("—Wait");
    source(editor, "—Wait", "a dash attached to a word is ordinary punctuation");
    editor.setShowManuscriptMarkup(true);
    editor.selectAll();
    editor.insertLiteral("━ Heading\n«bold» and ‹italic›");
    source(editor, "━ Heading\n«bold» and ‹italic›", "source editing accepts every reserved mark");
    notice.clear();
    QApplication::clipboard()->setText("‹literal›");
    editor.paste();
    check(notice.isEmpty() && editor.manuscriptText().contains("‹literal›"), "source paste accepts the symbols directly");
    editor.onPasteRefused = {};
    editor.setShowManuscriptMarkup(false);
}

void rawInput(ManuscriptEditor& editor)
{
    editor.loadText("");
    editor.setShowManuscriptMarkup(true);
    key(editor, Qt::Key_Tab, "\t");
    ime(editor, "1.  --... \"Hi\"   ");
    key(editor, Qt::Key_Return, "\r");
    const auto special = QString(QChar(0x2029)) + QChar(0xfdd0) + QChar(0xfdd1);
    ime(editor, special);
    key(editor, Qt::Key_X, "X");
    ime(editor, "Z", -1, 1);
    key(editor, Qt::Key_Return, "\r");
    key(editor, Qt::Key_Return, "\r");
    const auto expected = QString("\t1.  --... \"Hi\"   \n") + special + "Z\n\n";
    editor.setShowManuscriptMarkup(false);
    editor.setShowManuscriptMarkup(true);
    source(editor, expected, "literal keyboard input, input methods, whitespace, and terminal paragraphs survive toggling");
    QApplication::processEvents();
    QPoint point(15, editor.viewport()->height() - 3);
    QMouseEvent down(QEvent::MouseButtonPress, point, editor.viewport()->mapToGlobal(point),
        Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(editor.viewport(), &down);
    check(editor.virtualRows() == 0, "a raw-view mouse click below EOF never creates virtual rows");
    key(editor, Qt::Key_A, "a");
    source(editor, expected + "a", "typing after a click below the raw text adds no phantom lines");

    editor.loadText("– – – Harbor\n‹quiet›");
    editor.jumpTo(1, false);
    editor.setShowManuscriptMarkup(false);
    check(editor.textCursor().positionInBlock() == 6, "writing caret snaps after a folded title prefix");
    editor.setShowManuscriptMarkup(true);
    check(editor.textCursor().positionInBlock() == 1, "raw caret returns to its precise offset inside a folded prefix");
    editor.setShowManuscriptMarkup(false);
}
void rawForwardDelete(ManuscriptEditor& editor)
{
    const QString del(QChar(0x7f));
    editor.setShowManuscriptMarkup(true);
    for (const QString& payload : {del, QString()}) {
        editor.loadText("A«B\nEnd");
        editor.jumpTo(1, false);
        key(editor, Qt::Key_Delete, payload);
        source(editor, "AB\nEnd", "raw Delete removes the literal delimiter under the caret");
        check(editor.textCursor().position() == 1, "raw forward Delete keeps the caret in place");
        editor.undo();
        source(editor, "A«B\nEnd", "raw Delete is undoable");
        editor.redo();
        source(editor, "AB\nEnd", "raw Delete is redoable");
        editor.jumpTo(2, false);
        key(editor, Qt::Key_Delete, payload);
        source(editor, "ABEnd", "raw Delete joins paragraphs at a line ending");
        editor.selectRange(1, 4, false);
        key(editor, Qt::Key_Delete, payload);
        source(editor, "Ad", "raw Delete removes a selection");
        editor.jumpTo(2, false);
        key(editor, Qt::Key_Delete, payload);
        source(editor, "Ad", "raw Delete at end of file leaves text intact");
    }
    editor.loadText("xy");
    editor.jumpTo(0, false);
    key(editor, Qt::Key_Delete, del, Qt::KeypadModifier);
    source(editor, "y", "raw keypad Delete removes an ordinary letter");
    ime(editor, del);
    source(editor, del + "y", "raw input methods still accept explicitly committed literal text");
    editor.setShowManuscriptMarkup(false);
}
void deferredSpaces(ManuscriptEditor& editor)
{
    editor.loadText("west\nNext");
    editor.jumpTo(4, false);
    key(editor, Qt::Key_Space, " ");
    key(editor, Qt::Key_Space, " ");
    ime(editor, "quay");
    ime(editor, "  again  here");
    source(editor, "west  quay  again  here\nNext", "multiple edited spaces at paragraph end stay available during typing");
    editor.jumpTo(editor.document()->lastBlock().position(), false);
    source(editor, "west quay again here\nNext", "leaving normalizes only pending runs, including multicharacter IME input");
    editor.undo();
    source(editor, "west\nNext", "leaving the paragraph keeps normalization with the typing undo step");

    editor.loadText("westquay");
    editor.jumpTo(4, false);
    ime(editor, "  ");
    source(editor, "west  quay", "writer can make room between words");
    ime(editor, "new");
    source(editor, "west newquay", "working between nonspaces settles the edited run");

    editor.loadText("— Title\nraw  words");
    editor.jumpTo(7, false);
    ime(editor, "  end  ");
    key(editor, Qt::Key_Return, "\n");
    source(editor, "— Title end\n\n\nraw  words", "finishing a paragraph removes only its pending spaces and preserves neighboring source");
}

void rules(ManuscriptEditor& editor)
{
    const auto rule = PrettyText::rule();
    const auto paragraph = QStringLiteral("Several words wrap on this narrow editor. ").repeated(8).trimmed();
    editor.loadText(paragraph);
    editor.jumpTo(0, false);
    editor.changeRule(true);
    source(editor, rule + "\n" + paragraph, "rule goes before a wrapped paragraph on its first visual line");
    check(editor.onRule() && editor.textCursor().atBlockStart(), "new rule has one caret position");
    editor.changeRule(true);
    source(editor, rule + "\n" + rule + "\n" + paragraph, "consecutive rules remain distinct");
    key(editor, Qt::Key_Left);
    check(editor.textCursor().blockNumber() == 0 && editor.onRule(), "previous rule is a single reachable item");
    key(editor, Qt::Key_Delete);
    source(editor, rule + "\n" + paragraph, "normal Delete removes one complete rule");
    editor.undo();
    source(editor, rule + "\n" + rule + "\n" + paragraph, "removing a rule is one undo step");
    editor.loadText(rule);
    key(editor, Qt::Key_A, "a");
    source(editor, rule + "\na", "writing on a rule starts a new paragraph without damaging the rule");
}
}
int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    ManuscriptEditor editor;
    TitleSpacing compact;
    compact.enabled.fill(false);
    editor.setTitleSpacing(compact);
    editor.resize(340, 310);
    editor.show();
    editor.setFocus();
    QApplication::processEvents();
    syntaxAndEmphasis(editor);
    unicodeAndClipboard(editor);
    reservedInput(editor);
    rawInput(editor);
    rawForwardDelete(editor);
    deferredSpaces(editor);
    rules(editor);
    std::cout << failures << " Pretty Text editing failures\n";
    return failures ? 1 : 0;
}
