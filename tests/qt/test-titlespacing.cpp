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
#include <QJsonDocument>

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
#include <QPainter>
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

// Measure the full painted caret at the screen’s device-pixel ratio. The
// native palette and subpixel rasterizer can round individual pixels differently.
void checkCaretInk(ManuscriptEditor &editor)
{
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
    QApplication::processEvents();
    const auto caret = editor.cursorRect();
    const auto frame = editor.viewport()->grab().toImage();
    const auto scale = frame.devicePixelRatio();
    int top = frame.height(), bottom = -1;
    for (int y = qMax(0, qFloor((caret.top() - 2) * scale));
         y < qMin(frame.height(), qCeil((caret.bottom() + 3) * scale)); ++y) {
        for (int x = qMax(0, qFloor(caret.left() * scale));
             x < qMin(frame.width(), qCeil((caret.right() + 1) * scale)); ++x) {
            if (qGray(frame.pixel(x, y)) < 100) {
                top = qMin(top, y);
                bottom = qMax(bottom, y);
            }
        }
    }
    if (bottom < 0 || qAbs(top - caret.top() * scale) > scale ||
        qAbs(bottom + 1 - (caret.bottom() + 1) * scale) > 2 * scale)
        std::fprintf(stderr, "Caret at (%d,%d) %dx%d scale %.2f. Painted rows %d to %d.\n",
                     caret.x(), caret.y(), caret.width(), caret.height(), double(scale), top, bottom);
    CHECK(bottom >= 0);
    CHECK(qAbs(top - caret.top() * scale) <= scale);
    CHECK(qAbs(bottom + 1 - (caret.bottom() + 1) * scale) <= 2 * scale);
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
    const auto raw = QFont(QStringLiteral("Monospace"), 13);
    TitleSpacing spacing;
    spacing.height[TitleSpacing::BlankBefore] = 70;
    spacing.height[TitleSpacing::BlankAfter] = 30;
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
            checkCaretInk(editor);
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

void testWritingRow(ManuscriptEditor &editor)
{
    editor.setWritingSpacing({});
    for (const QString &first : QStringList{"First", "1. First", "* First"}) {
        editor.loadText(first);
        editor.jumpTo(first.size(), false);
        const int normal = editor.cursorRect().height();
        QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
        QApplication::sendEvent(&editor, &enter);
        QApplication::processEvents();
        CHECK(editor.document()->blockCount() == 3);
        CHECK(editor.cursorRect(QTextCursor(editor.document()->findBlockByNumber(1))).height() < normal);
        CHECK(qAbs(editor.cursorRect().height() - normal) <= 1);
        QInputMethodQueryEvent query(Qt::ImFont | Qt::ImCursorRectangle);
        QApplication::sendEvent(&editor, &query);
        const auto box = query.value(Qt::ImCursorRectangle).toRect();
        const auto caret = editor.cursorRect().translated(editor.viewport()->mapTo(&editor, QPoint()));
        if (box.top() != caret.top() || qAbs(box.height() - normal) > 1)
            std::fprintf(stderr, "IME for %s: y=%d height=%d, visible caret y=%d height=%d\n",
                         qPrintable(first), box.top(), box.height(), caret.top(), normal);
        CHECK(box.top() == caret.top() && qAbs(box.height() - normal) <= 1);
        CHECK(query.value(Qt::ImFont).value<QFont>().pointSizeF() == editor.font().pointSizeF());
        if (!editor.suggestion().isEmpty()) CHECK(box.left() > caret.left());
        QKeyEvent letter(QEvent::KeyPress, Qt::Key_A, Qt::NoModifier, "a");
        QApplication::sendEvent(&editor, &letter);
        CHECK(qAbs(editor.cursorRect().height() - normal) <= 1);
        CHECK(editor.document()->lastBlock().text() == (first.startsWith("1") ? "2. a" : first.startsWith("*") ? "* a" : "a"));
    }
    editor.loadText("First\n\nLast");
    auto blank = editor.document()->findBlockByNumber(1);
    editor.jumpTo(blank.position(), false);
    const auto normal = editor.cursorRect(QTextCursor(editor.document()->firstBlock())).height();
    const auto small = editor.cursorRect().height();
    CHECK(small < normal && editor.inputMethodQuery(Qt::ImFont).value<QFont>().pointSizeF() < editor.font().pointSizeF());
    const int flash = QApplication::cursorFlashTime();
    QApplication::setCursorFlashTime(0);
    const auto originalPaper = editor.palette();
    auto paper = originalPaper;
    paper.setColor(QPalette::Base, Qt::white);
    paper.setColor(QPalette::Text, Qt::black);
    editor.setPaperPalette(paper);
    checkCaretInk(editor);
    editor.setPaperPalette(originalPaper);
    QApplication::setCursorFlashTime(flash);
    QInputMethodEvent draft(QStringLiteral("a"), {});
    QApplication::sendEvent(&editor, &draft);
    CHECK(editor.cursorRect().height() >= normal - 1 && editor.manuscriptText() == "First\n\nLast");
    QInputMethodEvent cancel;
    QApplication::sendEvent(&editor, &cancel);
    CHECK(editor.cursorRect().height() == small);
    QKeyEvent a(QEvent::KeyPress, Qt::Key_A, Qt::NoModifier, "a");
    QApplication::sendEvent(&editor, &a);
    CHECK(qAbs(editor.cursorRect().height() - normal) <= 1 && editor.manuscriptText() == "First\na\nLast");
    editor.undo();
    CHECK(editor.cursorRect(QTextCursor(blank)).height() == small);
    editor.jumpTo(editor.document()->lastBlock().position() + 4, false);
    QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
    QApplication::sendEvent(&editor, &enter);
    const auto opened = editor.textCursor().block();
    CHECK(qAbs(editor.cursorRect().height() - normal) <= 1);
    editor.jumpTo(blank.position(), false);
    editor.jumpTo(opened.position(), false);
    CHECK(editor.cursorRect().height() == small);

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
        const int start = caret.right() + 2;
        const QRect area(start, caret.top(), editor.viewport()->width() - start, caret.height());
        auto inkBounds = [&](const QImage &image) {
            QRect ink;
            for (int y = qMax(0, qFloor(area.top() * scale)); y < qMin(image.height(), qCeil((area.bottom()+1) * scale)); ++y)
                for (int x = qMax(0, qCeil(start * scale)); x < image.width(); ++x) {
                    const QColor pixel = image.pixelColor(x, y);
                    if (qAbs(pixel.red()-hint.red()) + qAbs(pixel.green()-hint.green()) + qAbs(pixel.blue()-hint.blue()) < 55)
                        ink |= QRect(x, y, 1, 1);
                }
            return ink;
        };
        const QRect ink = inkBounds(view);
        if (ink.isEmpty()) return false;
        const int side = editor.titleSpacingSide(editor.textCursor().block());
        if (side < 0) return false;
        const qreal fraction = editor.titleSpacing().height[side] / 100.;
        auto font = editor.font();
        if (font.pixelSize() > 0) font.setPixelSize(qMax(1, qRound(font.pixelSize() * fraction)));
        else font.setPointSizeF(qMax(1., font.pointSizeF() * fraction));

        // Compare the full rasterized phrase at the requested percentage.
        // Tight font metrics include glyph bearings that can have no painted
        // pixels at the warning color, especially at small sizes on FreeBSD.
        QImage reference(view.size(), QImage::Format_ARGB32_Premultiplied);
        reference.setDevicePixelRatio(scale);
        reference.setDotsPerMeterX(qRound(editor.viewport()->logicalDpiX() / 0.0254));
        reference.setDotsPerMeterY(qRound(editor.viewport()->logicalDpiY() / 0.0254));
        reference.fill(editor.paperAtCaret());
        QPainter painter(&reference);
        painter.setFont(font);
        painter.setPen(hint);
        painter.drawText(area, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine,
                         QStringLiteral("Leave this line blank for title spacing."));
        painter.end();
        const QRect expected = inkBounds(reference);
        // The text rasterizer may snap advances to whole pixels on screen.
        const qreal widthTolerance = qMax(3. * scale, expected.width() * .04);
        if (expected.isEmpty() || qAbs(ink.width() - expected.width()) > widthTolerance ||
            qAbs(ink.height() - expected.height()) > 2 * scale)
            qFatal("Title-spacing hint rendered %d x %d pixels; expected %d x %d at %g%% using %s",
                   ink.width(), ink.height(), expected.width(), expected.height(),
                   fraction * 100., qPrintable(font.toString()));
        return true;
    };
    TitleSpacing spacing;
    spacing.height[TitleSpacing::BlankBefore] = 90;
    spacing.height[TitleSpacing::BlankAfter] = 75;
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
        CHECK(formatAt(2, 0).foreground().color() == red && qAbs(formatAt(2, 0).fontPointSize() - editor.font().pointSizeF() * 0.9) < 0.01);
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
            settings.crumbGap = 0;
            editor.setWritingSpacing(settings);
            const int base = top();
            CHECK(editor.document()->firstBlock().layout()->lineCount() > 1);
            editor.setWritingSpacing({});
            CHECK(top() - base == (crumb ? qRound(0.25 * height) : 0));
            settings.crumbGap = 50;
            editor.setWritingSpacing(settings);
            CHECK(top() - base == (crumb ? qRound(0.5 * height) : 0));
            editor.setShowManuscriptMarkup(true);
            const int raw = top();
            editor.setWritingSpacing({});
            CHECK(top() == raw);
            editor.setShowManuscriptMarkup(false);
            CHECK(editor.manuscriptText() == text && !editor.document()->isUndoAvailable());
        }
    }
    editor.setFont(originalFont);
    editor.loadText(QStringLiteral("First\n\nSecond"));
    auto height = [&](int row) {
        QApplication::processEvents();
        return editor.cursorRect(QTextCursor(editor.document()->findBlockByNumber(row))).height();
    };
    WritingSpacing settings;
    const int base = height(0);
    for (int percent : {30, 60, 100, 150}) {
        settings.blankHeight = percent;
        editor.setWritingSpacing(settings);
        CHECK(qAbs(height(1) - base * percent / 100.) <= 2);
        CHECK(height(0) == base && height(2) == base);
        CHECK(editor.manuscriptText() == "First\n\nSecond" && !editor.document()->isUndoAvailable());
    }
    editor.setWritingSpacing({});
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
    const QByteArray obsolete = "obsolete file settings";
    put(name + ".fmt", obsolete);
    put(name + ".characters", "River\n");
    put(name + ".bookmarks", "older marks");
    QString text, error;
    DocumentStore store;
    CHECK(store.open(name, false, &text, &error));
    store.setSnapshotProvider([&] { return converted; });
    store.captureFormat = [] {
        return DocumentStore::FormatState {
            {{".characters", QByteArray("River\n"), "River\n"}, {".bookmarks", QByteArray("older marks"), "mapped marks"}}, true};
    };
    store.onError = [&](const QString& why) { error = why; };
    const auto copy = directory.filePath("Copy.txt");
    QLockFile busy(copy + ".companions-write.lock");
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
    CHECK(!QFileInfo::exists(copy + ".fmt") && read(name + ".fmt") == obsolete);
    CHECK(read(name) == original.toUtf8() && read(name + ".bookmarks") == "older marks");
    const QVector<FormatCompanion::Sidecar> changes{{".bookmarks", QByteArray("older marks"), "mapped marks"}};
    CHECK(FormatCompanion::stage(name, converted.toUtf8(), changes, false, &error));
    // A restart before the manuscript rename cancels the journal. Nothing was converted.
    CHECK(FormatCompanion::recover(name, &error));
    CHECK(!QFileInfo::exists(name + ".companions-pending") && read(name + ".bookmarks") == "older marks");
    CHECK(FormatCompanion::stage(name, converted.toUtf8(), changes, false, &error));
    put(name, converted.toUtf8());
    QLockFile held(name + ".bookmarks.lock");
    CHECK(held.tryLock());
    CHECK(!FormatCompanion::recover(name, &error) && read(name + ".fmt") == obsolete);
    held.unlock();
    put(name + ".bookmarks", "someone edited the bookmark");
    CHECK(!FormatCompanion::recover(name, &error) && QFileInfo::exists(name + ".companions-pending"));
    CHECK(read(name + ".bookmarks") == "someone edited the bookmark" && read(name + ".fmt") == obsolete);
    put(name + ".bookmarks", "older marks");
    CHECK(FormatCompanion::recover(name, &error));
    CHECK(read(name + ".bookmarks") == "mapped marks" && read(name + ".fmt") == obsolete);
}
void testOpenedWindow(const QTemporaryDir& directory)
{
    const QString name = directory.filePath("Workspace.txt");
    const QString source = QStringLiteral("Harbor\n=\nA «quiet» harbor.\n");
    const int oldFirst = source.indexOf(QStringLiteral("harbor."));
    put(name, source.toUtf8());
    put(name + ".bookmarks", R"({"version":1,"bookmarks":[{"category":"Scene","name":"start","line":2}]})");
    Preferences prefs(directory.filePath("preferences.ini"));
    MainWindow window(prefs);
    window.show();
    const QJsonObject oldTab{{"path", name}, {"anchor", oldFirst}, {"caret", oldFirst + 6}};
    CHECK(window.restoreWorkspace({{"tabs", QJsonArray{oldTab}}}).isEmpty());
    CHECK(window.path() == name && window.editor()->textCursor().selectedText() == QStringLiteral("harbor"));
    CHECK(window.editor()->manuscriptText() == source);
    CHECK(read(name) == source.toUtf8());
    CHECK(QJsonDocument::fromJson(read(name + ".bookmarks")).object().value("bookmarks").toArray().first()
        .toObject().value("line").toInt() == 2);
    CHECK(!QFileInfo::exists(name + ".fmt"));
    window.closeCurrentTab(); // Inspection alone can close without confirming a save.
    QApplication::processEvents();
    CHECK(window.path().isEmpty() && !QFileInfo::exists(name + ".fmt"));
    CHECK(window.openDocumentInTab(name, false, 2));
    CHECK(window.editor()->manuscriptText() == QStringLiteral("━ Harbor\nA ‹quiet› harbor.\n"));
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
    while ((read(name) == source.toUtf8() || QFileInfo::exists(name + ".companions-pending")) && timer.elapsed() < 5000) {
        QApplication::processEvents();
        QThread::msleep(2);
    }
    QApplication::processEvents();
    CHECK(read(name) == window.editor()->manuscriptText().toUtf8());
    CHECK(!QFileInfo::exists(name + ".fmt"));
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
    testWritingRow(editor);
    testSpacingInk(editor);
    testRuleBand(editor);
    testParagraphLayout(editor);
    testMigration(directory);
    testOpenedWindow(directory);
    return EXIT_SUCCESS;
}
