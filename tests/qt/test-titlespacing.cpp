#include "qt/documentstore.h"
#include "qt/formatcompanion.h"
#include "qt/manuscripteditor.h"
#include "qt/manuscriptoptions.h"
#include "qt/mainwindow.h"
#include "qt/preferences.h"
#include <QAction>
#include <QJsonArray>

#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QGroupBox>
#include <QKeyEvent>
#include <QLockFile>
#include <QPushButton>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>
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
    QTimer::singleShot(0, [&] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        CHECK(dialog);
        const auto groups = dialog->findChildren<QGroupBox*>();
        auto* current = groups.last();
        auto* apply = dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Apply);
        CHECK(!current->isChecked() && apply);
        auto* inactiveHeight = current->findChildren<QSpinBox*>().last();
        current->setChecked(true);
        inactiveHeight->setValue(23);
        apply->click();
        CHECK(current->isChecked());
        CHECK(TitleSpacing::decode(read(name + ".fmt"))->height[TitleSpacing::MarginAfter] == 23);
        current->setChecked(false);
        apply->click();
        CHECK(!current->isChecked());
        CHECK(TitleSpacing::decode(read(name + ".fmt")) == std::optional<TitleSpacing>(TitleSpacing()));
        groups.first()->findChildren<QSpinBox*>().first()->setValue(17);
        apply->click();
        CHECK(current->isChecked() && current->findChildren<QSpinBox*>().first()->value() == 10);
        inactiveHeight->setValue(29);
        dialog->reject();
    });
    options.spacingDialog(&editor);
    CHECK(options.general.height[0] == 17 && editor.titleSpacing() == TitleSpacing());
    CHECK(read(name) == source);
    put(name + ".fmt", "external edit");
    TitleSpacing altered;
    altered.height[1] = 18;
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
        return DocumentStore::FormatState {TitleSpacing().encode(),
            {{".characters", QByteArray("River\n"), "River\n"}, {".bookmarks", QByteArray("older marks"), "mapped marks"}}, true};
    };
    store.onError = [&](const QString& why) { error = why; };
    const auto copy = directory.filePath("Copy.txt");
    const auto format = TitleSpacing().encode();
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
    CHECK(TitleSpacing::decode(read(name + ".fmt")).has_value());
    CHECK(QJsonDocument::fromJson(read(name + ".bookmarks")).object().value("bookmarks").toArray().first()
        .toObject().value("line").toInt() == 1);

    const QString crumbs = directory.filePath("Pieces.txt");
    const auto crumb = QStringLiteral("The Pieces//Piece 1: Arrival: The «dialogue» and ‹{footnote}›.\n").toUtf8();
    put(crumbs, crumb);
    put(crumbs + ".characters", "River\n");
    CHECK(window.openDocumentInTab(crumbs));
    CHECK(!window.editor()->model().isGeneric() && window.editor()->literalGuillemets());
    CHECK(!QFileInfo::exists(crumbs + ".config") && !QFileInfo::exists(crumbs + ".fmt"));
    pressSave();
    timer.restart();
    while ((!QFileInfo::exists(crumbs + ".fmt") || QFileInfo::exists(crumbs + ".fmt-pending")) && timer.elapsed() < 5000) {
        QApplication::processEvents();
        QThread::msleep(2);
    }
    QApplication::processEvents();
    CHECK(read(crumbs) == crumb && read(crumbs + ".config").contains("literal-guillemets=true"));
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
    testSettings(editor, directory);
    testMigration(directory);
    testOpenedWindow(directory);
    return EXIT_SUCCESS;
}
