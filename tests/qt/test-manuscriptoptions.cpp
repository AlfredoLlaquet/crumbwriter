#include "backupcomparison.h"
#include "documentstore.h"
#include "manuscripteditor.h"
#include "manuscriptoptions.h"
#include "mainwindow.h"
#include "preferences.h"
#include "prettytext.h"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFile>
#include <QGroupBox>
#include <QKeyEvent>
#include <QLabel>
#include <QLayout>
#include <QListWidget>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTabWidget>
#include <QTemporaryDir>
#include <cstdlib>

namespace {
void check(bool value, const char *message)
{
    if (!value) qFatal("%s", message);
}

QByteArray read(const QString &path)
{
    QFile file(path);
    check(file.open(QIODevice::ReadOnly), "open test file for reading");
    return file.readAll();
}

void write(const QString &path, const QByteArray &bytes)
{
    QFile file(path);
    check(file.open(QIODevice::WriteOnly | QIODevice::Truncate), "open test file for editing");
    check(file.write(bytes) == bytes.size(), "write complete fixture");
}

void testDiff()
{
    using BackupDiff::compare;
    QStringList old{"a", "same", "same", "keep", "end"};
    QStringList now{"new", "same", "keep", "end", "added"};
    auto ranges = compare(old, now);
    for (auto it = ranges.crbegin(); it != ranges.crend(); ++it) {
        for (int i = 0; i < it->oldCount; ++i) old.removeAt(it->oldStart);
        for (int i = 0; i < it->newCount; ++i) old.insert(it->oldStart + i, now[it->newStart + i]);
    }
    check(old == now, "change ranges reconstruct the complete edited document");
    check(compare({}, {}).isEmpty(), "empty backups compare equal");
    QStringList large;
    for (int i = 0; i < 25092; ++i) large.append(QStringLiteral("Paragraph %1").arg(i));
    auto changed = large;
    changed[3] = "New introduction";
    changed[12546] = "Rewritten middle";
    changed.append("Coda");
    check(compare(large, changed).size() == 3, "distant edits in a full-length manuscript are separate passages");
}

QAction *command(MainWindow &window, const QString &caption)
{
    for (auto *action : window.findChildren<QAction *>()) {
        if (action->text().section(u'\t', 0, 0).remove(u'&') == caption) return action;
    }
    qFatal("Missing action: %s", qPrintable(caption));
}

void key(QWidget *widget, int key, Qt::KeyboardModifiers modifiers = {}, const QString &text = {})
{
    QKeyEvent press(QEvent::KeyPress, key, modifiers, text);
    QApplication::sendEvent(widget, &press);
    QKeyEvent release(QEvent::KeyRelease, key, modifiers, text);
    QApplication::sendEvent(widget, &release);
}

void testSettingsTabs(const QTemporaryDir &directory)
{
    const auto first = directory.filePath("First.txt"), second = directory.filePath("Second.txt");
    write(first, "First manuscript.");
    write(second, "Second manuscript.");
    const auto obsolete = QByteArray("obsolete spacing");
    write(first + ".fmt", obsolete);
    const auto settingsFile = directory.filePath("tabs.ini");
    Preferences prefs(settingsFile);
    MainWindow window(prefs);
    prefs.changed = [&window] { window.applyPreferences(); };
    check(window.openDocumentInTab(first), "open first manuscript with an obsolete sidecar");
    auto *firstEditor = window.editor();
    const WritingSpacing defaults;
    check(firstEditor->writingSpacing() == defaults, "the manuscript uses application defaults");
    window.show();
    key(firstEditor, Qt::Key_Comma, Qt::ControlModifier);
    auto *dialog = window.findChild<QDialog *>("preferencesDialog");
    check(dialog && dialog->isVisible(), "the Settings shortcut opens the settings window");
    auto *tabs = dialog->findChild<QTabWidget *>();
    check(tabs->count() == 4 && tabs->tabText(0).remove('&') == "Writing" &&
          tabs->tabText(1).remove('&') == "Terms" && tabs->tabText(2).remove('&') == "Generic mode" &&
          tabs->tabText(3).remove('&') == "Crumb mode", "the mode tabs follow Writing and Terms");
    auto *buttons = dialog->findChild<QDialogButtonBox *>();
    check(buttons->button(QDialogButtonBox::Close)->isVisible() &&
          !buttons->button(QDialogButtonBox::Apply)->isVisible(), "Writing keeps its immediate settings");
    auto *interval = tabs->widget(0)->findChild<QSpinBox *>("liveSaveInterval");
    auto *saving = interval ? qobject_cast<QGroupBox *>(interval->parentWidget()->parentWidget()) : nullptr;
    QCheckBox *live = nullptr;
    if (saving)
        for (auto *option : saving->findChildren<QCheckBox *>())
            if (option->text().remove(u'&') == "Save live while typing") live = option;
    check(live && saving->layout()->indexOf(interval->parentWidget()) == saving->layout()->indexOf(live) + 1,
          "the interval is immediately below its live-save switch in the same group");
    const bool liveOn = live->isChecked();
    live->setChecked(false);
    check(!interval->isEnabled(), "the interval is inactive with live saving off");
    live->setChecked(true);
    check(interval->isEnabled() && interval->mapTo(saving, QPoint()).y() > live->mapTo(saving, QPoint()).y(),
          "the active interval is visible beneath live saving");
    live->setChecked(liveOn);
    auto *generic = tabs->widget(2), *crumb = tabs->widget(3);
    check(generic->findChildren<QSpinBox *>().size() == 3 && crumb->findChildren<QSpinBox *>().size() == 1,
          "Generic has three blank-line heights and Crumb has one paragraph gap");
    auto *before = generic->findChild<QSpinBox *>("beforeTitlePercent");
    auto *after = generic->findChild<QSpinBox *>("afterTitlePercent");
    auto *blank = generic->findChild<QSpinBox *>("blankLinePercent");
    auto *gap = crumb->findChild<QSpinBox *>("crumbGapPercent");
    check(before && after && blank && gap && before->value() == 60 && after->value() == 60 &&
          blank->value() == 60 && gap->value() == 25, "all percentage fields have their factory values");
    for (auto *field : {before, after, blank, gap})
        check(field->suffix() == "%" && !field->accessibleName().isEmpty(), "each height identifies its unit");
    tabs->setCurrentIndex(2);
    auto *automatic = generic->findChild<QCheckBox *>("autoBlankAfterParagraph");
    check(automatic && automatic->isChecked(), "Generic Enter defaults to one intervening real blank");
    check(generic->findChildren<QGroupBox *>().isEmpty() && crumb->findChildren<QGroupBox *>().isEmpty(),
          "mode settings have no local manuscript controls");
    before->setValue(35);
    after->setValue(70);
    blank->setValue(45);
    automatic->setChecked(false);
    tabs->setCurrentIndex(3);
    gap->setValue(10);
    check(firstEditor->writingSpacing() == defaults, "Apply stages the mode settings");
    check(window.openDocumentInTab(second), "open a second manuscript with a pending settings edit");
    auto *secondEditor = window.editor();
    buttons->button(QDialogButtonBox::Apply)->click();
    WritingSpacing expected;
    expected.titles.height = {35, 70};
    expected.blankHeight = 45;
    expected.autoBlank = false;
    expected.crumbGap = 10;
    check(prefs.writingSpacing() == expected && firstEditor->writingSpacing() == expected &&
          secondEditor->writingSpacing() == expected && Preferences(settingsFile).writingSpacing() == expected,
          "Apply updates both open files and persists the app preferences");
    check(read(first + ".fmt") == obsolete && !QFile::exists(second + ".fmt"),
          "app preferences leave file companions alone");
    gap->setValue(19);
    buttons->button(QDialogButtonBox::Cancel)->click();
    QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    check(prefs.writingSpacing() == expected, "Cancel keeps the applied settings");
    command(window, "Settings…")->trigger();
    dialog = window.findChild<QDialog *>("preferencesDialog");
    tabs = dialog->findChild<QTabWidget *>();
    for (int page : {2, 3}) {
        tabs->setCurrentIndex(page);
        tabs->currentWidget()->findChild<QPushButton *>()->click();
    }
    dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
    check(prefs.writingSpacing() == defaults && firstEditor->writingSpacing() == defaults &&
          secondEditor->writingSpacing() == defaults, "both mode pages restore the factory settings");
}

void testEmphasisControls(const QTemporaryDir &directory)
{
    Preferences prefs(directory.filePath("emphasis.ini"));
    MainWindow window(prefs);
    window.resize(1600, 640);
    window.show();
    window.activateWindow();
    auto *editor = window.editor();
    editor->setFocus();
    QApplication::processEvents();
    auto *bold = window.findChild<QCheckBox *>("explicitBold");
    auto *italic = window.findChild<QCheckBox *>("explicitItalic");
    auto *styles = window.findChild<QComboBox *>("lineStyle");
    check(bold && italic && italic->isVisible() && italic->text() == "I" && italic->font().italic() &&
          bold->font().bold() && italic->accessibleName() == "Italics", "both emphasis controls are visible and labeled");
    check(bold->mapTo(&window, bold->rect().topRight()).x() < italic->mapTo(&window, QPoint()).x() &&
          italic->mapTo(&window, italic->rect().topRight()).x() < styles->mapTo(&window, QPoint()).x(),
          "the italic checkbox follows bold with space before Style");
    auto *boldAction = command(window, "Bold"), *italicAction = command(window, "Italics");
    italic->setFocus(Qt::MouseFocusReason);
    check(italic->hasFocus(), "the italic control is keyboard-focusable");
    const QPoint click(8, italic->rect().center().y());
    const QPoint global = italic->mapToGlobal(click);
    QMouseEvent press(QEvent::MouseButtonPress, click, global, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(italic, &press);
    QMouseEvent release(QEvent::MouseButtonRelease, click, global, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(italic, &release);
    check(italic->isChecked() && italicAction->isChecked() && !bold->isChecked() && editor->hasFocus(),
          "the italic checkbox toggles the next character and returns focus to the manuscript");
    key(editor, Qt::Key_B, Qt::ControlModifier);
    check(bold->isChecked() && boldAction->isChecked() && italic->isChecked(), "bold and italics can be enabled together");
    key(editor, Qt::Key_X, {}, "x");
    key(editor, Qt::Key_K, Qt::ControlModifier);
    check(!italic->isChecked() && !italicAction->isChecked() && bold->isChecked(),
          "Ctrl+K immediately updates the checkbox without clearing bold");
    key(editor, Qt::Key_Y, {}, "y");
    auto parsed = PrettyText::analyze(editor->manuscriptText(), true);
    check(parsed.words == "xy" && parsed.styles[0] == (PrettyText::Bold | PrettyText::Italic) &&
          parsed.styles[1] == PrettyText::Bold, "typed letters receive the independently selected styles");
    const QString mixed = QStringLiteral("«Bold ‹both›» and ‹italic›\nPlain");
    editor->loadText(mixed);
    editor->selectAll();
    check(bold->checkState() == Qt::PartiallyChecked && italic->checkState() == Qt::PartiallyChecked,
          "a multiline selection reports each mixed style independently");
    italic->click();
    check(italic->checkState() == Qt::Checked && italicAction->isChecked() && bold->checkState() == Qt::PartiallyChecked,
          "one click makes the mixed selection italic and keeps the existing bold range");
    editor->undo();
    check(editor->manuscriptText() == mixed, "one Undo restores the whole multi-paragraph emphasis edit");
    editor->loadText("selection");
    editor->selectAll();
    italicAction->trigger();
    check(editor->manuscriptText() == QStringLiteral("‹selection›") && italic->isChecked(), "the Format menu updates the checkbox");
    key(editor, Qt::Key_K, Qt::ControlModifier);
    check(editor->manuscriptText() == "selection" && !italic->isChecked(), "the shortcut removes italics from a selection");
    auto *raw = command(window, "Show pretty text");
    raw->trigger();
    check(!italic->isEnabled() && !bold->isEnabled() && !italicAction->isEnabled(), "raw mode disables both controls and the menu");
    key(editor, Qt::Key_K, Qt::ControlModifier);
    check(editor->manuscriptText() == "selection", "the raw-mode shortcut does not modify the source");
    raw->trigger();
    editor->loadText(PrettyText::rule() + "\nBody");
    editor->jumpTo(editor->document()->lastBlock().position(), false);
    editor->jumpTo(0, false);
    check(!italic->isEnabled() && !bold->isEnabled(), "a rule without a text selection disables emphasis");
    editor->jumpTo(editor->document()->lastBlock().position(), false);
    check(italic->isEnabled() && bold->isEnabled() && boldAction->isEnabled(), "prose always supports emphasis");
    for (auto *action : window.findChildren<QAction*>())
        check(!action->text().startsWith("Manuscript settings"), "the obsolete per-file dialogue switch is absent");
}
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    testDiff();
    QTemporaryDir directory;
    check(directory.isValid(), "create manuscript directory");
    testSettingsTabs(directory);
    testEmphasisControls(directory);
    const QString path = directory.filePath("Novel.txt");
    const QByteArray initial = "Opening\nA paragraph.\n";
    write(path, initial);
    DocumentStore store;
    ManuscriptEditor editor;
    ManuscriptOptions options(&editor, &store, &editor);
    QString text, error;
    check(store.open(path, true, &text, &error), "open manuscript with a startup backup");
    editor.loadText(text);
    check(options.resetForPath(path, &error), "open missing optional settings");
    check(!QFile::exists(path + ".config"), "opening defaults leaves the directory uncluttered");
    write(path + ".config", "# author note\nfuture-setting=keep\ndisable-general-title=true\n");
    check(options.resetForPath(path, &error), "load future settings and author comment");
    editor.loadText("\n====\nBody.");
    options.setLineStyle(0);
    check(editor.manuscriptText() == "\n====\nBody.", "Regular Text preserves a literal marker after a blank line");
    editor.loadText("━ Explicit.\nBody.");
    check(editor.model().paragraphRole(0) == ParagraphRole::DocumentTitle, "legacy sidecar cannot suppress an explicit heading");
    write(path + ".config", "literal-guillemets=true\nfuture-setting=keep\n");
    check(options.resetForPath(path, &error) && options.legacyLiteralDialogue(), "older preferences remain available to legacy conversion");
    editor.loadText("«word»");
    editor.selectAll();
    check(editor.selectionText() == "word", "a retired literal preference cannot disable emphasis");
    check(read(path + ".config").contains("future-setting=keep\n"), "unknown settings survive");
    const QString draft = directory.filePath("recovery.txt");
    check(options.copyToDraft(draft, &error) && read(draft + ".config") == read(path + ".config"),
          "a failed named save checkpoints interpretation alongside its recovery text");
    const QString copy = directory.filePath("Novel copy.txt");
    check(options.carryToPath(copy, &error), "save settings beside a new manuscript name");
    check(read(copy + ".config") == read(path + ".config"), "Save As preserves source settings and copies bytes");
    write(copy + ".config", "An external editor wrote this\n");
    check(options.flush(&error) && read(copy + ".config") == "An external editor wrote this\n",
          "opening a manuscript does not overwrite unrelated external settings");
    editor.loadText("Opening\nA revised paragraph.\n");
    options.showBackupComparison();
    auto *comparison = editor.findChild<QDialog *>("backupComparisonDialog");
    check(comparison && comparison->findChild<QListWidget *>("backupChanges")->count() == 1, "dialog shows the changed passage");
    const auto panes = comparison->findChildren<QPlainTextEdit *>();
    check(panes.size() == 2 && panes[0]->isReadOnly() && panes[1]->isReadOnly(), "comparison panes are read-only");
    check(read(store.backupPath()) == initial && read(path) == initial, "comparison preserves both files");
    return EXIT_SUCCESS;
}
