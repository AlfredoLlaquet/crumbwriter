#include "qt/documentstore.h"
#include "qt/editorcolors.h"
#include "qt/formatcompanion.h"
#include "qt/manuscripteditor.h"
#include "qt/manuscriptoptions.h"
#include "qt/mainwindow.h"
#include "qt/preferences.h"
#include "qt/prettytext.h"
#include <QAction>
#include <QJsonArray>

#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QGroupBox>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QLockFile>
#include <QPushButton>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QThread>
#include <QTabWidget>
#include <cstdio>
#include <cstdlib>

namespace {
void require(bool ok, const char* message, int line)
{
    if (!ok) {
        std::fprintf(stderr, "Title spacing test line %d: %s\n", line, message);
        std::exit(1);
    }
}
#define CHECK(condition) require(bool(condition), #condition, __LINE__)

void put(const QString& path, const QByteArray& data)
{
    QFile file(path);
    CHECK(file.open(QIODevice::WriteOnly) && file.write(data) == data.size());
}

QByteArray read(const QString& path)
{
    QFile file(path);
    CHECK(file.open(QIODevice::ReadOnly));
    return file.readAll();
}

void waitFor(DocumentStore& store)
{
    QElapsedTimer time;
    time.start();
    while (store.isSaving() && time.elapsed() < 10000) {
        QApplication::processEvents();
        QThread::msleep(2);
    }
    CHECK(!store.isSaving());
}

void testAppearance(ManuscriptEditor& editor)
{
    editor.loadText("━ First\nProse\n— Last");
    editor.setTitleSpacing({});
    auto caretTop = [&](int line) {
        QApplication::processEvents();
        QTextCursor cursor(editor.document()->findBlockByNumber(line));
        return editor.cursorRect(cursor).top();
    };
    const int initialTop = caretTop(0);
    const int initialBody = caretTop(1);
    const int initialLast = caretTop(2);
    TitleSpacing margins;
    margins.enabled[TitleSpacing::MarginBefore] = true;
    margins.height[TitleSpacing::MarginBefore] = 18;
    margins.enabled[TitleSpacing::MarginAfter] = true;
    margins.height[TitleSpacing::MarginAfter] = 12;
    const auto px = [&](int points) { return points * editor.logicalDpiY() / 72.; };
    editor.setTitleSpacing(margins);
    CHECK(qAbs(caretTop(0) - initialTop - px(18)) < 2);
    CHECK(qAbs(caretTop(1) - initialBody - px(30)) < 2);
    CHECK(qAbs(caretTop(2) - initialLast - px(48)) < 3);
    CHECK(editor.manuscriptText() == QStringLiteral("━ First\nProse\n— Last"));
    editor.setShowManuscriptMarkup(true);
    CHECK(caretTop(0) < px(18));
    editor.setShowManuscriptMarkup(false);
    editor.setTitleSpacing({});
    editor.loadText("First");
    editor.applyHeading(-1);
    CHECK(editor.manuscriptText() == QStringLiteral("\n━ First\n"));
    editor.undo();
    CHECK(editor.manuscriptText() == QStringLiteral("First"));
    editor.redo();
    CHECK(editor.manuscriptText() == QStringLiteral("\n━ First\n"));
    auto before = editor.document()->firstBlock();
    auto after = editor.document()->lastBlock();
    CHECK(editor.titleSpacingSide(before) == TitleSpacing::BlankBefore);
    CHECK(editor.titleSpacingSide(after) == TitleSpacing::BlankAfter);
    editor.jumpTo(after.position(), false);
    QKeyEvent key(QEvent::KeyPress, Qt::Key_X, Qt::NoModifier, "x");
    QApplication::sendEvent(&editor, &key);
    CHECK(editor.manuscriptText() == QStringLiteral("\n━ First\nx"));
    CHECK(editor.titleSpacingSide(after) == TitleSpacing::BlankAfter);
    editor.setShowManuscriptMarkup(true);
    const int rawFirst = caretTop(0), rawSecond = caretTop(1), rawThird = caretTop(2);
    CHECK(qAbs((rawSecond - rawFirst) - (rawThird - rawSecond)) <= 1);
    editor.setShowManuscriptMarkup(false);
}

void testNativeRows(ManuscriptEditor& editor)
{
    const auto originalFont = editor.writingFont();
    const auto originalPaper = editor.palette();
    auto paper = originalPaper;
    paper.setColor(QPalette::Base, Qt::white);
    paper.setColor(QPalette::Text, Qt::black);
    editor.setPaperPalette(paper);
    const int flash = QApplication::cursorFlashTime();
    QApplication::setCursorFlashTime(0);
    // A window manager may leave a newly shown editor inactive. Qt paints
    // its caret only after the native window reports keyboard focus.
    editor.activateWindow();
    editor.setFocus();
    QElapsedTimer focus;
    focus.start();
    while (!editor.hasFocus() && focus.elapsed() < 5000) {
        QApplication::processEvents();
        QThread::msleep(2);
    }
    CHECK(editor.hasFocus());
    const auto raw = QFont(QStringLiteral("Monospace"), 13);
    TitleSpacing spacing;
    spacing.height[TitleSpacing::BlankBefore] = 10;
    spacing.height[TitleSpacing::BlankAfter] = 4;
    editor.setTitleSpacing(spacing);
    auto block = [&](int n) { return editor.document()->findBlockByNumber(n); };
    auto height = [&](int n, int column = 0) {
        QTextCursor cursor(block(n));
        cursor.setPosition(cursor.position() + column);
        const auto caret = editor.cursorRect(cursor);
        CHECK(block(n).layout()->lineForTextPosition(column).height() == caret.height());
        CHECK(editor.cursorForPosition(caret.center()).block() == block(n));
        return caret.height();
    };
    const QString empty = QStringLiteral("\n━ \n\nOrdinary");
    const QString filled = QStringLiteral("M\n━ M\nM\nOrdinary");
    QFont pixelFont(QStringLiteral("Sans Serif"));
    pixelFont.setPixelSize(21);
    for (const auto& font : {QFont(QStringLiteral("Serif"), 14),
                             QFont(QStringLiteral("Sans Serif"), 19), pixelFont}) {
        editor.setViewFonts(font, raw);
        editor.loadText(empty);
        QApplication::processEvents();
        const std::array<int, 4> blank = {height(0), height(1, 2), height(2), height(3)};
        CHECK(blank[1] > blank[3] && blank[3] > blank[0] && blank[0] > blank[2]);
        const auto titleLine = block(1).layout()->lineAt(0);
        CHECK(qAbs(titleLine.cursorToX(2) - titleLine.x()) <= 1);
        for (int n : {0, 1, 2}) {
            editor.jumpTo(block(n).position() + (n == 1 ? 2 : 0), false);
            QApplication::processEvents();
            const auto caret = editor.cursorRect();
            const QImage frame = editor.viewport()->grab().toImage();
            const auto scale = frame.devicePixelRatio();
            int top = frame.height(), bottom = -1;
            for (int y = qFloor((caret.top() - 2) * scale); y < qCeil((caret.bottom() + 3) * scale); ++y) {
                for (int x = qFloor(caret.left() * scale); x < qCeil((caret.right() + 1) * scale); ++x) {
                    if (qGray(frame.pixel(x, y)) < 100) {
                        top = qMin(top, y);
                        bottom = qMax(bottom, y);
                    }
                }
            }
            CHECK(qAbs(top - caret.top() * scale) <= scale);
            CHECK(qAbs(bottom + 1 - (caret.bottom() + 1) * scale) <= 2 * scale);
            QInputMethodEvent draft(QStringLiteral("M"), {});
            QApplication::sendEvent(&editor, &draft);
            CHECK(qAbs(editor.cursorRect().height() - blank[n]) <= 1);
            CHECK(editor.manuscriptText() == empty);
            QInputMethodEvent cancel;
            QApplication::sendEvent(&editor, &cancel);
            CHECK(height(n, n == 1 ? 2 : 0) == blank[n]);
        }
        editor.loadText(filled);
        QApplication::processEvents();
        for (int n = 0; n < 4; ++n)
            CHECK(qAbs(height(n, n == 1 ? 3 : 1) - blank[n]) <= 1);

        editor.jumpTo(block(2).position() + 1, false);
        QKeyEvent key(QEvent::KeyPress, Qt::Key_X, Qt::NoModifier, "x");
        QApplication::sendEvent(&editor, &key);
        editor.undo();
        CHECK(editor.manuscriptText() == filled && editor.document()->isRedoAvailable());
        editor.setShowManuscriptMarkup(true);
        QApplication::processEvents();
        // A native fallback font can have different metrics for the literal ━ glyph.
        // Match a plain text editor displaying exactly the same raw characters.
        QPlainTextEdit plain;
        plain.setFont(raw);
        plain.resize(editor.size());
        plain.setPlainText(filled);
        for (int n = 0; n < 4; ++n) {
            const QTextCursor reference(plain.document()->findBlockByNumber(n));
            CHECK(height(n) == plain.cursorRect(reference).height());
        }
        editor.setShowManuscriptMarkup(false);
        editor.redo();
        CHECK(editor.manuscriptText().contains(QStringLiteral("\nMx\n")));
        CHECK(qAbs(height(2, 1) - blank[2]) <= 1);
        editor.jumpTo(block(1).position() + 2, false);
        editor.applyHeading(0);
        CHECK(height(0) == height(3) && height(2) == height(3));
        editor.undo();
        CHECK(qAbs(height(0) - blank[0]) <= 1 && qAbs(height(2) - blank[2]) <= 1);
    }
    editor.setViewFonts(originalFont, raw);
    editor.setTitleSpacing({});
    editor.setPaperPalette(originalPaper);
    QApplication::setCursorFlashTime(flash);
}

void testSpacingInk(ManuscriptEditor &editor)
{
    const auto savedPaper = editor.palette();
    const auto source = QStringLiteral("Above\n━ First\n\n— Second\nBelow\nOrdinary");
    auto block = [&](int row) { return editor.document()->findBlockByNumber(row); };
    auto formatAt = [&](int row, int column) {
        for (const auto &range : block(row).layout()->formats())
            if (column >= range.start && column < range.start + range.length) return range.format;
        return QTextCharFormat();
    };
    auto hasHintInk = [&] {
        QApplication::processEvents();
        const QImage view = editor.viewport()->grab().toImage();
        const auto scale = view.devicePixelRatio();
        const QRect caret = editor.cursorRect();
        const QColor hint = EditorColors::titleSpacingHint(editor.paperAtCaret());
        for (int y = qMax(0, qFloor(caret.top() * scale)); y < qMin(view.height(), qCeil((caret.bottom()+1) * scale)); ++y)
            for (int x = qCeil((caret.right()+2) * scale); x < qMin(view.width(), qCeil((caret.right()+350) * scale)); ++x) {
                const QColor pixel = view.pixelColor(x, y);
                if (qAbs(pixel.red()-hint.red()) + qAbs(pixel.green()-hint.green()) + qAbs(pixel.blue()-hint.blue()) < 12)
                    return true;
            }
        return false;
    };
    TitleSpacing spacing;
    spacing.height[TitleSpacing::BlankBefore] = 15;
    spacing.height[TitleSpacing::BlankAfter] = 11;
    editor.setTitleSpacing(spacing);
    editor.loadText(source);
    for (bool dark : {false, true}) {
        editor.setPaperPalette(EditorColors::explicitTheme(savedPaper, dark));
        editor.jumpTo(block(2).position(), false);
        CHECK(hasHintInk());
        CHECK(editor.manuscriptText() == source);
        const auto red = EditorColors::warning(editor.palette().base().color());
        CHECK(formatAt(0, 0).foreground().color() == red);
        CHECK(formatAt(4, 0).foreground().color() == red);
        CHECK(formatAt(5, 0).foreground().color() != red);
        CHECK(formatAt(1, 2).foreground().color() != red);
        QInputMethodEvent preedit(QStringLiteral("X"), {});
        QApplication::sendEvent(&editor, &preedit);
        CHECK(!hasHintInk() && editor.manuscriptText() == source);
        QInputMethodEvent cancel;
        QApplication::sendEvent(&editor, &cancel);
        CHECK(hasHintInk());
        editor.insertLiteral(QStringLiteral("«ink»"));
        // Literal guillemets are reserved in writing mode. No content was added.
        CHECK(hasHintInk() && editor.manuscriptText() == source);
        editor.insertLiteral(QStringLiteral("ink"));
        CHECK(!hasHintInk());
        CHECK(formatAt(2, 0).foreground().color() == red && formatAt(2, 0).fontPointSize() == 15);
        editor.jumpTo(block(5).position(), false);
        CHECK(formatAt(2, 0).foreground().color() == red);
        editor.undo();
        editor.jumpTo(block(2).position(), false);
        CHECK(hasHintInk() && editor.manuscriptText() == source);
        editor.setShowManuscriptMarkup(true);
        CHECK(!hasHintInk() && formatAt(0, 0).foreground().color() != red);
        editor.setShowManuscriptMarkup(false);
    }
    spacing.enabled[TitleSpacing::BlankBefore] = false;
    editor.setTitleSpacing(spacing);
    editor.jumpTo(block(2).position(), false);
    CHECK(hasHintInk() && editor.titleSpacingSide(block(2)) == TitleSpacing::BlankAfter);
    spacing.enabled[TitleSpacing::BlankAfter] = false;
    spacing.enabled[TitleSpacing::MarginBefore] = true;
    editor.setTitleSpacing(spacing);
    CHECK(!hasHintInk() && formatAt(4, 0).foreground().style() == Qt::NoBrush);
    editor.setPaperPalette(savedPaper);
    editor.setTitleSpacing({});
}

void testRuleBand(ManuscriptEditor& editor)
{
    const auto originalPalette = editor.palette();
    auto paper = originalPalette;
    paper.setColor(QPalette::Base, Qt::white);
    paper.setColor(QPalette::Text, Qt::black);
    paper.setColor(EditorColors::accentRole, QColor("#277195"));
    editor.setPaperPalette(paper);
    editor.setPaperActive(true);
    const auto rule = PrettyText::rule();
    editor.loadText(rule + "\n" + rule + "\nText\n" + rule);
    const auto band = EditorColors::currentPaper(editor.palette());
    for (const int active : {0, 1, 3}) {
        editor.jumpTo(editor.document()->findBlockByNumber(active).position(), false);
        QApplication::processEvents();
        const QImage frame = editor.viewport()->grab().toImage();
        const qreal scale = frame.devicePixelRatio();
        const int center = frame.width() / 2;
        const auto caret = editor.cursorRect();
        int stroke = -1;
        for (int y = qFloor(caret.top() * scale); y < qCeil((caret.bottom() + 1) * scale); ++y)
            if (frame.pixelColor(center, y) == Qt::black) { stroke = y; break; }
        CHECK(stroke != -1);
        int bottomOfStroke = stroke;
        while (frame.pixelColor(center, bottomOfStroke + 1) == Qt::black) ++bottomOfStroke;
        int first = stroke, last = bottomOfStroke;
        while (frame.pixelColor(center, first - 1) == band) --first;
        while (frame.pixelColor(center, last + 1) == band) ++last;
        CHECK(qAbs(stroke - first - 4 * scale) < 1);
        CHECK(qAbs(last - bottomOfStroke - 4 * scale) < 1);
        CHECK(frame.pixelColor(center, first - 1) == Qt::white);
        CHECK(frame.pixelColor(center, last + 1) == Qt::white);
        CHECK(frame.pixelColor(qRound(2 * scale), stroke) == band);
        CHECK(frame.pixelColor(frame.width() - qRound(3 * scale), last) == band);
    }
    editor.setShowManuscriptMarkup(true);
    QApplication::processEvents();
    const QImage raw = editor.viewport()->grab().toImage();
    CHECK(raw.pixelColor(qRound(2 * raw.devicePixelRatio()),
                         qRound(editor.cursorRect().center().y() * raw.devicePixelRatio())) == Qt::white);
    editor.setShowManuscriptMarkup(false);
    editor.setPaperPalette(originalPalette);
}

void testParagraphLayout(ManuscriptEditor &editor)
{
    const auto originalFont = editor.font();
    const QString prose = QStringLiteral("River ").repeated(55);
    for (bool crumb : {false, true}) {
        const auto text = (crumb ? QStringLiteral("Book // Crumb 1: Sea: ") : QString()) + prose + "\nSecond paragraph";
        editor.loadText(text);
        auto font = originalFont;
        for (int points : {12, 21}) {
            font.setPointSize(points);
            editor.setFont(font);
            const int height = editor.fontMetrics().height();
            auto top = [&] {
                QApplication::processEvents();
                return editor.cursorRect(QTextCursor(editor.document()->findBlockByNumber(1))).top();
            };
            WritingSpacing settings;
            settings.paragraphs = {0, 0};
            editor.setWritingSpacing(settings);
            const int base = top();
            CHECK(editor.document()->firstBlock().layout()->lineCount() > 1);
            editor.setWritingSpacing({});
            CHECK(top() - base == (crumb ? qRound(0.25 * height) : 0));
            settings.paragraphs = {50, 125};
            editor.setWritingSpacing(settings);
            CHECK(top() - base == qRound(height * (crumb ? 0.5 : 1.25)));
            editor.setShowManuscriptMarkup(true);
            const int raw = top();
            editor.setWritingSpacing({});
            CHECK(top() == raw);
            editor.setShowManuscriptMarkup(false);
            CHECK(editor.manuscriptText() == text && !editor.document()->isUndoAvailable());
        }
    }
    editor.setFont(originalFont);
    editor.setWritingSpacing({});
}

void testParagraphSettings(ManuscriptEditor &editor, const QTemporaryDir &directory)
{
    const QString name = directory.filePath("Older spacing.txt");
    put(name, "A paragraph.\nAnother paragraph.");
    WritingSpacing old;
    old.titles.height[TitleSpacing::MarginBefore] = 17;
    auto oldJson = QJsonDocument::fromJson(old.encode()).object();
    oldJson.remove("paragraphSpacing");
    const auto oldBytes = QJsonDocument(oldJson).toJson();
    put(name + ".fmt", oldBytes);
    WritingSpacing defaults;
    defaults.paragraphs = {60, 10};
    QString error, text;
    DocumentStore store;
    CHECK(store.open(name, false, &text, &error));
    ManuscriptOptions options(&editor, &store, &editor);
    options.setGeneral(defaults);
    CHECK(options.resetForPath(name, &error));
    CHECK(editor.titleSpacing() == old.titles && editor.writingSpacing().paragraphs == ParagraphSpacing());
    CHECK(read(name + ".fmt") == oldBytes);
    Preferences prefs(directory.filePath("paragraph-settings.ini"));
    prefs.show(&editor, &options);
    auto *dialog = editor.findChild<QDialog *>("preferencesDialog");
    auto *tabs = dialog->findChild<QTabWidget *>();
    tabs->setCurrentIndex(2);
    auto titles = tabs->currentWidget()->findChildren<QGroupBox *>();
    CHECK(titles.last()->isChecked());
    titles.last()->findChildren<QSpinBox *>().first()->setValue(29);
    tabs->setCurrentIndex(3);
    const auto groups = tabs->currentWidget()->findChildren<QGroupBox *>();
    auto *general = groups.first();
    auto *current = groups.last();
    auto local = current->findChildren<QSpinBox *>();
    auto *apply = dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Apply);
    CHECK(local.size() == 2 && current->isChecked() && local[0]->isEnabled());
    CHECK(local[0]->value() == 25 && local[1]->value() == 0 && local[1]->accessibleName().contains("% of font height"));
    local[0]->setValue(60);
    local[1]->setValue(75);
    apply->click();
    auto saved = WritingSpacing::decode(read(name + ".fmt"));
    CHECK(saved && saved->paragraphs.generic == 75 && saved->paragraphs.crumb == 60);
    CHECK(saved->titles.height[0] == 29 && saved->titles.height[TitleSpacing::MarginBefore] == 17);
    general->findChild<QPushButton *>()->click();
    current->setChecked(false);
    apply->click();
    CHECK(!current->isChecked() && !local[0]->isEnabled() && local[0]->value() == 25 && local[1]->value() == 0);
    CHECK(options.general.paragraphs == ParagraphSpacing() && editor.writingSpacing().titles == saved->titles);
    CHECK(options.resetForPath(name, &error) && editor.writingSpacing().paragraphs == ParagraphSpacing());
    CHECK(read(name) == "A paragraph.\nAnother paragraph.");
    auto invalid = oldJson;
    invalid["paragraphSpacing"] = QJsonObject{{"crumb", -1}, {"generic", 5}};
    CHECK(!WritingSpacing::decode(QJsonDocument(invalid).toJson()));
    dialog->reject();
    QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

void testSettings(ManuscriptEditor& editor, const QTemporaryDir& directory)
{
    const QString name = directory.filePath("Settings.txt");
    put(name, "A line with  two spaces.\n\n");
    QString text, error;
    DocumentStore store;
    CHECK(store.open(name, false, &text, &error));
    ManuscriptOptions options(&editor, &store, &editor);
    CHECK(options.resetForPath(name, &error));
    const auto source = read(name);
    Preferences prefs(directory.filePath("spacing-settings.ini"));
    prefs.show(&editor, &options);
    auto *dialog = editor.findChild<QDialog *>("preferencesDialog");
    CHECK(dialog);
    auto *tabs = dialog->findChild<QTabWidget *>();
    tabs->setCurrentIndex(2);
    const auto groups = tabs->currentWidget()->findChildren<QGroupBox *>();
    auto* current = groups.last();
    auto* apply = dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Apply);
    CHECK(!current->isChecked() && apply);
    auto* inactiveHeight = current->findChildren<QSpinBox*>().last();
    current->setChecked(true);
    inactiveHeight->setValue(23);
    apply->click();
    CHECK(current->isChecked());
    CHECK(WritingSpacing::decode(read(name + ".fmt"))->titles.height[TitleSpacing::MarginAfter] == 23);
    current->setChecked(false);
    apply->click();
    CHECK(!current->isChecked());
    CHECK(WritingSpacing::decode(read(name + ".fmt")) == std::optional<WritingSpacing>(WritingSpacing()));
    groups.first()->findChildren<QSpinBox*>().first()->setValue(17);
    apply->click();
    CHECK(current->isChecked() && current->findChildren<QSpinBox*>().first()->value() == 10);
    inactiveHeight->setValue(29);
    dialog->reject();
    CHECK(options.general.titles.height[0] == 17 && editor.titleSpacing() == TitleSpacing());
    CHECK(read(name) == source);
    put(name + ".fmt", "external edit");
    WritingSpacing altered;
    altered.titles.height[1] = 18;
    CHECK(!options.setSpacing(altered, &error) && read(name + ".fmt") == "external edit");
}

void testMigration(const QTemporaryDir& directory)
{
    const auto original = QStringLiteral("Harbor\n=\n\nArrival\n~\nAn «evening» with ‹{a «note»}›.\n");
    QVector<int> lines;
    QVector<FormatCompanion::Position> coordinates;
    const auto converted = FormatCompanion::convert(original, false, &lines, &coordinates);
    CHECK(converted == QStringLiteral("━ Harbor\n\n– – – Arrival\nAn ‹evening› with ‹{a «note»}›.\n"));
    CHECK(lines == QVector<int>({1,1,2,3,3,4,5}));
    CHECK(FormatCompanion::convertPosition(coordinates, original.indexOf("Arrival") + 3) == converted.indexOf("Arrival") + 3);
    CHECK(FormatCompanion::convertPosition(coordinates, original.indexOf("~")) == converted.indexOf("Arrival"));
    const QString ambiguous = QStringLiteral("A Heading\nwords.");
    CHECK(FormatCompanion::convert(ambiguous, false, &lines) == ambiguous);
    CHECK(FormatCompanion::convert(ambiguous, false, &lines, nullptr, FormatCompanion::LegacyTitles::Inferred)
        == QStringLiteral("━ A Heading\nwords."));
    CHECK(FormatCompanion::convert(QStringLiteral("A Heading\n-\nwords."), false, &lines, nullptr,
        FormatCompanion::LegacyTitles::Disabled) == QStringLiteral("– – A Heading\nwords."));
    const QString name = directory.filePath("Legacy.txt");
    put(name, original.toUtf8());
    put(name + ".characters", "River\n");
    put(name + ".bookmarks", "older marks");
    QString text, error;
    DocumentStore store;
    CHECK(FormatCompanion::isLegacy(name));
    CHECK(store.open(name, false, &text, &error));
    store.setSnapshotProvider([&] { return converted; });
    store.captureFormat = [] {
        return DocumentStore::FormatState {WritingSpacing().encode(),
            {{".characters", QByteArray("River\n"), "River\n"}, {".bookmarks", QByteArray("older marks"), "mapped marks"}}, true};
    };
    store.onError = [&](const QString& why) { error = why; };
    const auto copy = directory.filePath("Copy.txt");
    const auto format = WritingSpacing().encode();
    QLockFile busy(copy + ".fmt-write.lock");
    CHECK(busy.tryLock());
    store.saveAs(copy, false);
    waitFor(store);
    CHECK(!error.isEmpty() && store.path() == name && !QFileInfo::exists(copy));
    busy.unlock();
    // A companion the session could not read (or one newly created externally)
    // cannot quietly disappear from a copy.
    put(name + ".dictionary", "New word");
    store.saveAs(copy, false);
    waitFor(store);
    CHECK(store.path() == name && !QFileInfo::exists(copy) && error.contains(".dictionary"));
    CHECK(QFile::remove(name + ".dictionary"));
    put(copy + ".characters", "A different manuscript's characters");
    error.clear();
    store.saveAs(copy, false);
    waitFor(store);
    CHECK(!error.isEmpty() && store.path() == name && !QFileInfo::exists(copy));
    CHECK(QFile::remove(copy + ".characters"));
    error.clear();
    store.saveAs(copy, false);
    waitFor(store);
    CHECK(error.isEmpty() && store.path() == copy && read(copy) == converted.toUtf8());
    CHECK(read(copy + ".bookmarks") == "mapped marks" && read(copy + ".characters") == "River\n");
    CHECK(read(copy + ".fmt") == format && !QFileInfo::exists(name + ".fmt"));
    CHECK(read(name) == original.toUtf8() && read(name + ".bookmarks") == "older marks");
    const QVector<FormatCompanion::Sidecar> changes{{".bookmarks", QByteArray("older marks"), "mapped marks"}};
    CHECK(FormatCompanion::stage(name, converted.toUtf8(), format, changes, false, &error));
    // A restart before the manuscript rename cancels the journal. Nothing was converted.
    CHECK(FormatCompanion::recover(name, &error) && FormatCompanion::isLegacy(name));
    CHECK(!QFileInfo::exists(name + ".fmt-pending") && read(name + ".bookmarks") == "older marks");
    CHECK(FormatCompanion::stage(name, converted.toUtf8(), format, changes, false, &error));
    put(name, converted.toUtf8());
    QLockFile held(name + ".bookmarks.lock");
    CHECK(held.tryLock());
    CHECK(!FormatCompanion::recover(name, &error) && !QFileInfo::exists(name + ".fmt"));
    held.unlock();
    put(name + ".bookmarks", "someone edited the bookmark");
    CHECK(!FormatCompanion::recover(name, &error) && QFileInfo::exists(name + ".fmt-pending"));
    CHECK(read(name + ".bookmarks") == "someone edited the bookmark" && !QFileInfo::exists(name + ".fmt"));
    put(name + ".bookmarks", "older marks");
    CHECK(FormatCompanion::recover(name, &error) && !FormatCompanion::isLegacy(name));
    CHECK(read(name + ".bookmarks") == "mapped marks" && read(name + ".fmt") == format);
}
void testOpenedWindow(const QTemporaryDir& directory)
{
    const QString name = directory.filePath("Workspace.txt");
    const QString source = QStringLiteral("Harbor\n=\nA «quiet» harbor.\n");
    const int oldFirst = source.indexOf(QStringLiteral("harbor."));
    put(name, source.toUtf8());
    put(name + ".bookmarks", R"({"version":1,"bookmarks":[{"category":"Scene","name":"start","line":2}]})");
    const auto originalBookmarks = read(name + ".bookmarks");
    Preferences prefs(directory.filePath("preferences.ini"));
    MainWindow window(prefs);
    window.show();
    const QJsonObject oldTab{{"path", name}, {"anchor", oldFirst}, {"caret", oldFirst + 6}};
    CHECK(window.restoreWorkspace({{"tabs", QJsonArray{oldTab}}}).isEmpty());
    CHECK(window.path() == name && window.editor()->textCursor().selectedText() == QStringLiteral("harbor"));
    CHECK(window.editor()->manuscriptText() == QStringLiteral("━ Harbor\nA ‹quiet› harbor.\n"));
    CHECK(read(name) == source.toUtf8() && read(name + ".bookmarks") == originalBookmarks);
    CHECK(!QFileInfo::exists(name + ".fmt"));
    window.closeCurrentTab(); // Inspection alone can close without confirming a save.
    QApplication::processEvents();
    CHECK(window.path().isEmpty() && !QFileInfo::exists(name + ".fmt"));
    CHECK(window.openDocumentInTab(name));
    auto pressSave = [&] {
        for (auto* action : window.findChildren<QAction*>()) {
            if (action->text().section(u'\t', 0, 0) == QStringLiteral("Save")) {
                action->trigger();
                return;
            }
        }
        CHECK(false);
    };
    pressSave(); // A pending conversion can be committed without any subsequent edit.
    QElapsedTimer timer;
    timer.start();
    while (!QFileInfo::exists(name + ".fmt") && timer.elapsed() < 5000) {
        QApplication::processEvents();
        QThread::msleep(2);
    }
    QApplication::processEvents();
    CHECK(read(name) == window.editor()->manuscriptText().toUtf8());
    CHECK(WritingSpacing::decode(read(name + ".fmt")).has_value());
    CHECK(QJsonDocument::fromJson(read(name + ".bookmarks")).object().value("bookmarks").toArray().first()
        .toObject().value("line").toInt() == 1);

    const QString crumbs = directory.filePath("Pieces.txt");
    const auto crumb = QStringLiteral("The Pieces//Piece 1: Arrival: The «dialogue» and ‹{footnote}›.\n").toUtf8();
    put(crumbs, crumb);
    put(crumbs + ".characters", "River\n");
    CHECK(window.openDocumentInTab(crumbs));
    CHECK(!window.editor()->model().isGeneric());
    CHECK(!QFileInfo::exists(crumbs + ".config") && !QFileInfo::exists(crumbs + ".fmt"));
    pressSave();
    timer.restart();
    while ((!QFileInfo::exists(crumbs + ".fmt") || QFileInfo::exists(crumbs + ".fmt-pending")) && timer.elapsed() < 5000) {
        QApplication::processEvents();
        QThread::msleep(2);
    }
    QApplication::processEvents();
    CHECK(read(crumbs) == crumb && !QFileInfo::exists(crumbs + ".config"));
}

}

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QTemporaryDir directory;
    CHECK(directory.isValid());
    qputenv("XDG_STATE_HOME", directory.path().toUtf8());
    ManuscriptEditor editor;
    editor.resize(720, 700);
    editor.show();
    editor.setFocus();
    QApplication::processEvents();
    testAppearance(editor);
    testNativeRows(editor);
    testSpacingInk(editor);
    testRuleBand(editor);
    testParagraphLayout(editor);
    testSettings(editor, directory);
    QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    testParagraphSettings(editor, directory);
    testMigration(directory);
    testOpenedWindow(directory);
    return EXIT_SUCCESS;
}
