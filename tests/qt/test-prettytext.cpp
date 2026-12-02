#include <QFileInfo>
#include "documentformats.h"
#include "bookmarkfile.h"
#include "manuscriptoptions.h"
#include "preferences.h"
#include <QGroupBox>
#include <QSpinBox>
#include <QTabWidget>
#include <QDialog>
#include <QDialogButtonBox>
#include <QPushButton>
#include "documentstore.h"
#include "formatcompanion.h"
#include "genericlist.h"
#include "manuscripteditor.h"
#include "manuscripttext.h"
#include "prettytext.h"
#include "writingspacing.h"
#include <QApplication>
#include <QClipboard>
#include <QElapsedTimer>
#include <QFile>
#include <QKeyEvent>
#include <QTemporaryDir>
#include <QThread>
#include <iostream>
static int failures = 0;
static void check(bool ok, const char* name)
{
    if (!ok) {
        std::cerr << "FAIL " << name << '\n';
        ++failures;
    }
}
static void same(const QString& actual, const QString& expected, const char* name)
{
    if (actual != expected) {
        std::cerr << "Expected [" << expected.toStdString() << "], got [" << actual.toStdString() << "]\n";
        check(false, name);
    }
}
static void key(ManuscriptEditor& e, int code, const QString& txt = {}, Qt::KeyboardModifiers mods = {})
{
    QKeyEvent press(QEvent::KeyPress, code, mods, txt);
    QApplication::sendEvent(&e, &press);
}
static void type(ManuscriptEditor& e, const QString& txt)
{
    for (auto ch : txt)
        key(e, ch.toUpper().unicode(), QString(ch));
}
static void fixture(ManuscriptEditor& e, const QString& text, int line, int column)
{
    e.setShowManuscriptMarkup(false);
    e.loadText(text);
    const auto block = e.document()->findBlockByNumber(line);
    e.jumpTo(block.position() + column, false);
}
static void waitFor(DocumentStore& store)
{
    QElapsedTimer watch;
    watch.start();
    do {
        QApplication::processEvents();
        QThread::msleep(3);
    } while (store.isSaving() && watch.elapsed() < 10000);
    QApplication::processEvents();
}
int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QTemporaryDir tmp;
    qputenv("XDG_STATE_HOME", tmp.path().toUtf8());
    for (int level : { -1, 1, 2, 3, 4, 5 }) {
        check(PrettyText::heading(PrettyText::prefix(level) + "A.") == level, "six levels");
        const auto emptyTitle = PrettyText::analyze(PrettyText::prefix(level));
        check(emptyTitle.headingStyle == level && emptyTitle.words.isEmpty(), "empty prefix denotes each title level");
    }
    for (const auto& bad : QStringList { "– word", "– – – – – – word", " — Title", "━", "—", "– –", "– – – – – – ", "—  double" })
        check(!PrettyText::heading(bad), "invalid prefix");
    for (const auto& good : QStringList { "«‹two›»", "‹«two»›" }) {
        auto p = PrettyText::analyze(good);
        same(p.words, "two", "nested source");
        check(p.styles == QVector<quint8>(3, 3), "nested emphasis");
    }
    same(PrettyText::analyze(u"«a ‹b» c› and ‹{note}› plus ‹d›").words, "«a ‹b» c› and ‹{note}› plus d",
        "malformed and footnote");
    check(PrettyText::isRule(PrettyText::rule()) && !PrettyText::isRule(PrettyText::rule() + u'⸺'), "rule width");
    ManuscriptEditor e;
    check(PrettyText::rule().size() == 25, "one divider has 25 two-em dashes");
    const auto old = PrettyText::oldDivider();
    const QString oldDividers = old + "\nMixed " + old + "\n" + old + "\n" + old + u'⸺';
    QVector<int> starts;
    const auto upgraded = PrettyText::upgradeDividers(oldDividers, &starts);
    check(starts.size() == 2 && upgraded == PrettyText::rule() + "\nMixed " + old + "\n" + PrettyText::rule() + "\n" + old + u'⸺',
          "only complete 40-character divider lines migrate");
    check(PrettyText::upgradedPosition(starts, 39) == 25 && PrettyText::upgradedPosition(starts, int(oldDividers.size())) == upgraded.size(),
          "stored selections follow shortened dividers");
    e.resize(420, 240);
    e.show();
    e.setFocus();
    QApplication::processEvents();
    fixture(e, "P\nTitle\nEnd", 1, 3);
    e.applyHeading(-1);
    same(e.manuscriptText(), "P\n\n━ Title\n\nEnd", "title spacing");
    e.applyHeading(5);
    same(e.manuscriptText(), "P\n\n– – – – – Title\n\nEnd", "change existing title");
    e.undo();
    e.undo();
    same(e.manuscriptText(), "P\nTitle\nEnd", "title undo");
    fixture(e, "before\n\nafter", 1, 0);
    e.applyHeading(2);
    same(e.manuscriptText(), "before\n\n– – \n\nafter", "empty title and both real spacers exist immediately");
    check(e.textCursor().blockNumber() == 2 && e.textCursor().positionInBlock() == 4,
        "empty title caret starts beyond its hidden prefix");
    type(e, "Valley");
    same(e.manuscriptText(), "before\n\n– – Valley\n\nafter", "type in the styled line");
    e.undo();
    same(e.manuscriptText(), "before\n\n– – \n\nafter", "undoing wording keeps the empty title");
    e.undo();
    same(e.manuscriptText(), "before\n\nafter", "style and both inserted paragraphs undo together");
    e.redo();
    same(e.manuscriptText(), "before\n\n– – \n\nafter", "redo restores the empty title and spacers");
    for (int mask = 0; mask < 4; ++mask) {
        TitleSpacing spacing;
        const bool before = mask & 1, after = mask & 2;
        spacing.enabled[TitleSpacing::BlankBefore] = before;
        spacing.enabled[TitleSpacing::BlankAfter] = after;
        e.setTitleSpacing(spacing);
        fixture(e, "\n\n", 1, 0);
        e.applyHeading(1);
        const auto prefixBlank = QString(1 + int(before), u'\n');
        const auto suffixBlank = QString(1 + int(after), u'\n');
        same(e.manuscriptText(), prefixBlank + "— " + suffixBlank, "fresh enabled spacers beside existing blanks");
        e.undo();
        check(e.textCursor().blockNumber() == 1 && e.textCursor().positionInBlock() == 0,
            "undo returns the caret to the original paragraph");
        e.redo();
        check(e.textCursor().blockNumber() == 1 + before && e.textCursor().positionInBlock() == 2,
            "redo puts the caret after the restored title prefix with every spacing choice");
        type(e, "Z");
        same(e.manuscriptText(), prefixBlank + "— Z" + suffixBlank, "typing after redo edits the restored title");
        e.undo();
        e.applyHeading(-1);
        e.applyHeading(-1);
        same(e.manuscriptText(), prefixBlank + "━ " + suffixBlank, "repeated or different title leaves spacers intact");
        e.applyHeading(0);
        same(e.manuscriptText(), prefixBlank + suffixBlank, "regular style retains every real neighboring line");
        e.applyHeading(5);
        same(e.manuscriptText(), prefixBlank + QString(int(before), u'\n') + "– – – – – "
            + QString(int(after), u'\n') + suffixBlank, "restyling from regular inserts fresh lines again");

        fixture(e, "━ Title\nPopulated", 0, 7);
        key(e, Qt::Key_Return, "\n");
        const auto expected = after ? QStringLiteral("━ Title\nPopulated") : QStringLiteral("━ Title\n\nPopulated");
        same(e.manuscriptText(), expected, "Enter navigates onto the real lower spacing line only when enabled");
        check(e.textCursor().blockNumber() == 1 && e.textCursor().positionInBlock() == 0,
            "Enter lands at the start of the intended paragraph");
        type(e, "X");
        same(e.manuscriptText(), after ? QStringLiteral("━ Title\nXPopulated") : QStringLiteral("━ Title\nX\nPopulated"),
            "typing after Enter edits the intended physical paragraph");
    }
    e.setTitleSpacing({});
    for (const auto& following : QStringList { "— Next", PrettyText::rule() }) {
        fixture(e, "━ \n" + following, 0, 2);
        key(e, Qt::Key_Return, "\n");
        same(e.manuscriptText(), "━ \n\n" + following, "Enter creates prose between empty title and a structural neighbor");
        check(e.textCursor().blockNumber() == 1 && e.textCursor().atBlockStart(), "new prose receives the caret");
    }
    fixture(e, "━ X", 0, 3);
    key(e, Qt::Key_Backspace);
    same(e.manuscriptText(), "━ ", "erasing the last letter keeps the title");
    key(e, Qt::Key_Space, " ");
    type(e, "Again");
    same(e.manuscriptText(), "━ Again", "typing into an emptied heading preserves its prefix");
    fixture(e, "— «Last»\nNeighbor", 0, 7);
    key(e, Qt::Key_Return, "\n");
    same(e.manuscriptText(), "— «Last»\nNeighbor", "Enter after the last visible letter skips the hidden closing guillemet");
    check(e.textCursor().blockNumber() == 1, "Enter from emphasized title reaches its lower paragraph");
    fixture(e, "– – \nText\n━ ", 0, 4);
    e.selectAll();
    e.copy();
    fixture(e, "", 0, 0);
    e.paste();
    same(e.manuscriptText(), "\nText\n", "writing-view paste inserts the visible paragraphs from a formatted copy");
    fixture(e, "Last", 0, 4);
    key(e, Qt::Key_Down);
    key(e, Qt::Key_Down);
    e.applyHeading(3);
    same(e.manuscriptText(), "Last\n\n\n– – – \n", "styling a virtual writing row materializes the intended paragraph");
    e.undo();
    same(e.manuscriptText(), "Last", "virtual rows, empty title and spacing undo as one action");
    check(e.virtualRows() == 2, "undo returns to the virtual writing row where the style was selected");
    e.redo();
    e.setShowManuscriptMarkup(true);
    e.undo();
    check(e.manuscriptText() == "Last" && e.virtualRows() == 0,
        "undoing that formatting action from raw view stays in the physical document");
    fixture(e, "Nora Vale", 0, 0);
    e.selectRange(0, 4, false);
    e.toggleEmphasis(1);
    same(e.manuscriptText(), "«Nora» Vale", "bold selection");
    same(e.selectionText(), "Nora", "visible selection");
    e.toggleEmphasis(2);
    check(PrettyText::analyze(e.manuscriptText()).styles[0] == 3, "add nested italic");
    e.undo();
    e.undo();
    same(e.manuscriptText(), "Nora Vale", "undo emphasis");
    fixture(e, "gate", 0, 4);
    e.toggleEmphasis(1);
    type(e, "keeper");
    same(e.manuscriptText(), "gate«keeper»", "typed emphasis");
    fixture(e, "", 0, 0);
    e.changeRule(true);
    e.changeRule(true);
    same(e.manuscriptText(), PrettyText::rule() + u'\n' + PrettyText::rule(), "consecutive rules");
    e.changeRule(false);
    same(e.manuscriptText(), PrettyText::rule(), "remove one rule");
    fixture(e, "1. Apples\n2. Bees\n3. Clocks\n1. Other", 0, 9);
    key(e, Qt::Key_Return, "\n");
    type(e, "Add");
    same(
        e.manuscriptText(), "1. Apples\n2. Add\n3. Bees\n4. Clocks\n1. Other", "body middle insertion and restart");
    fixture(e, "1. One\n2. Two\n3. Three\n4. Four", 1, 0);
    e.selectRange(7, 14, false);
    key(e, Qt::Key_Delete);
    same(e.manuscriptText(), "1. One\n2. Three\n3. Four", "body deletion");
    fixture(e, "1. One\n2. Two", 0, 0);
    key(e, Qt::Key_Return, "\n");
    type(e, "Extra");
    same(e.manuscriptText(), "1. Extra\n1. One\n2. Two", "insert before first");
    fixture(e, "– – 2. Clocks\nSprings\nBells", 1, 3);
    e.applyHeading(3);
    check(e.manuscriptText().contains("– – – 2.1. Springs"), "child number");
    e.jumpTo(e.document()->lastBlock().position() + 2, false);
    e.applyHeading(2);
    check(e.manuscriptText().contains("– – 3. Bells"), "next parent");
    fixture(e, "north—south", 0, 11);
    key(e, Qt::Key_Backspace, {}, Qt::ControlModifier);
    same(e.manuscriptText(), "north—", "delete word by dash");
    key(e, Qt::Key_Backspace, {}, Qt::ControlModifier);
    same(e.manuscriptText(), "north", "delete adjacent dash");
    fixture(e, "", 0, 0);
    e.setShowManuscriptMarkup(true);
    e.insertLiteral("a\t  --...  \n— Title\n1. End  \n\n");
    auto raw = e.manuscriptText();
    e.setShowManuscriptMarkup(false);
    e.setShowManuscriptMarkup(true);
    same(e.manuscriptText(), raw, "raw view roundtrip");
    const auto name = tmp.filePath("Harbor.txt");
    DocumentStore store;
    store.setSnapshotProvider([&] { return e.manuscriptText(); });
    store.captureFormat = [] { return DocumentStore::FormatState { WritingSpacing().encode(), {}, false }; };
    store.markEdited();
    store.saveAs(name, false);
    waitFor(store);
    QFile file(name);
    check(file.open(QIODevice::ReadOnly), "native save");
    same(QString::fromUtf8(file.readAll()), raw, "raw bytes and final blanks");
    check(QFileInfo::exists(name + ".fmt"), "companion on first save");
    QVector<int> map;
    same(FormatCompanion::convert("Main\n=\n\nChapter\n-\n«quiet»", false, &map), "━ Main\n\n– – Chapter\n‹quiet›",
        "legacy native");
    check(map == QVector<int>({ 1, 1, 2, 3, 3, 4 }), "legacy bookmarks");
    same(DocumentFormats::importText("Ferry\n-----\nThe boat\nwas late.\n\nHome.", true),
        "— Ferry\nThe boat was late.\n\nHome.", "fixed columns and underlined heading");
    e.setShowManuscriptMarkup(false);
    e.loadText("━ A\n«bold» ‹italic›\n" + PrettyText::rule());
    auto doc = DocumentFormats::formattedDocument(&e);
    check(doc->toHtml().contains("<hr") && doc->toPlainText().contains("bold italic"), "formatted export");
    check(QFileInfo::exists(":/help/Pretty-Text-Format.txt"), "offline reference");
    const QString manuscript = "━ Book\n— Part\n– – – – – Detail\nA «‹strong line›» and ‹word›.\n"
        + PrettyText::rule() + "\n" + PrettyText::rule();
    e.loadText(manuscript);
    for (const auto kind :
        { DocumentFormats::Format::Docx, DocumentFormats::Format::Odt, DocumentFormats::Format::Html }) {
        const auto target = tmp.filePath("export" + QString::number(int(kind)));
        QString failure;
        check(DocumentFormats::exportFile(target, kind, {}, &e, &failure), "rich export");
        same(DocumentFormats::importFile(target, kind, {}, &failure), manuscript,
            "rich round trip of title, emphasis, rules");
    }
    auto put = [](const QString& path, const QByteArray& bytes) {
        QFile f(path);
        return f.open(QIODevice::WriteOnly) && f.write(bytes) == bytes.size();
    };
    auto read = [](const QString& path) {
        QFile f(path);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    };
    QString error;
    const QString legacy = tmp.filePath("Legacy.txt");
    QByteArray oldMarks = R"({"version":1,"bookmarks":[{"category":"Scenes","name":"arrival","line":2}]})";
    check(put(legacy, "Harbor\n=\nWords") && put(legacy + ".bookmarks", oldMarks), "prepare legacy pair");
    const QVector<int> legacyLines{1,1,2};
    e.loadText("━ Harbor\nWords");
    BookmarkFile bookmarks(e.document());
    check(bookmarks.openManuscript(legacy, &error, &legacyLines) && bookmarks.entries().first().line == 1
            && read(legacy + ".bookmarks") == oldMarks,
        "opening displays the remapped bookmark without writing it");
    bookmarks.captureForSave();
    QVector<FormatCompanion::Sidecar> captured;
    bookmarks.appendSnapshot(captured);
    check(FormatCompanion::stage(
              legacy, e.manuscriptText().toUtf8(), WritingSpacing().encode(),
              captured, false, &error),
        "prepare recovery transaction");
    check(put(legacy, e.manuscriptText().toUtf8()) && FormatCompanion::recover(legacy, &error),
        "recover interrupted conversion");
    check(!FormatCompanion::isLegacy(legacy) && read(legacy + ".bookmarks") == captured.first().value
            && !QFileInfo::exists(legacy + ".fmt-pending"),
        "complete single-format set after interruption");
    check(FormatCompanion::recover(legacy, &error), "recovery is idempotent");
    WritingSpacing different;
    different.titles.height = { 13, 4, 19, 8 };
    different.titles.enabled = { false, true, true, false };
    check(WritingSpacing::decode(different.encode()) == std::optional<WritingSpacing>(different),
        "eight settings round trip");
    check(put(legacy + ".fmt", "invalid value") && !FormatCompanion::isLegacy(legacy),
        "malformed fmt identifies current format");
    DocumentStore settingsStore;
    ManuscriptOptions options(&e, &settingsStore, &e);
    QString current;
    check(settingsStore.open(legacy, false, &current, &error), "open spacing fixture");
    check(!options.resetForPath(legacy, &error) && e.titleSpacing() == TitleSpacing()
            && read(legacy + ".fmt") == "invalid value",
        "damaged spacing falls back to General and retains file");
    check(put(legacy + ".fmt", different.encode()) && options.resetForPath(legacy, &error), "load file settings");
    Preferences pref(tmp.filePath("prefs.ini"));
    pref.show(&e, &options);
    auto *dialog = e.findChild<QDialog *>("preferencesDialog");
    auto *tabs = dialog->findChild<QTabWidget *>();
    tabs->setCurrentIndex(2);
    const auto groups = tabs->currentWidget()->findChildren<QGroupBox *>();
    check(groups.size() == 2 && groups.last()->isChecked()
            && tabs->currentWidget()->findChildren<QSpinBox *>().size() == 8,
        "two complete spacing groups");
    groups.last()->setChecked(false);
    dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
    check(WritingSpacing::decode(read(legacy + ".fmt")) == std::optional<WritingSpacing>(WritingSpacing()),
        "clearing Current manuscript copies General");
    check(
        pref.saveDelay() == 300 && pref.enabled("live-save") && !pref.enabled("copy-deleted"), "writing defaults");
    for (int seconds : { 3600, 7200, 2147483647 }) {
        pref.settings().setValue("editor/save-delay", seconds);
        check(pref.saveDelay() == seconds, "long save intervals persist");
        settingsStore.configureLiveSave(true, seconds);
    }
    fixture(e, "1. One\n2. Two\n3. Three", 0, 6);
    key(e, Qt::Key_Delete);
    same(e.manuscriptText(), "1. One Two\n2. Three", "join two body items and recalculate the following item");
    e.undo();
    same(e.manuscriptText(), "1. One\n2. Two\n3. Three", "joined list undoes in one operation");
    fixture(e, "1. One\n2. Two\n3. Three", 2, 8);
    key(e,Qt::Key_Return); type(e,"1. New list"); key(e,Qt::Key_Return); type(e,"Continue");
    same(e.manuscriptText(),"1. One\n2. Two\n3. Three\n1. New list\n2. Continue","typed restart establishes an independent sequence");
    TitleSpacing compact;
    compact.enabled = {false,false,false,false};
    e.setTitleSpacing(compact);
    fixture(e,"– – 1. Doors\nInserted\n– – 2. Clocks\n– – – 2.1. Springs\n– – – 9.4. Independent",1,3);
    e.applyHeading(2);
    same(e.manuscriptText(),"– – 1. Doors\n– – 2. Inserted\n– – 3. Clocks\n– – – 3.1. Springs\n– – – 9.4. Independent","parent insertion recalculates inherited child labels");
    e.setSmartLists(false,false);
    fixture(e,"1. One\n2. Two",0,6);key(e,Qt::Key_Return);type(e,"Ordinary");
    same(e.manuscriptText(),"1. One\nOrdinary\n2. Two","automation off preserves neighbors");
    e.setSmartLists(true,false);
    fixture(e,"– – 2. Doors\nSprings",1,3);e.applyHeading(3);
    same(e.manuscriptText(),"– – 2. Doors\n– – – Springs","style without automatic heading numbers");
    QFile reference(":/help/Pretty-Text-Format.txt");
    check(reference.open(QIODevice::ReadOnly) && reference.readAll() == read("docs/Pretty-Text-Format.txt"),
        "reference bytes match repository");
    std::cout << failures << " failures\n";
    return failures ? 1 : 0;
}
